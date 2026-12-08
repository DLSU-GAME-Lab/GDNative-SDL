// ---------------------------------------------------------------------------
// Stress test for ResourceLoader (step 5.5). Compiled only with RESOURCE_LOADER_TEST
// defined, so the game's source glob does not link a second main():
//   g++ -std=c++20 -DRESOURCE_LOADER_TEST ResourceLoaderTest.cpp ResourceLoader.cpp AResource.cpp ThreadGuard.cpp -lSDL3
// It uses a fake resource with random delays, failures, cancels and a quit in the
// middle of loading. Exit code 0 means every check passed.
// ---------------------------------------------------------------------------
#ifdef RESOURCE_LOADER_TEST

#define _CRT_SECURE_NO_WARNINGS
#include "ResourceLoader.h"
#include "ThreadGuard.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <functional>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <vector>

static int g_nChecks = 0;
static int g_nFailed = 0;

#define CHECK(cond) \
    do { \
        g_nChecks++; \
        if (!(cond)) { g_nFailed++; std::printf("  FAILED line %d: %s\n", __LINE__, #cond); } \
    } while (0)

// ---------------------------------------------------------------------------
// FakeResource: loadData() sleeps, then succeeds or fails as configured. The globals
// count what happened so the tests can check that nothing leaks.
// ---------------------------------------------------------------------------
static std::atomic<int> g_nLive(0);               // FakeResource objects that exist
static std::atomic<int> g_nLoadData(0);
static std::atomic<int> g_nFinalize(0);
static std::atomic<int> g_nUnload(0);
static std::atomic<long long> g_nHeldBytes(0);    // decoded or finalized bytes not unloaded yet
static std::atomic<long long> g_nPeakDecoded(0);  // decoded bytes waiting for finalize, peak
static std::atomic<long long> g_nDecoded(0);
static std::atomic<int> g_nRunning(0);            // loadData() calls at the same time
static std::atomic<int> g_nPeakRunning(0);
static std::mutex g_orderMutex;
static std::vector<std::string> g_vecOrder;       // keys, in the order loadData() started

struct FakeConfig
{
    int nDelayMs = 0;
    bool bLoadOk = true;
    bool bFinalizeOk = true;
    size_t nBytes = 100;
};

class FakeResource : public AResource
{
public:
    FakeConfig cfg;
    std::atomic<SDL_ThreadID> nLoadThread;
    std::atomic<bool> bLoadStarted;
    SDL_ThreadID nFinalizeThread = 0;
    bool bFinalized = false;
    bool bDecoded = false;
    bool bHoldsBytes = false;   // counted in g_nHeldBytes until unload()
    std::atomic<int> nUnloadCalls;

    FakeResource(const std::string& strKey, const FakeConfig& cfg)
        : AResource(strKey, "fake/" + strKey), cfg(cfg), nLoadThread(0), bLoadStarted(false), nUnloadCalls(0)
    {
        g_nLive++;
    }
    ~FakeResource() override { g_nLive--; }

    const char* getTypeName() const override { return "fake"; }

    bool loadData() override
    {
        this->nLoadThread = SDL_GetCurrentThreadID();
        this->bLoadStarted = true;
        g_nLoadData++;

        int nNow = ++g_nRunning;
        int nPeak = g_nPeakRunning.load();
        while (nNow > nPeak && !g_nPeakRunning.compare_exchange_weak(nPeak, nNow)) {}

        {
            std::lock_guard<std::mutex> lock(g_orderMutex);
            g_vecOrder.push_back(this->getKey());
        }

        // sleep in 1 ms steps so a cancel can end it early
        for (int i = 0; i < this->cfg.nDelayMs && !this->isCancelled(); i++) SDL_Delay(1);

        g_nRunning--;

        if (this->isCancelled()) return false;
        if (!this->cfg.bLoadOk)
        {
            this->setError("fake load failure");
            return false;
        }

        this->bDecoded = true;
        this->bHoldsBytes = true;
        g_nHeldBytes += (long long)this->cfg.nBytes;
        long long nDecoded = (g_nDecoded += (long long)this->cfg.nBytes);
        long long nPeakDecoded = g_nPeakDecoded.load();
        while (nDecoded > nPeakDecoded && !g_nPeakDecoded.compare_exchange_weak(nPeakDecoded, nDecoded)) {}
        return true;
    }

    bool finalize() override
    {
        g_nFinalize++;
        this->nFinalizeThread = SDL_GetCurrentThreadID();
        if (this->bDecoded)
        {
            this->bDecoded = false;
            g_nDecoded -= (long long)this->cfg.nBytes;   // no longer waiting for the main thread
        }
        if (!this->cfg.bFinalizeOk)
        {
            this->setError("fake finalize failure");
            return false;
        }
        this->bFinalized = true;
        return true;
    }

    void unload() override
    {
        g_nUnload++;
        this->nUnloadCalls++;
        if (this->bDecoded)
        {
            this->bDecoded = false;
            g_nDecoded -= (long long)this->cfg.nBytes;
        }
        if (this->bHoldsBytes)
        {
            this->bHoldsBytes = false;
            g_nHeldBytes -= (long long)this->cfg.nBytes;
        }
        this->bFinalized = false;
    }

    size_t getMemoryBytes() const override { return this->bDecoded ? this->cfg.nBytes : 0; }
};

static std::shared_ptr<FakeResource> makeFake(const std::string& strKey, const FakeConfig& cfg)
{
    return std::make_shared<FakeResource>(strKey, cfg);
}

// calls update() until done() is true, or the timeout ends
static bool pumpUntil(const std::function<bool()>& done, int nTimeoutMs, float fBudgetMs)
{
    ResourceLoader* pLoader = ResourceLoader::getInstance();
    Uint64 nStart = SDL_GetTicks();
    while (!done())
    {
        if (SDL_GetTicks() - nStart > (Uint64)nTimeoutMs) return false;
        pLoader->update(fBudgetMs);
        SDL_Delay(1);
    }
    return true;
}

static void resetCounters()
{
    g_nLoadData = 0;
    g_nFinalize = 0;
    g_nUnload = 0;
    g_nPeakDecoded = 0;
    g_nPeakRunning = 0;
    std::lock_guard<std::mutex> lock(g_orderMutex);
    g_vecOrder.clear();
}

// ---------------------------------------------------------------------------
// 1. many jobs, random delays and priorities
// ---------------------------------------------------------------------------
static void testManyJobs()
{
    std::printf("many jobs\n");
    resetCounters();
    ResourceLoader::initialize(3, 0);
    ResourceLoader* pLoader = ResourceLoader::getInstance();

    const int N = 200;
    std::mt19937 rng(1234);
    std::vector<std::shared_ptr<FakeResource>> vecRes;
    std::vector<int> vecCalls(N, 0);
    std::vector<JobResult> vecResult(N, JobResult::FAILED);
    bool bCallbackOnMain = true;
    int nDone = 0;

    for (int i = 0; i < N; i++)
    {
        FakeConfig cfg;
        cfg.nDelayMs = (int)(rng() % 5);
        vecRes.push_back(makeFake("many_" + std::to_string(i), cfg));
    }
    for (int i = 0; i < N; i++)
    {
        int nPriority = (int)(rng() % 5) - 2;
        ResourceLoader::JobId nId = pLoader->submit(vecRes[i], nPriority,
            [&, i](const std::shared_ptr<AResource>&, JobResult result)
            {
                vecCalls[i]++;
                vecResult[i] = result;
                nDone++;
                if (!ThreadGuard::isMainThread()) bCallbackOnMain = false;
            });
        CHECK(nId != 0);
    }

    CHECK(pumpUntil([&] { return nDone == N; }, 20000, 2.0f));

    bool bAllOnce = true, bAllLoaded = true, bThreads = true, bStates = true;
    for (int i = 0; i < N; i++)
    {
        if (vecCalls[i] != 1) bAllOnce = false;
        if (vecResult[i] != JobResult::LOADED) bAllLoaded = false;
        if (vecRes[i]->nLoadThread.load() == ThreadGuard::getMainThreadId()) bThreads = false;
        if (vecRes[i]->nFinalizeThread != ThreadGuard::getMainThreadId()) bThreads = false;
        if (vecRes[i]->getState() != ResourceState::LOADED) bStates = false;
    }
    CHECK(bAllOnce);
    CHECK(bAllLoaded);
    CHECK(bThreads);          // loadData off the main thread, finalize on it
    CHECK(bStates);
    CHECK(bCallbackOnMain);
    CHECK(g_nPeakRunning.load() <= 3);
    CHECK(pLoader->isIdle());
    CHECK(pLoader->getStats().nLoaded == (size_t)N);

    for (auto& pRes : vecRes) pRes->unload();
    vecRes.clear();
    ResourceLoader::destroy();
    CHECK(g_nLive.load() == 0);
}

// ---------------------------------------------------------------------------
// 2. priorities: with one worker, the best priority goes first, equal ones in order
// ---------------------------------------------------------------------------
static void testPriority()
{
    std::printf("priority\n");
    resetCounters();
    ResourceLoader::initialize(1, 0);
    ResourceLoader* pLoader = ResourceLoader::getInstance();

    FakeConfig slow; slow.nDelayMs = 60;
    FakeConfig fast;
    auto pBlocker = makeFake("blocker", slow);
    auto pLow = makeFake("low", fast);
    auto pMid1 = makeFake("mid1", fast);
    auto pHigh = makeFake("high", fast);
    auto pMid2 = makeFake("mid2", fast);

    int nDone = 0;
    auto count = [&](const std::shared_ptr<AResource>&, JobResult) { nDone++; };

    pLoader->submit(pBlocker, 0, count);
    while (!pBlocker->bLoadStarted.load()) SDL_Delay(1);   // the worker is busy now

    pLoader->submit(pLow, -5, count);
    pLoader->submit(pMid1, 0, count);
    pLoader->submit(pHigh, 10, count);
    pLoader->submit(pMid2, 0, count);

    CHECK(pumpUntil([&] { return nDone == 5; }, 5000, 4.0f));

    std::vector<std::string> vecExpected = { "blocker", "high", "mid1", "mid2", "low" };
    {
        std::lock_guard<std::mutex> lock(g_orderMutex);
        CHECK(g_vecOrder == vecExpected);
    }

    // the same resource twice while it is pending is refused
    auto pBusy = makeFake("busy", slow);
    CHECK(pLoader->submit(pBusy, 0) != 0);
    CHECK(pLoader->submit(pBusy, 0) == 0);
    CHECK(pumpUntil([&] { return pLoader->isIdle(); }, 5000, 4.0f));

    for (auto p : { pBlocker, pLow, pMid1, pHigh, pMid2, pBusy }) p->unload();
    ResourceLoader::destroy();
}

// ---------------------------------------------------------------------------
// 3. cancelling: queued, running and decoded-but-not-finalized
// ---------------------------------------------------------------------------
static void testCancel()
{
    std::printf("cancel\n");
    resetCounters();
    ResourceLoader::initialize(1, 0);
    ResourceLoader* pLoader = ResourceLoader::getInstance();

    FakeConfig slow; slow.nDelayMs = 300;
    FakeConfig fast;

    // running: the worker is inside loadData() when it is cancelled
    auto pRunning = makeFake("running", slow);
    JobResult resultRunning = JobResult::LOADED;
    bool bRunningCalled = false;
    ResourceLoader::JobId nRunning = pLoader->submit(pRunning, 0,
        [&](const std::shared_ptr<AResource>&, JobResult r) { resultRunning = r; bRunningCalled = true; });
    while (!pRunning->bLoadStarted.load()) SDL_Delay(1);

    // queued: it has not started and never will
    auto pQueued = makeFake("queued", fast);
    JobResult resultQueued = JobResult::LOADED;
    bool bQueuedCalled = false;
    ResourceLoader::JobId nQueued = pLoader->submit(pQueued, 0,
        [&](const std::shared_ptr<AResource>&, JobResult r) { resultQueued = r; bQueuedCalled = true; });

    CHECK(pLoader->cancel(nQueued));
    CHECK(pLoader->cancel(nRunning));
    CHECK(!pLoader->cancel(999999));   // unknown job

    CHECK(pumpUntil([&] { return bRunningCalled && bQueuedCalled; }, 5000, 4.0f));
    CHECK(resultRunning == JobResult::CANCELLED);
    CHECK(resultQueued == JobResult::CANCELLED);
    CHECK(!pQueued->bLoadStarted.load());      // never ran
    CHECK(pRunning->getState() == ResourceState::UNLOADED);
    CHECK(pQueued->getState() == ResourceState::UNLOADED);
    CHECK(g_nFinalize.load() == 0);

    // decoded and waiting: cancelled after loadData() finished, before update() ran
    auto pWaiting = makeFake("waiting", fast);
    JobResult resultWaiting = JobResult::LOADED;
    bool bWaitingCalled = false;
    ResourceLoader::JobId nWaiting = pLoader->submit(pWaiting, 0,
        [&](const std::shared_ptr<AResource>&, JobResult r) { resultWaiting = r; bWaitingCalled = true; });
    while (pWaiting->getState() != ResourceState::READY) SDL_Delay(1);   // no update() yet

    CHECK(pLoader->cancel(nWaiting));
    CHECK(pumpUntil([&] { return bWaitingCalled; }, 5000, 4.0f));
    CHECK(resultWaiting == JobResult::CANCELLED);
    CHECK(g_nFinalize.load() == 0);            // finalize never ran for a cancelled job
    CHECK(g_nDecoded.load() == 0);             // its decoded data was freed

    CHECK(pLoader->getStats().nCancelled == 3);
    CHECK(pLoader->isIdle());

    // a cancelled resource can be submitted again
    pWaiting->nUnloadCalls = 0;
    bool bAgain = false;
    JobResult resultAgain = JobResult::FAILED;
    CHECK(pLoader->submit(pWaiting, 0, [&](const std::shared_ptr<AResource>&, JobResult r) { resultAgain = r; bAgain = true; }) != 0);
    CHECK(pumpUntil([&] { return bAgain; }, 5000, 4.0f));
    CHECK(resultAgain == JobResult::LOADED);

    pWaiting->unload();
    ResourceLoader::destroy();
    CHECK(g_nLive.load() <= 3);   // only the three shared_ptrs of this test are left
}

// ---------------------------------------------------------------------------
// 4. failures in either stage
// ---------------------------------------------------------------------------
static void testFailures()
{
    std::printf("failures\n");
    resetCounters();
    ResourceLoader::initialize(2, 0);
    ResourceLoader* pLoader = ResourceLoader::getInstance();

    FakeConfig badLoad; badLoad.bLoadOk = false;
    FakeConfig badFinalize; badFinalize.bFinalizeOk = false;
    auto pBadLoad = makeFake("bad_load", badLoad);
    auto pBadFinalize = makeFake("bad_finalize", badFinalize);

    JobResult resultLoad = JobResult::LOADED, resultFinalize = JobResult::LOADED;
    int nDone = 0;
    pLoader->submit(pBadLoad, 0, [&](const std::shared_ptr<AResource>&, JobResult r) { resultLoad = r; nDone++; });
    pLoader->submit(pBadFinalize, 0, [&](const std::shared_ptr<AResource>&, JobResult r) { resultFinalize = r; nDone++; });

    CHECK(pumpUntil([&] { return nDone == 2; }, 5000, 4.0f));
    CHECK(resultLoad == JobResult::FAILED);
    CHECK(resultFinalize == JobResult::FAILED);
    CHECK(pBadLoad->getState() == ResourceState::FAILED);
    CHECK(pBadFinalize->getState() == ResourceState::FAILED);
    CHECK(pBadLoad->getError() == "fake load failure");
    CHECK(pBadFinalize->getError() == "fake finalize failure");
    CHECK(pBadLoad->nUnloadCalls.load() == 1);       // what was loaded before the failure is freed
    CHECK(pBadFinalize->nUnloadCalls.load() == 1);
    CHECK(pLoader->getStats().nFailed == 2);
    CHECK(g_nDecoded.load() == 0);

    ResourceLoader::destroy();
}

// ---------------------------------------------------------------------------
// 5. memory cap: decoded bytes waiting for the main thread stay near the cap
// ---------------------------------------------------------------------------
static void testBackpressure()
{
    std::printf("backpressure\n");
    resetCounters();
    const size_t CAP = 1000;
    const size_t JOB_BYTES = 600;
    const int WORKERS = 3;
    ResourceLoader::initialize(WORKERS, CAP);
    ResourceLoader* pLoader = ResourceLoader::getInstance();

    const int N = 40;
    std::vector<std::shared_ptr<FakeResource>> vecRes;
    int nDone = 0;
    FakeConfig cfg; cfg.nBytes = JOB_BYTES; cfg.nDelayMs = 1;
    for (int i = 0; i < N; i++)
    {
        vecRes.push_back(makeFake("cap_" + std::to_string(i), cfg));
        pLoader->submit(vecRes.back(), 0, [&](const std::shared_ptr<AResource>&, JobResult) { nDone++; });
    }

    // a slow main thread: one finalize every 5 ms, so the workers get ahead of it
    Uint64 nStart = SDL_GetTicks();
    while (nDone < N && SDL_GetTicks() - nStart < 20000)
    {
        pLoader->update(0.0f);
        SDL_Delay(5);
    }
    CHECK(nDone == N);                                                   // no deadlock
    CHECK((size_t)g_nPeakDecoded.load() <= CAP + (size_t)WORKERS * JOB_BYTES);
    CHECK(pLoader->getStats().nPeakInFlightBytes <= CAP + (size_t)WORKERS * JOB_BYTES);
    CHECK(g_nPeakDecoded.load() > 0);

    // a resource bigger than the cap still loads (it runs alone)
    FakeConfig big; big.nBytes = CAP * 5;
    auto pBig = makeFake("big", big);
    bool bBig = false;
    pLoader->submit(pBig, 0, [&](const std::shared_ptr<AResource>&, JobResult r) { bBig = (r == JobResult::LOADED); });
    CHECK(pumpUntil([&] { return bBig; }, 5000, 4.0f));

    for (auto& pRes : vecRes) pRes->unload();
    pBig->unload();
    ResourceLoader::destroy();
}

// ---------------------------------------------------------------------------
// 6. the budget: one job per call at least, and no more than the budget allows
// ---------------------------------------------------------------------------
static void testBudget()
{
    std::printf("budget\n");
    resetCounters();
    ResourceLoader::initialize(2, 0);
    ResourceLoader* pLoader = ResourceLoader::getInstance();

    const int N = 10;
    std::vector<std::shared_ptr<FakeResource>> vecRes;
    int nDone = 0;
    FakeConfig cfg;
    for (int i = 0; i < N; i++)
    {
        vecRes.push_back(makeFake("budget_" + std::to_string(i), cfg));
        pLoader->submit(vecRes.back(), 0, [&](const std::shared_ptr<AResource>&, JobResult) { nDone++; });
    }

    // wait until every job is decoded, without calling update()
    Uint64 nStart = SDL_GetTicks();
    while (pLoader->getStats().nWaiting < (size_t)N && SDL_GetTicks() - nStart < 5000) SDL_Delay(1);
    CHECK(pLoader->getStats().nWaiting == (size_t)N);
    CHECK(nDone == 0);   // nothing finalizes by itself

    pLoader->update(0.0f);
    CHECK(nDone == 1);   // a zero budget still handles one job
    pLoader->update(0.0f);
    CHECK(nDone == 2);
    pLoader->update(100000.0f);
    CHECK(nDone == N);   // a big budget handles the rest at once
    CHECK(pLoader->isIdle());

    for (auto& pRes : vecRes) pRes->unload();
    ResourceLoader::destroy();
}

// ---------------------------------------------------------------------------
// 7. quit in the middle of loading: no hang, no leak, no callback after destroy
// ---------------------------------------------------------------------------
static void testShutdown()
{
    std::printf("shutdown\n");
    resetCounters();
    ResourceLoader::initialize(2, 2000);
    ResourceLoader* pLoader = ResourceLoader::getInstance();

    const int N = 60;
    std::mt19937 rng(99);
    std::vector<std::shared_ptr<FakeResource>> vecRes;
    int nCallbacks = 0;
    for (int i = 0; i < N; i++)
    {
        FakeConfig cfg;
        cfg.nDelayMs = 2 + (int)(rng() % 8);
        cfg.nBytes = 500;
        vecRes.push_back(makeFake("quit_" + std::to_string(i), cfg));
        pLoader->submit(vecRes.back(), (int)(rng() % 3), [&](const std::shared_ptr<AResource>&, JobResult) { nCallbacks++; });
    }

    // let some of them finish and some be finalized, then quit with the rest pending
    Uint64 nStart = SDL_GetTicks();
    while (nCallbacks < 10 && SDL_GetTicks() - nStart < 5000)
    {
        pLoader->update(2.0f);
        SDL_Delay(1);
    }
    int nBeforeDestroy = nCallbacks;
    CHECK(nBeforeDestroy >= 10);

    ResourceLoader::destroy();   // must return: no deadlock
    CHECK(nCallbacks == nBeforeDestroy);   // no callback while shutting down

    int nPending = 0, nLoaded = 0;
    for (auto& pRes : vecRes)
    {
        ResourceState state = pRes->getState();
        if (state == ResourceState::QUEUED || state == ResourceState::LOADING || state == ResourceState::READY) nPending++;
        if (state == ResourceState::LOADED) nLoaded++;
    }
    CHECK(nPending == 0);              // nothing is left half loaded
    CHECK(g_nDecoded.load() == 0);     // decoded data that was never finalized was freed
    CHECK(nLoaded >= 10);              // finalized ones stay loaded; their owner unloads them

    for (auto& pRes : vecRes)
    {
        if (pRes->getState() == ResourceState::LOADED) pRes->unload();
    }
    CHECK(g_nHeldBytes.load() == 0);
    vecRes.clear();
    CHECK(g_nLive.load() == 0);

    // submitting with no loader is the caller's problem, but destroy() twice is fine
    ResourceLoader::destroy();
    CHECK(!ResourceLoader::hasInstance());
}

// ---------------------------------------------------------------------------
// 8. pause / resume: no new job and no finalize while paused, everything carries on after
// ---------------------------------------------------------------------------
static void testPause()
{
    std::printf("pause and resume\n");
    resetCounters();
    ResourceLoader::initialize(2, 0);
    ResourceLoader* pLoader = ResourceLoader::getInstance();

    FakeConfig slow; slow.nDelayMs = 40;
    FakeConfig fast;
    auto pRunning = makeFake("pause_running", slow);
    int nDone = 0;
    auto count = [&](const std::shared_ptr<AResource>&, JobResult) { nDone++; };

    pLoader->submit(pRunning, 0, count);
    while (!pRunning->bLoadStarted.load()) SDL_Delay(1);

    pLoader->pause();                                   // from the main thread here, any thread is allowed
    CHECK(pLoader->isPaused());
    CHECK(pLoader->getStats().bPaused);

    std::vector<std::shared_ptr<FakeResource>> vecRes;
    for (int i = 0; i < 6; i++)
    {
        vecRes.push_back(makeFake("pause_" + std::to_string(i), fast));
        pLoader->submit(vecRes.back(), 0, count);
    }

    // the job that was running finishes; nothing new starts, and nothing is finalized
    Uint64 nStart = SDL_GetTicks();
    while (pRunning->getState() != ResourceState::READY && SDL_GetTicks() - nStart < 5000) SDL_Delay(1);
    CHECK(pRunning->getState() == ResourceState::READY);
    for (int i = 0; i < 30; i++) { pLoader->update(100.0f); SDL_Delay(2); }
    CHECK(nDone == 0);                                  // update() did nothing while paused
    CHECK(pRunning->getState() == ResourceState::READY);
    for (auto& pRes : vecRes) CHECK(!pRes->bLoadStarted.load());
    CHECK(pLoader->getStats().nQueued == 6);

    // cancelling still works while paused
    CHECK(!pLoader->cancel(987654));                    // an unknown id is simply refused

    pLoader->resume();
    CHECK(!pLoader->isPaused());
    CHECK(pumpUntil([&] { return nDone == 7; }, 5000, 4.0f));
    CHECK(pRunning->getState() == ResourceState::LOADED);

    // quitting while paused does not hang
    pLoader->pause();
    auto pLate = makeFake("pause_late", fast);
    pLoader->submit(pLate, 0, count);
    pRunning->unload();
    for (auto& pRes : vecRes) pRes->unload();
    ResourceLoader::destroy();
    CHECK(pLate->getState() == ResourceState::UNLOADED);
    CHECK(g_nHeldBytes.load() == 0);
}

int main()
{
    ThreadGuard::setMainThread();
    CHECK(ThreadGuard::isMainThread());

    testManyJobs();
    testPriority();
    testCancel();
    testFailures();
    testBackpressure();
    testBudget();
    testShutdown();
    testPause();

    std::printf("\n%d checks, %d failed\n", g_nChecks, g_nFailed);
    return g_nFailed == 0 ? 0 : 1;
}

#endif // RESOURCE_LOADER_TEST
