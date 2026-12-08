#pragma once
#include "AResource.h"
#include <SDL3/SDL.h>
#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

// ---------------------------------------------------------------------------
// JobResult: how a job ended, given to its callback.
// ---------------------------------------------------------------------------
enum class JobResult
{
    LOADED,      // loadData() and finalize() both succeeded
    FAILED,      // one of them failed, getError() says why; nothing is kept
    CANCELLED    // cancel() was called (or the resource was cancelled); nothing is kept
};

// ---------------------------------------------------------------------------
// ResourceLoader: the worker pool behind asynchronous loading. It runs the first
// stage of a resource (AResource::loadData: read + decode) on worker threads and
// the second stage (AResource::finalize: GPU / device objects) on the main thread,
// a few milliseconds per frame.
//
//   main thread                      workers (SDL threads)
//   -----------                      ---------------------
//   submit(resource, priority) ----> pick the best queued job
//                                    loadData()  (no renderer, no managers)
//   update(budgetMs) <-------------- post the decoded job
//     finalize(), then the callback
//
// Rules:
//   - submit(), cancel(), update() and getStats() are main thread only; pause() and
//     resume() may be called from any thread (the Android lifecycle events arrive on
//     the UI thread);
//   - a worker only touches the job it was given and the loader's own queues,
//     never a manager, the renderer or any GPU object;
//   - a job keeps its resource alive (shared_ptr) until its callback has run;
//   - the callback always runs on the main thread, inside update(), exactly once
//     per job, except for jobs that are dropped by shutdown (see below);
//   - the bytes of decoded resources that are waiting for finalize() are capped
//     (backpressure): when the cap is reached the workers stop picking new jobs
//     until update() has finalized some. The cap is soft: it can be passed by the
//     jobs the other workers already have in hand, and a single resource bigger
//     than the cap still loads (when nothing else is in flight). The main thread
//     must keep calling update(), or a capped pool stops (a blocking wait has to
//     pump update() itself).
//
// Cancelling: cancel() marks the job and its resource. A job that has not started
// never runs. A running loadData() is not interrupted, but it can poll
// AResource::isCancelled() and return early. Either way the callback gets
// CANCELLED and the resource is unload()ed on the main thread, so a manager must
// not call unload() itself on a resource whose job is still pending: it cancels
// the job and lets update() do it (phase 6).
//
// Pausing (app in the background): the workers stop picking new jobs (a job that is
// running finishes) and update() finalizes nothing, so no GPU object is created while
// the app may not have a valid graphics context. resume() carries on where it stopped.
//
// Shutdown (destroy): queued jobs are dropped, running jobs are waited for, and
// every resource that was decoded but not finalized is unload()ed. No callback is
// called for any of them.
// ---------------------------------------------------------------------------
class ResourceLoader
{
public:
    typedef Uint64 JobId;   // 0 means "no job"
    typedef std::function<void(const std::shared_ptr<AResource>&, JobResult)> Callback;

    // default cap on decoded bytes waiting for finalize() (soft, see above)
    static constexpr size_t DEFAULT_MAX_IN_FLIGHT_BYTES = 32 * 1024 * 1024;

    struct Stats
    {
        size_t nWorkerCount = 0;
        bool bPaused = false;
        size_t nQueued = 0;            // waiting for a worker
        size_t nRunning = 0;           // loadData() is running
        size_t nWaiting = 0;           // decoded, waiting for update()
        size_t nInFlightBytes = 0;     // decoded bytes of the waiting jobs and the running ones that finished
        size_t nPeakInFlightBytes = 0;
        size_t nLoaded = 0;            // totals since initialize()
        size_t nFailed = 0;
        size_t nCancelled = 0;
    };

private:
    enum class JobStatus { QUEUED, RUNNING, DONE };
    typedef std::pair<int, JobId> QueueKey;   // (-priority, id): best priority first, then oldest first

    struct Job
    {
        JobId nId = 0;
        std::shared_ptr<AResource> pResource;
        int nPriority = 0;
        Callback onFinished;                  // main thread only
        QueueKey key;
        std::atomic<bool> bCancelled{ false };

        // the fields below are guarded by the loader's mutex
        JobStatus status = JobStatus::QUEUED;
        bool bDataOk = false;                 // loadData() succeeded (set by the worker)
        size_t nBytes = 0;                    // decoded bytes counted as in flight
    };

    SDL_Mutex* pMutex = nullptr;
    SDL_Condition* pWake = nullptr;           // workers wait here for a job or for room under the cap
    std::vector<SDL_Thread*> vecThread;

    // everything below is guarded by pMutex
    std::map<QueueKey, std::shared_ptr<Job>> mapQueue;               // jobs waiting for a worker
    std::unordered_map<JobId, std::shared_ptr<Job>> mapJob;          // every job that has not been finished yet
    std::deque<std::shared_ptr<Job>> dequeDone;                      // decoded (or failed), waiting for update()
    bool bQuit = false;
    JobId nNextId = 0;
    size_t nMaxInFlightBytes = DEFAULT_MAX_IN_FLIGHT_BYTES;          // 0 = no cap
    size_t nInFlightBytes = 0;
    size_t nPeakInFlightBytes = 0;
    size_t nRunning = 0;

    std::atomic<size_t> nDoneCount{ 0 };      // size of dequeDone, readable without the lock
    std::atomic<bool> bPaused{ false };       // set under the lock, readable without it

    size_t nLoaded = 0;                       // main thread only
    size_t nFailed = 0;
    size_t nCancelled = 0;

public:
    ~ResourceLoader();

    // Queues the resource for a worker. A higher priority goes first, jobs of the
    // same priority run in submission order. Returns 0 when it was not queued (no
    // resource, the resource is already queued or loading, no workers, shutting
    // down). The callback may be empty.
    JobId submit(std::shared_ptr<AResource> pResource, int nPriority = 0, Callback onFinished = Callback());

    // True when the job was still pending (its callback will say CANCELLED).
    bool cancel(JobId nId);

    // Finalizes decoded resources and calls their callbacks, until budgetMs is
    // used. At least one job is handled per call when one is waiting, so a tiny
    // budget still makes progress. Call it once per frame.
    void update(float fBudgetMs);

    // true when no job is queued, running or waiting
    bool isIdle() const;

    // See "Pausing" above. Safe from any thread.
    void pause();
    void resume();
    bool isPaused() const { return bPaused.load(); }

    Stats getStats() const;
    size_t getWorkerCount() const { return vecThread.size(); }
    void setMaxInFlightBytes(size_t nBytes);   // 0 = no cap

    /* * * * * * * * * * * * * * * * * * * * *
     *       SINGLETON-RELATED CONTENT       *
     * * * * * * * * * * * * * * * * * * * * */
private:
    static std::atomic<ResourceLoader*> P_SHARED_INSTANCE;   // atomic: the lifecycle event watch reads it from another thread

private:
    ResourceLoader(int nWorkerCount, size_t nMaxInFlightBytes);
    ResourceLoader(const ResourceLoader&) = delete;
    ResourceLoader& operator=(const ResourceLoader&) = delete;

private:
    static int SDLCALL workerMain(void* pData);
    void workerLoop();
    void finish(const std::shared_ptr<Job>& pJob);
    void shutdown();
    bool isBackedUp() const;                  // the lock must be held
    static bool isCancelled(const Job& job);

public:
    // nWorkerCount 0 = clamp(cores - 1, 1, 3); nMaxInFlightBytes 0 = no cap
    static void initialize(int nWorkerCount = 0, size_t nMaxInFlightBytes = DEFAULT_MAX_IN_FLIGHT_BYTES);
    static void destroy();

    static ResourceLoader* getInstance();
    static bool hasInstance();
    /* * * * * * * * * * * * * * * * * * * * */
};
