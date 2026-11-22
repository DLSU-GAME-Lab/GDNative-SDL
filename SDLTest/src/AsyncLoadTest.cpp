// ---------------------------------------------------------------------------
// Test for AResourceManager::loadAsync (phase 6): the registry rules around a key
// that is loading in the background. Compiled only with RESOURCE_ASYNC_TEST defined:
//   g++ -std=c++20 -DRESOURCE_ASYNC_TEST AsyncLoadTest.cpp AResourceManager.cpp ResourceLoader.cpp AResource.cpp AssetPath.cpp ThreadGuard.cpp -lSDL3
// Exit code 0 means every check passed.
// ---------------------------------------------------------------------------
#ifdef RESOURCE_ASYNC_TEST

#define _CRT_SECURE_NO_WARNINGS
#include "AResourceManager.h"
#include "ResourceLoader.h"
#include "ThreadGuard.h"
#include <SDL3/SDL.h>
#include <atomic>
#include <cstdio>
#include <map>
#include <memory>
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

static std::atomic<int> g_nLive(0);
static std::atomic<int> g_nUnload(0);

struct FakeConfig
{
    int nDelayMs = 0;
    bool bLoadOk = true;
    bool bFinalizeOk = true;
};

class FakeResource : public AResource
{
public:
    FakeConfig cfg;
    std::atomic<bool> bStarted;
    SDL_ThreadID nLoadThread = 0;
    SDL_ThreadID nFinalizeThread = 0;

    FakeResource(const std::string& strKey, const std::string& strPath, const FakeConfig& cfg)
        : AResource(strKey, strPath), cfg(cfg), bStarted(false)
    {
        g_nLive++;
    }
    ~FakeResource() override { g_nLive--; }

    const char* getTypeName() const override { return "fake"; }

    bool loadData() override
    {
        this->nLoadThread = SDL_GetCurrentThreadID();
        this->bStarted = true;
        for (int i = 0; i < this->cfg.nDelayMs && !this->isCancelled(); i++) SDL_Delay(1);
        if (this->isCancelled()) return false;
        if (!this->cfg.bLoadOk)
        {
            this->setError("fake load failure");
            return false;
        }
        return true;
    }

    bool finalize() override
    {
        this->nFinalizeThread = SDL_GetCurrentThreadID();
        return this->cfg.bFinalizeOk;
    }

    void unload() override { g_nUnload++; }
    size_t getMemoryBytes() const override { return 10; }
};

class FakeManager : public AResourceManager
{
public:
    std::map<std::string, FakeConfig> mapConfig;
    std::vector<FakeResource*> vecCreated;   // observers only, may dangle after a resource dies

    const char* getName() const override { return "FakeManager"; }

    FakeResource* last() { return this->vecCreated.back(); }

protected:
    AResource* createResource(const std::string& strKey, const std::string& strPath) override
    {
        FakeResource* pResource = new FakeResource(strKey, strPath, this->mapConfig[strKey]);
        this->vecCreated.push_back(pResource);
        return pResource;
    }
};

class CountListener : public IResourceListener
{
public:
    int nLoaded = 0;
    int nUnloading = 0;
    void onResourceLoaded(AResourceManager*, AResource*) override { nLoaded++; }
    void onResourceUnloading(AResourceManager*, AResource*) override { nUnloading++; }
};

static void pump(int nMs)
{
    Uint64 nStart = SDL_GetTicks();
    while (SDL_GetTicks() - nStart < (Uint64)nMs)
    {
        ResourceLoader::getInstance()->update(4.0f);
        SDL_Delay(1);
    }
}

static bool pumpUntil(const std::function<bool()>& done, int nTimeoutMs)
{
    Uint64 nStart = SDL_GetTicks();
    while (!done())
    {
        if (SDL_GetTicks() - nStart > (Uint64)nTimeoutMs) return false;
        ResourceLoader::getInstance()->update(4.0f);
        SDL_Delay(1);
    }
    return true;
}

// ---------------------------------------------------------------------------
static void testBasic()
{
    std::printf("basic async load\n");
    ResourceLoader::initialize(2, 0);
    {
        FakeManager manager;
        CountListener listener;
        manager.addListener(&listener);
        manager.mapConfig["a"].nDelayMs = 20;

        JobResult result = JobResult::FAILED;
        int nCalls = 0;
        bool bOnMain = false;
        CHECK(manager.loadAsync("fake/a.bin", "a", 0, [&](const std::string& strKey, JobResult r)
            { result = r; nCalls++; bOnMain = ThreadGuard::isMainThread() && strKey == "a"; }));

        // pending: registered, but not visible to readers
        CHECK(manager.isPending("a"));
        CHECK(manager.getCount() == 1);
        CHECK(manager.find("a") == nullptr);
        CHECK(!manager.isLoaded("a"));
        CHECK(manager.getAll().size() == 1);
        CHECK(manager.getAll()[0]->getRefCount() == 1);
        CHECK(manager.getMemoryBytes() == 0);   // not counted while pending

        CHECK(pumpUntil([&] { return nCalls > 0; }, 5000));
        CHECK(nCalls == 1);
        CHECK(result == JobResult::LOADED);
        CHECK(bOnMain);
        CHECK(!manager.isPending("a"));
        CHECK(manager.find("a") != nullptr);
        CHECK(manager.isLoaded("a"));
        CHECK(listener.nLoaded == 1);
        CHECK(manager.getMemoryBytes() == 10);
        FakeResource* pRes = static_cast<FakeResource*>(manager.find("a"));
        CHECK(pRes->nLoadThread != ThreadGuard::getMainThreadId());
        CHECK(pRes->nFinalizeThread == ThreadGuard::getMainThreadId());

        // an already loaded key: reference + immediate callback
        int nAgain = 0;
        CHECK(manager.loadAsync("fake/a.bin", "a", 0, [&](const std::string&, JobResult r) { if (r == JobResult::LOADED) nAgain++; }));
        CHECK(nAgain == 1);
        CHECK(pRes->getRefCount() == 2);

        manager.release("a");
        manager.release("a");
        CHECK(manager.getCount() == 0);
        CHECK(listener.nUnloading == 1);
    }
    ResourceLoader::destroy();
    CHECK(g_nLive.load() == 0);
}

// ---------------------------------------------------------------------------
static void testSharedKey()
{
    std::printf("same key twice, and a synchronous load of a pending key\n");
    ResourceLoader::initialize(2, 0);
    {
        FakeManager manager;
        manager.mapConfig["b"].nDelayMs = 30;
        manager.mapConfig["c"].nDelayMs = 60;

        int nFirst = 0, nSecond = 0;
        CHECK(manager.loadAsync("fake/b.bin", "b", 0, [&](const std::string&, JobResult r) { if (r == JobResult::LOADED) nFirst++; }));
        CHECK(manager.loadAsync("fake/b.bin", "b", 0, [&](const std::string&, JobResult r) { if (r == JobResult::LOADED) nSecond++; }));
        CHECK(manager.getAll().size() == 1);          // one resource, one job
        CHECK(manager.getAll()[0]->getRefCount() == 2);
        CHECK(pumpUntil([&] { return nFirst > 0 && nSecond > 0; }, 5000));
        CHECK(nFirst == 1 && nSecond == 1);

        // load() on a pending key waits for it
        CHECK(manager.loadAsync("fake/c.bin", "c", 0));
        CHECK(manager.isPending("c"));
        CHECK(manager.load("fake/c.bin", "c"));
        CHECK(manager.isLoaded("c"));
        CHECK(!manager.isPending("c"));
        CHECK(manager.getAll().size() == 2);
        CHECK(manager.find("c")->getRefCount() == 2);

        manager.unloadAll();
        CHECK(manager.getCount() == 0);
    }
    ResourceLoader::destroy();
    CHECK(g_nLive.load() == 0);
}

// ---------------------------------------------------------------------------
static void testCancelByRelease()
{
    std::printf("release / unload while loading\n");
    g_nUnload = 0;
    ResourceLoader::initialize(1, 0);
    {
        FakeManager manager;
        CountListener listener;
        manager.addListener(&listener);

        // running when it is released
        manager.mapConfig["slow"].nDelayMs = 300;
        JobResult result = JobResult::LOADED;
        int nCalls = 0;
        CHECK(manager.loadAsync("fake/slow.bin", "slow", 0, [&](const std::string&, JobResult r) { result = r; nCalls++; }));
        FakeResource* pSlow = manager.last();
        while (!pSlow->bStarted.load()) SDL_Delay(1);

        manager.release("slow");                   // the only reference: cancel
        CHECK(nCalls == 1);                        // told at once
        CHECK(result == JobResult::CANCELLED);
        CHECK(manager.getCount() == 0);            // gone from the registry at once
        CHECK(!manager.isPending("slow"));

        // queued when it is unloaded, with two references (forced unload)
        manager.mapConfig["queued"].nDelayMs = 0;
        int nQueued = 0;
        manager.loadAsync("fake/q.bin", "queued", 0, [&](const std::string&, JobResult r) { if (r == JobResult::CANCELLED) nQueued++; });
        manager.loadAsync("fake/q.bin", "queued", 0, [&](const std::string&, JobResult r) { if (r == JobResult::CANCELLED) nQueued++; });
        manager.unload("queued");
        CHECK(nQueued == 2);
        CHECK(manager.getCount() == 0);

        // the key can be asked for again straight away, while the old job is still dying
        manager.mapConfig["slow"].nDelayMs = 0;
        JobResult again = JobResult::FAILED;
        CHECK(manager.loadAsync("fake/slow.bin", "slow", 0, [&](const std::string&, JobResult r) { again = r; }));
        CHECK(pumpUntil([&] { return manager.isLoaded("slow"); }, 5000));
        CHECK(again == JobResult::LOADED);

        pump(50);   // let the loader finish with the cancelled jobs
        CHECK(listener.nLoaded == 1);          // only "slow" the second time
        CHECK(listener.nUnloading == 0);       // nobody heard of the cancelled ones
        CHECK(g_nUnload.load() >= 2);          // but they were unloaded by the loader
        CHECK(ResourceLoader::getInstance()->isIdle());

        manager.unloadAll();
        CHECK(listener.nUnloading == 1);
    }
    ResourceLoader::destroy();
    CHECK(g_nLive.load() == 0);
}

// ---------------------------------------------------------------------------
static void testFailure()
{
    std::printf("failed loads\n");
    ResourceLoader::initialize(2, 0);
    {
        FakeManager manager;
        CountListener listener;
        manager.addListener(&listener);
        manager.mapConfig["bad"].bLoadOk = false;
        manager.mapConfig["badfin"].bFinalizeOk = false;

        JobResult r1 = JobResult::LOADED, r2 = JobResult::LOADED;
        int nDone = 0;
        manager.loadAsync("fake/bad.bin", "bad", 0, [&](const std::string&, JobResult r) { r1 = r; nDone++; });
        manager.loadAsync("fake/badfin.bin", "badfin", 0, [&](const std::string&, JobResult r) { r2 = r; nDone++; });
        CHECK(pumpUntil([&] { return nDone == 2; }, 5000));
        CHECK(r1 == JobResult::FAILED);
        CHECK(r2 == JobResult::FAILED);
        CHECK(manager.getCount() == 0);            // not kept
        CHECK(listener.nLoaded == 0);

        // a synchronous load of a key that fails while it is waited for
        manager.mapConfig["bad2"].bLoadOk = false;
        manager.loadAsync("fake/bad2.bin", "bad2", 0);
        CHECK(!manager.load("fake/bad2.bin", "bad2"));
        CHECK(manager.getCount() == 0);

        // asking again after a failure works
        manager.mapConfig["bad"].bLoadOk = true;
        JobResult r3 = JobResult::FAILED;
        manager.loadAsync("fake/bad.bin", "bad", 0, [&](const std::string&, JobResult r) { r3 = r; });
        CHECK(pumpUntil([&] { return manager.isLoaded("bad"); }, 5000));
        CHECK(r3 == JobResult::LOADED);
        manager.unloadAll();
    }
    ResourceLoader::destroy();
    CHECK(g_nLive.load() == 0);
}

// ---------------------------------------------------------------------------
static void testManagerDiesFirst()
{
    std::printf("manager destroyed while jobs are pending\n");
    ResourceLoader::initialize(2, 0);

    int nCalls = 0;
    {
        FakeManager* pManager = new FakeManager();
        for (int i = 0; i < 8; i++) pManager->mapConfig["k" + std::to_string(i)].nDelayMs = 30;
        for (int i = 0; i < 8; i++)
        {
            pManager->loadAsync("fake/k.bin", "k" + std::to_string(i), 0, [&](const std::string&, JobResult) { nCalls++; });
        }
        delete pManager;   // the jobs are still queued or running
    }

    pump(200);   // the loader finishes with them; nothing may touch the dead manager
    CHECK(nCalls == 0);   // the manager's own destructor does not call the callbacks
    CHECK(ResourceLoader::getInstance()->isIdle());

    ResourceLoader::destroy();
    CHECK(g_nLive.load() == 0);
}

// ---------------------------------------------------------------------------
static void testNoLoader()
{
    std::printf("no loader: falls back to a synchronous load\n");
    CHECK(!ResourceLoader::hasInstance());
    FakeManager manager;
    JobResult result = JobResult::FAILED;
    CHECK(manager.loadAsync("fake/s.bin", "s", 0, [&](const std::string&, JobResult r) { result = r; }));
    CHECK(result == JobResult::LOADED);        // already called
    CHECK(manager.isLoaded("s"));
    CHECK(!manager.isPending("s"));

    manager.mapConfig["t"].bLoadOk = false;
    JobResult bad = JobResult::LOADED;
    CHECK(!manager.loadAsync("fake/t.bin", "t", 0, [&](const std::string&, JobResult r) { bad = r; }));
    CHECK(bad == JobResult::FAILED);
    manager.unloadAll();
}

// ---------------------------------------------------------------------------
static void testChurn()
{
    std::printf("churn: many keys, random releases while loading\n");
    ResourceLoader::initialize(3, 4096);
    {
        FakeManager manager;
        CountListener listener;
        manager.addListener(&listener);

        std::mt19937 rng(7);
        const int N = 150;
        std::vector<int> vecCalls(N, 0);
        for (int i = 0; i < N; i++) manager.mapConfig["c" + std::to_string(i)].nDelayMs = (int)(rng() % 6);

        for (int i = 0; i < N; i++)
        {
            manager.loadAsync("fake/c.bin", "c" + std::to_string(i), (int)(rng() % 3),
                [&, i](const std::string&, JobResult) { vecCalls[i]++; });

            if (i % 3 == 0) ResourceLoader::getInstance()->update(1.0f);
            if (i > 10 && rng() % 4 == 0)
            {
                int nVictim = (int)(rng() % (unsigned)i);
                manager.unload("c" + std::to_string(nVictim));   // may be pending, loaded or gone
            }
        }

        CHECK(pumpUntil([&] { return ResourceLoader::getInstance()->isIdle(); }, 20000));

        // every request got exactly one callback; the survivors are all loaded
        bool bOnce = true;
        for (int i = 0; i < N; i++) if (vecCalls[i] != 1) bOnce = false;
        CHECK(bOnce);
        bool bNoPending = true;
        for (AResource* pRes : manager.getAll()) if (pRes->getState() != ResourceState::LOADED) bNoPending = false;
        CHECK(bNoPending);
        CHECK(manager.getCount() == (size_t)listener.nLoaded - (size_t)listener.nUnloading);

        manager.unloadAll();
        CHECK(manager.getCount() == 0);
    }
    ResourceLoader::destroy();
    CHECK(g_nLive.load() == 0);
}

int main()
{
    ThreadGuard::setMainThread();

    testNoLoader();       // before any loader exists
    testBasic();
    testSharedKey();
    testCancelByRelease();
    testFailure();
    testManagerDiesFirst();
    testChurn();

    std::printf("\n%d checks, %d failed\n", g_nChecks, g_nFailed);
    return g_nFailed == 0 ? 0 : 1;
}

#endif // RESOURCE_ASYNC_TEST
