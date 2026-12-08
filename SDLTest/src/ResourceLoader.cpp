// ---------------------------------------------------------------------------
// Responsibilities: run loadData() on worker threads, finalize() on the main
// thread within a time budget, cap the decoded bytes that are waiting, cancel
// jobs and shut down cleanly. Knows nothing about managers or resource types.
// ---------------------------------------------------------------------------

#include "ResourceLoader.h"
#include "ThreadGuard.h"
#include "AssetTimer.h"
#include <algorithm>
#include <string>

namespace
{
    // holds a mutex for the length of a scope
    class ScopedLock
    {
    private:
        SDL_Mutex* pMutex;

    public:
        explicit ScopedLock(SDL_Mutex* pMutex) : pMutex(pMutex) { SDL_LockMutex(this->pMutex); }
        ~ScopedLock() { SDL_UnlockMutex(this->pMutex); }

        ScopedLock(const ScopedLock&) = delete;
        ScopedLock& operator=(const ScopedLock&) = delete;
    };
}

// Constructor: starts the workers. O(W) for W workers.
ResourceLoader::ResourceLoader(int nWorkerCount, size_t nMaxInFlightBytes)
    : nMaxInFlightBytes(nMaxInFlightBytes)
{
    this->pMutex = SDL_CreateMutex();
    this->pWake = SDL_CreateCondition();

    if (nWorkerCount <= 0)
    {
        nWorkerCount = std::clamp(SDL_GetNumLogicalCPUCores() - 1, 1, 3);
    }

    for (int i = 0; i < nWorkerCount; i++)
    {
        std::string strName = "ResourceLoader " + std::to_string(i);
        SDL_Thread* pThread = SDL_CreateThread(&ResourceLoader::workerMain, strName.c_str(), this);
        if (pThread)
        {
            this->vecThread.push_back(pThread);
        }
        else
        {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                "[ResourceLoader] could not start worker %d: %s", i, SDL_GetError());
        }
    }

    SDL_Log("[ResourceLoader] %zu workers, in-flight cap %zu bytes (main thread %llu)",
        this->vecThread.size(), this->nMaxInFlightBytes, (unsigned long long)SDL_GetCurrentThreadID());
}

ResourceLoader::~ResourceLoader()
{
    this->shutdown();
    SDL_DestroyCondition(this->pWake);
    SDL_DestroyMutex(this->pMutex);
}

// submit: O(log Q) for Q queued jobs
ResourceLoader::JobId ResourceLoader::submit(std::shared_ptr<AResource> pResource, int nPriority, Callback onFinished)
{
    ASSERT_MAIN_THREAD();

    if (!pResource) return 0;

    ResourceState state = pResource->getState();
    if (state == ResourceState::QUEUED || state == ResourceState::LOADING || state == ResourceState::READY)
    {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
            "[ResourceLoader] '%s' is already %s, not queued again",
            pResource->getKey().c_str(), AResource::getStateName(state));
        return 0;
    }

    if (this->vecThread.empty())
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "[ResourceLoader] no worker threads, '%s' not queued", pResource->getKey().c_str());
        return 0;
    }

    std::shared_ptr<Job> pJob = std::make_shared<Job>();
    pJob->pResource = pResource;
    pJob->nPriority = nPriority;
    pJob->onFinished = onFinished;

    {
        ScopedLock lock(this->pMutex);
        if (this->bQuit) return 0;

        pJob->nId = ++this->nNextId;
        pJob->key = QueueKey(-nPriority, pJob->nId);

        pResource->bCancelled = false;
        pResource->state = ResourceState::QUEUED;

        this->mapQueue[pJob->key] = pJob;
        this->mapJob[pJob->nId] = pJob;
        SDL_SignalCondition(this->pWake);
    }

    return pJob->nId;
}

// cancel: O(log Q)
bool ResourceLoader::cancel(JobId nId)
{
    ASSERT_MAIN_THREAD();

    ScopedLock lock(this->pMutex);

    auto it = this->mapJob.find(nId);
    if (it == this->mapJob.end()) return false;

    std::shared_ptr<Job> pJob = it->second;
    pJob->bCancelled = true;
    pJob->pResource->bCancelled = true;

    // a job that has not started never will: it goes straight to the finished
    // queue so its callback is called from update() like any other
    if (pJob->status == JobStatus::QUEUED)
    {
        this->mapQueue.erase(pJob->key);
        pJob->status = JobStatus::DONE;
        pJob->bDataOk = false;
        this->dequeDone.push_back(pJob);
        this->nDoneCount.store(this->dequeDone.size());
    }

    return true;
}

// update: O(1) when nothing is waiting, otherwise O(J) for the J jobs it handles
// before the budget is used (at least one). The finalize() cost of each job is
// the part that can spike (creating a large texture), which is why the budget is
// checked between jobs.
void ResourceLoader::update(float fBudgetMs)
{
    ASSERT_MAIN_THREAD();

    if (this->bPaused.load()) return;   // nothing is finalized while the app is in the background
    if (this->nDoneCount.load() == 0) return;

    const Uint64 nStart = SDL_GetPerformanceCounter();
    const double dToMs = 1000.0 / (double)SDL_GetPerformanceFrequency();

    for (;;)
    {
        std::shared_ptr<Job> pJob;
        {
            ScopedLock lock(this->pMutex);
            if (this->dequeDone.empty()) break;

            pJob = this->dequeDone.front();
            this->dequeDone.pop_front();
            this->nDoneCount.store(this->dequeDone.size());
            this->mapJob.erase(pJob->nId);
        }

        this->finish(pJob);

        double dElapsedMs = (double)(SDL_GetPerformanceCounter() - nStart) * dToMs;
        if (dElapsedMs >= (double)fBudgetMs) break;
    }
}

// finish: the main-thread end of a job. The callback runs without the lock, so it
// may submit or cancel other jobs.
void ResourceLoader::finish(const std::shared_ptr<Job>& pJob)
{
    AResource* pResource = pJob->pResource.get();
    JobResult result = JobResult::FAILED;

    if (isCancelled(*pJob))
    {
        pResource->unload();
        pResource->state = ResourceState::UNLOADED;
        result = JobResult::CANCELLED;
        this->nCancelled++;
    }
    else if (!pJob->bDataOk)
    {
        pResource->state = ResourceState::FAILED;
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[ResourceLoader] failed to load '%s' (%s): %s",
            pResource->getKey().c_str(), pResource->getPath().c_str(), pResource->getError().c_str());
        pResource->unload();   // free whatever was loaded before the failure
        this->nFailed++;
    }
    else
    {
        bool bOk = false;
        try
        {
            ASSET_TIMER("finalize", pResource->getKey());
            bOk = pResource->finalize();
        }
        catch (...)
        {
            pResource->setError("exception in finalize");
        }

        if (bOk)
        {
            pResource->state = ResourceState::LOADED;
            result = JobResult::LOADED;
            this->nLoaded++;
        }
        else
        {
            pResource->state = ResourceState::FAILED;
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[ResourceLoader] failed to finalize '%s' (%s): %s",
                pResource->getKey().c_str(), pResource->getPath().c_str(), pResource->getError().c_str());
            pResource->unload();
            this->nFailed++;
        }
    }

    // the decoded bytes are not in flight any more: let the workers go on
    {
        ScopedLock lock(this->pMutex);
        this->nInFlightBytes -= std::min(this->nInFlightBytes, pJob->nBytes);
        SDL_BroadcastCondition(this->pWake);
    }

    if (pJob->onFinished) pJob->onFinished(pJob->pResource, result);
}

void ResourceLoader::pause()
{
    ScopedLock lock(this->pMutex);
    this->bPaused = true;
}

void ResourceLoader::resume()
{
    ScopedLock lock(this->pMutex);
    this->bPaused = false;
    SDL_BroadcastCondition(this->pWake);
}

bool ResourceLoader::isIdle() const
{
    ScopedLock lock(this->pMutex);
    return this->mapJob.empty();
}

ResourceLoader::Stats ResourceLoader::getStats() const
{
    ASSERT_MAIN_THREAD();

    ScopedLock lock(this->pMutex);

    Stats stats;
    stats.nWorkerCount = this->vecThread.size();
    stats.bPaused = this->bPaused.load();
    stats.nQueued = this->mapQueue.size();
    stats.nRunning = this->nRunning;
    stats.nWaiting = this->dequeDone.size();
    stats.nInFlightBytes = this->nInFlightBytes;
    stats.nPeakInFlightBytes = this->nPeakInFlightBytes;
    stats.nLoaded = this->nLoaded;
    stats.nFailed = this->nFailed;
    stats.nCancelled = this->nCancelled;
    return stats;
}

void ResourceLoader::setMaxInFlightBytes(size_t nBytes)
{
    ScopedLock lock(this->pMutex);
    this->nMaxInFlightBytes = nBytes;
    SDL_BroadcastCondition(this->pWake);
}

// the lock must be held
bool ResourceLoader::isBackedUp() const
{
    return this->nMaxInFlightBytes > 0 && this->nInFlightBytes >= this->nMaxInFlightBytes;
}

bool ResourceLoader::isCancelled(const Job& job)
{
    return job.bCancelled.load() || job.pResource->bCancelled.load();
}

// ---------------------------------------------------------------------------
// Worker side. Nothing below touches a manager, the renderer or a GPU object.
// ---------------------------------------------------------------------------
int SDLCALL ResourceLoader::workerMain(void* pData)
{
    static_cast<ResourceLoader*>(pData)->workerLoop();
    return 0;
}

void ResourceLoader::workerLoop()
{
    for (;;)
    {
        std::shared_ptr<Job> pJob;
        {
            ScopedLock lock(this->pMutex);

            // sleep while the loader is paused, there is nothing to do, or the decoded
            // bytes waiting for the main thread are over the cap
            while (!this->bQuit && (this->bPaused.load() || this->mapQueue.empty() || this->isBackedUp()))
            {
                SDL_WaitCondition(this->pWake, this->pMutex);
            }
            if (this->bQuit) return;

            auto it = this->mapQueue.begin();
            pJob = it->second;
            this->mapQueue.erase(it);
            pJob->status = JobStatus::RUNNING;
            this->nRunning++;
        }

        AResource* pResource = pJob->pResource.get();
        bool bOk = false;
        size_t nBytes = 0;

        if (!isCancelled(*pJob))
        {
            pResource->state = ResourceState::LOADING;
            try
            {
                // the worker half of a load; the main-thread half is timed as "finalize"
                ASSET_TIMER(pResource->getTypeName(), pResource->getKey());
                bOk = pResource->loadData();
            }
            catch (...)
            {
                pResource->setError("exception in loadData");
                bOk = false;
            }

            if (bOk)
            {
                nBytes = pResource->getMemoryBytes();
                pResource->state = ResourceState::READY;
            }
        }

        {
            ScopedLock lock(this->pMutex);

            pJob->bDataOk = bOk;
            pJob->nBytes = nBytes;
            pJob->status = JobStatus::DONE;
            this->nRunning--;

            this->nInFlightBytes += nBytes;
            this->nPeakInFlightBytes = std::max(this->nPeakInFlightBytes, this->nInFlightBytes);

            this->dequeDone.push_back(pJob);
            this->nDoneCount.store(this->dequeDone.size());
        }
    }
}

// shutdown: the workers finish the job they are running (a loadData() can poll
// isCancelled() to return sooner), then everything that is left is cleaned up on
// the calling thread. No callback is called.
void ResourceLoader::shutdown()
{
    if (!this->pMutex) return;

    {
        ScopedLock lock(this->pMutex);
        this->bQuit = true;
        for (auto& pair : this->mapJob)
        {
            pair.second->bCancelled = true;
            pair.second->pResource->bCancelled = true;
        }
        SDL_BroadcastCondition(this->pWake);
    }

    for (SDL_Thread* pThread : this->vecThread)
    {
        SDL_WaitThread(pThread, nullptr);
    }
    this->vecThread.clear();

    // the workers are gone, nothing else touches the queues now
    for (auto& pair : this->mapQueue)
    {
        pair.second->pResource->state = ResourceState::UNLOADED;   // never started
    }
    this->mapQueue.clear();

    for (const std::shared_ptr<Job>& pJob : this->dequeDone)
    {
        pJob->pResource->unload();
        pJob->pResource->state = ResourceState::UNLOADED;
    }
    this->dequeDone.clear();
    this->nDoneCount.store(0);
    this->mapJob.clear();
    this->nInFlightBytes = 0;
}

/* * * * * * * * * * * * * * * * * * * * *
 *       SINGLETON-RELATED CONTENT       *
 * * * * * * * * * * * * * * * * * * * * */
std::atomic<ResourceLoader*> ResourceLoader::P_SHARED_INSTANCE(nullptr);

void ResourceLoader::initialize(int nWorkerCount, size_t nMaxInFlightBytes)
{
    if (P_SHARED_INSTANCE.load())
    {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "[ResourceLoader] initialize() called twice, ignored");
        return;
    }
    P_SHARED_INSTANCE.store(new ResourceLoader(nWorkerCount, nMaxInFlightBytes));
}

void ResourceLoader::destroy()
{
    delete P_SHARED_INSTANCE.exchange(nullptr);
}

ResourceLoader* ResourceLoader::getInstance()
{
    return P_SHARED_INSTANCE.load();
}

bool ResourceLoader::hasInstance()
{
    return P_SHARED_INSTANCE.load() != nullptr;
}
/* * * * * * * * * * * * * * * * * * * * */
