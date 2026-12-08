#pragma once
#include <atomic>
#include <string>

// ---------------------------------------------------------------------------
// ResourceState: where a resource is in its life.
//   UNLOADED -> QUEUED -> LOADING -> READY -> LOADED     (QUEUED/LOADING/READY are set
//                                  \-> FAILED             by ResourceLoader)
// ---------------------------------------------------------------------------
enum class ResourceState
{
    UNLOADED,   // nothing held
    QUEUED,     // waiting for a worker thread
    LOADING,    // loadData() is running
    READY,      // data is decoded, waiting for finalize() on the main thread
    LOADED,     // usable
    FAILED      // loading failed, getError() says why
};

// ---------------------------------------------------------------------------
// AResource: one loaded asset (a texture, a font, a sound, ...).
//
// Loading is split in two stages so it can move to worker threads later:
//   loadData()  : read the file and decode it. WORKER-SAFE: it must not touch the
//                 renderer, the GPU, or any manager. It only fills the resource's
//                 own memory.
//   finalize()  : create the GPU / device objects (SDL_Texture, TTF_Font, ...).
//                 MAIN THREAD ONLY.
// unload() frees everything and must be safe to call in any state, including
// after a failed load.
// ---------------------------------------------------------------------------
class AResource
{
private:
    std::string strKey;
    std::string strPath;
    std::string strError;
    std::atomic<ResourceState> state;
    std::atomic<bool> bCancelled;
    int nRefCount;   // only touched on the main thread

public:
    AResource(const std::string& strKey, const std::string& strPath);
    virtual ~AResource();

    AResource(const AResource&) = delete;
    AResource& operator=(const AResource&) = delete;

    const std::string& getKey() const { return strKey; }
    const std::string& getPath() const { return strPath; }
    const std::string& getError() const { return strError; }
    ResourceState getState() const { return state.load(); }
    int getRefCount() const { return nRefCount; }
    bool isLoaded() const { return state.load() == ResourceState::LOADED; }

    // "texture", "font", "audio", ... used in logs and in the debug panel
    virtual const char* getTypeName() const = 0;

    virtual bool loadData() = 0;                // worker-safe stage
    virtual bool finalize() { return true; }    // main-thread stage
    virtual void unload() = 0;
    virtual size_t getMemoryBytes() const = 0;

    static const char* getStateName(ResourceState state);

protected:
    void setError(const std::string& strMessage) { strError = strMessage; }

    // the async loader sets this when the resource is no longer wanted
    bool isCancelled() const { return bCancelled.load(); }

private:
    friend class AResourceManager;
    friend class ResourceLoader;
};
