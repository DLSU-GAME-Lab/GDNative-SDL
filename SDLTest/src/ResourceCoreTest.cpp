// ---------------------------------------------------------------------------
// ResourceCoreTest.cpp: checks AssetPath, AResource and AResourceManager without
// a window or a renderer.
//
// Build it as a small console program next to the other sources and link SDL3
// (it only uses SDL's logging, file reading and timer):
//   AssetPath.cpp AResource.cpp AResourceManager.cpp ResourceCoreTest.cpp
// Define RESOURCE_CORE_TEST for that program only. Without it the whole file is
// skipped, so a project that picks up every .cpp (CMake glob) does not get a
// second main().
// Run it from any folder; it creates and deletes its own "Assets/test_resource" files.
// It prints "all N checks passed" and returns 0 when everything is fine.
// ---------------------------------------------------------------------------
#include <cstdio>   // keeps the file from being empty when the test is not selected

#ifdef RESOURCE_CORE_TEST

#include "AssetPath.h"
#include "AResourceManager.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#ifdef RESOURCE_TEST_STUB_SDL
// stand-ins for the few SDL functions the core uses, so the test can be built
// without linking SDL (used for the automatic check)
#include <cstdarg>
extern "C"
{
    void SDL_Log(const char* fmt, ...) { va_list a; va_start(a, fmt); std::vprintf(fmt, a); std::printf("\n"); va_end(a); }
    void SDL_LogError(int, const char* fmt, ...) { va_list a; va_start(a, fmt); std::printf("  [log error] "); std::vprintf(fmt, a); std::printf("\n"); va_end(a); }
    void SDL_LogWarn(int, const char* fmt, ...) { va_list a; va_start(a, fmt); std::printf("  [log warn] "); std::vprintf(fmt, a); std::printf("\n"); va_end(a); }
    const char* SDL_GetError(void) { return "stub: file not found"; }
    void SDL_free(void* p) { std::free(p); }
    void* SDL_LoadFile(const char* file, size_t* size)
    {
        std::ifstream stream(file, std::ios::binary);
        if (!stream.is_open()) return nullptr;
        std::string strData((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
        void* p = std::malloc(strData.empty() ? 1 : strData.size());
        if (!strData.empty()) std::memcpy(p, strData.data(), strData.size());
        *size = strData.size();
        return p;
    }
    SDL_IOStream* SDL_IOFromFile(const char* file, const char* mode)
    {
        std::ifstream* pStream = new std::ifstream(file, std::ios::binary);
        if (!pStream->is_open()) { delete pStream; return nullptr; }
        return (SDL_IOStream*)pStream;
    }
    bool SDL_CloseIO(SDL_IOStream* io) { delete (std::ifstream*)io; return true; }
    Uint64 SDL_GetPerformanceCounter(void) { return 0; }
    Uint64 SDL_GetPerformanceFrequency(void) { return 1000; }
}
#endif

static int nChecks = 0;
static int nFailed = 0;

#define CHECK(cond) do { nChecks++; if (!(cond)) { nFailed++; std::printf("FAILED line %d: %s\n", __LINE__, #cond); } } while (0)

// ---- a resource and a manager that only count what happens to them ----------
struct Counters
{
    int nLoadData = 0, nFinalize = 0, nUnload = 0;
    bool bFailLoadData = false, bFailFinalize = false;
};
static Counters counters;

class TestResource : public AResource
{
public:
    TestResource(const std::string& k, const std::string& p) : AResource(k, p) {}
    const char* getTypeName() const override { return "test"; }
    bool loadData() override
    {
        counters.nLoadData++;
        if (counters.bFailLoadData) { setError("loadData failed on purpose"); return false; }
        return true;
    }
    bool finalize() override
    {
        counters.nFinalize++;
        if (counters.bFailFinalize) { setError("finalize failed on purpose"); return false; }
        return true;
    }
    void unload() override { counters.nUnload++; }
    size_t getMemoryBytes() const override { return 1000; }
};

class TestManager : public AResourceManager
{
public:
    const char* getName() const override { return "TestManager"; }
protected:
    AResource* createResource(const std::string& k, const std::string& p) override { return new TestResource(k, p); }
};

struct RecordingListener : public IResourceListener
{
    std::vector<std::string> vecEvent;
    AResourceManager* pCheckManager = nullptr;
    void onResourceLoaded(AResourceManager*, AResource* r) override { vecEvent.push_back("loaded:" + r->getKey()); }
    void onResourceUnloading(AResourceManager*, AResource* r) override
    {
        // the resource must still be registered while the listener runs
        vecEvent.push_back(std::string("unloading:") + r->getKey() + (pCheckManager && pCheckManager->find(r->getKey()) ? ":valid" : ":gone"));
    }
};

static void writeFile(const std::string& path, const char* text)
{
    std::ofstream stream(path, std::ios::binary);
    if (stream.is_open()) stream << text;
}

static void testAssetPath()
{
    CHECK(AssetPath::resolveFor("textures/a.png", false) == "Assets/textures/a.png");
    CHECK(AssetPath::resolveFor("Assets/textures/a.png", false) == "Assets/textures/a.png");
    CHECK(AssetPath::resolveFor("textures\\a.png", false) == "Assets/textures/a.png");
    CHECK(AssetPath::resolveFor("textures/a.png", true) == "textures/a.png");
    CHECK(AssetPath::resolveFor("Assets/textures/a.png", true) == "textures/a.png");

    std::vector<std::string> v = AssetPath::candidates("x/Set1.PNG");
    CHECK(v.size() == 2 && v[0] == AssetPath::resolve("x/Set1.PNG") && v[1] == AssetPath::resolve("x/Set1.png"));
    v = AssetPath::candidates("x/Set1.png");
    CHECK(v.size() == 2 && v[1] == AssetPath::resolve("x/Set1.PNG"));
    v = AssetPath::candidates("x/Set1.Png");
    CHECK(v.size() == 3);
    v = AssetPath::candidates("x/noextension");
    CHECK(v.size() == 1);
    v = AssetPath::candidates("a.b/noextension");   // the dot belongs to the folder
    CHECK(v.size() == 1);

#ifndef __ANDROID__
    std::system("mkdir -p Assets/test_resource");
    writeFile("Assets/test_resource/Frame1.PNG", "abc");
    writeFile("Assets/test_resource/empty.txt", "");

    AssetBuffer buffer;
    std::string strError;
    CHECK(AssetPath::exists("test_resource/Frame1.PNG"));
    CHECK(AssetPath::exists("test_resource/Frame1.png"));            // found through the case fallback
    CHECK(!AssetPath::exists("test_resource/missing.png"));
    CHECK(AssetPath::read("test_resource/Frame1.png", buffer, &strError));
    CHECK(buffer.size() == 3 && buffer.data()[0] == 'a');
    CHECK(!AssetPath::read("test_resource/missing.png", buffer, &strError));
    CHECK(buffer.empty() && !strError.empty());
    CHECK(!AssetPath::read("test_resource/empty.txt", buffer, &strError));

    AssetBuffer moved;
    CHECK(AssetPath::read("test_resource/Frame1.PNG", buffer, &strError));
    moved = std::move(buffer);
    CHECK(buffer.empty() && !moved.empty());

    std::system("rm -rf Assets/test_resource");
#endif
}

static void testManager()
{
    TestManager manager;
    RecordingListener listener;
    listener.pCheckManager = &manager;
    manager.addListener(&listener);

    // load, reference counting
    counters = Counters();
    CHECK(manager.load("a.png", "A"));
    CHECK(manager.getCount() == 1 && manager.isLoaded("A"));
    CHECK(manager.find("A")->getRefCount() == 1);
    CHECK(manager.find("A")->getState() == ResourceState::LOADED);
    CHECK(counters.nLoadData == 1 && counters.nFinalize == 1);

    CHECK(manager.load("a.png", "A"));          // second load only adds a reference
    CHECK(counters.nLoadData == 1);
    CHECK(manager.find("A")->getRefCount() == 2);
    CHECK(manager.addRef("A") && manager.find("A")->getRefCount() == 3);
    CHECK(!manager.addRef("nope"));

    manager.release("A");
    manager.release("A");
    CHECK(manager.isLoaded("A") && manager.find("A")->getRefCount() == 1);
    CHECK(counters.nUnload == 0);
    manager.release("A");                       // last reference
    CHECK(!manager.isLoaded("A") && manager.getCount() == 0 && counters.nUnload == 1);
    manager.release("A");                       // already gone: a warning, nothing else
    CHECK(counters.nUnload == 1);

    // events, in order, and the resource is still valid while "unloading" runs
    CHECK(listener.vecEvent.size() == 2);
    CHECK(listener.vecEvent[0] == "loaded:A" && listener.vecEvent[1] == "unloading:A:valid");

    // failures leave nothing behind and can be retried
    counters = Counters();
    counters.bFailLoadData = true;
    CHECK(!manager.load("b.png", "B"));
    CHECK(manager.getCount() == 0 && !manager.find("B") && counters.nFinalize == 0 && counters.nUnload == 1);
    counters = Counters();
    counters.bFailFinalize = true;
    CHECK(!manager.load("b.png", "B"));
    CHECK(manager.getCount() == 0 && counters.nUnload == 1);
    counters = Counters();
    CHECK(manager.load("b.png", "B") && manager.isLoaded("B"));

    // forced unload ignores the reference count
    manager.addRef("B"); manager.addRef("B");
    manager.unload("B");
    CHECK(!manager.isLoaded("B"));
    manager.unload("B");                        // unknown key: nothing happens

    // memory and listing
    manager.load("c", "C"); manager.load("d", "D");
    CHECK(manager.getMemoryBytes() == 2000 && manager.getAll().size() == 2);

    // a listener that removes itself while it is called must not break anything
    struct SelfRemoving : public IResourceListener
    {
        AResourceManager* pManager; int nCalls = 0;
        void onResourceLoaded(AResourceManager*, AResource*) override { nCalls++; pManager->removeListener(this); }
    } selfRemoving;
    selfRemoving.pManager = &manager;
    manager.addListener(&selfRemoving);
    manager.load("e", "E");
    manager.load("f", "F");
    CHECK(selfRemoving.nCalls == 1);

    manager.removeListener(&listener);
    counters = Counters();
    manager.unloadAll();
    CHECK(manager.getCount() == 0 && counters.nUnload == 4);   // C, D, E, F

    // manager registry
    {
        TestManager second;
        CHECK(AResourceManager::getManagers().size() == 2);
        second.load("g", "G");
        counters = Counters();
    }   // destroyed: its resources are dropped without telling listeners
    CHECK(counters.nUnload == 1);
    CHECK(AResourceManager::getManagers().size() == 1);
}

int main()
{
    testAssetPath();
    testManager();

    if (nFailed == 0) std::printf("all %d checks passed\n", nChecks);
    else std::printf("%d of %d checks FAILED\n", nFailed, nChecks);
    return nFailed == 0 ? 0 : 1;
}

#endif // RESOURCE_CORE_TEST