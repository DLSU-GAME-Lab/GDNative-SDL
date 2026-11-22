#pragma once
#include "AResource.h"
#include "IResourceListener.h"
#include "ResourceLoader.h"
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// ---------------------------------------------------------------------------
// AResourceManager: registry for one kind of resource (TextureManager,
// AudioManager, ...). It owns the resources, counts references to them and tells
// listeners when they come and go.
//
// Rules (they keep the later multithreading safe):
//   - the registry is only touched from the main thread;
//   - load() runs both stages on the calling thread; loadAsync() runs loadData() on
//     a ResourceLoader worker and finalize() on the main thread (see below);
//   - a key is loaded once: loading it again just adds a reference.
// A derived manager only has to say how to create its kind of resource.
//
// Loading in the background (loadAsync):
//   - the key is registered at once, in state QUEUED, with one reference. Until it
//     is LOADED it is "pending": find() and isLoaded() do not show it, so no reader
//     ever gets a half loaded resource, while getAll() lists it for tools;
//   - asking for a pending key again (load or loadAsync) only adds a reference; a
//     load() also waits for it, so it still means "available when it returns";
//   - the listeners hear onResourceLoaded() when the resource is finished, on the
//     main thread, inside ResourceLoader::update();
//   - when the last reference of a pending key is released (or it is unloaded) its
//     job is cancelled and the key is gone at once; nobody is told it was
//     unloaded, because nobody was told it was loaded;
//   - a failed key is removed, so it can be asked for again.
// A resource that is not LOADED may be used by a worker: only its key, path, state
// and reference count can be read (getMemoryBytes() included).
// ---------------------------------------------------------------------------
class AResourceManager
{
private:
    std::unordered_map<std::string, std::shared_ptr<AResource>> mapResource;
    std::vector<IResourceListener*> vecListener;

public:
    // called on the main thread when a loadAsync() ends: the key and how it ended
    typedef std::function<void(const std::string&, JobResult)> LoadCallback;

    AResourceManager();
    virtual ~AResourceManager();

    AResourceManager(const AResourceManager&) = delete;
    AResourceManager& operator=(const AResourceManager&) = delete;

    // "TextureManager", ... for logs and the debug panel
    virtual const char* getName() const = 0;

    // Loads the resource (both stages, on this thread). If the key is already
    // loaded it only adds a reference. Returns false when loading failed; nothing
    // is kept in that case, so it can be tried again.
    bool load(const std::string& strPath, const std::string& strKey);

    // Starts loading in the background and returns at once. A higher priority is
    // loaded first. The callback (may be empty) is called on the main thread, from
    // ResourceLoader::update(), with LOADED, FAILED or CANCELLED; for a key that is
    // already loaded it is called before this function returns. Returns false when
    // nothing could be started (the resource could not be created, or it was loaded
    // synchronously and that failed). Without a loader or workers it falls back to
    // load(), so callers need no second code path.
    bool loadAsync(const std::string& strPath, const std::string& strKey, int nPriority = 0, LoadCallback onFinished = LoadCallback());

    // true while the key is queued, loading or decoded but not finalized yet
    bool isPending(const std::string& strKey) const;

    // Blocks, calling ResourceLoader::update(), until the key is no longer pending.
    // Returns true when it ended up LOADED. For code that has to have a resource now.
    // Callbacks of other jobs run while it waits.
    bool waitFor(const std::string& strKey);

    // adds a reference to a resource that is already loaded
    bool addRef(const std::string& strKey);

    // removes one reference, the resource is unloaded when none are left
    void release(const std::string& strKey);

    // unloads right away whatever the reference count says
    void unload(const std::string& strKey);
    void unloadAll();

    // the LOADED resource of this key, nullptr when there is none or it is still pending
    AResource* find(const std::string& strKey) const;
    bool isLoaded(const std::string& strKey) const;

    size_t getCount() const { return mapResource.size(); }   // pending keys included
    size_t getMemoryBytes() const;                           // LOADED resources only

    // a snapshot of the resources, pending ones included, for tools such as the debug
    // panel. Only call getMemoryBytes() on the ones whose state is LOADED.
    std::vector<AResource*> getAll() const;

    void addListener(IResourceListener* pListener);
    void removeListener(IResourceListener* pListener);

    // every manager that exists, in creation order
    static const std::vector<AResourceManager*>& getManagers();

protected:
    // creates an empty resource of this manager's type (nothing is loaded yet)
    virtual AResource* createResource(const std::string& strKey, const std::string& strPath) = 0;

    // tell the listeners; for a manager that rebuilds a loaded resource in place (TextureManager
    // after a render device reset): "unloading" before the old GPU objects go, "loaded" after the new ones exist
    void notifyLoaded(AResource* pResource);
    void notifyUnloading(AResource* pResource);

private:
    // a loadAsync() that has not ended yet
    struct PendingLoad
    {
        ResourceLoader::JobId nJob = 0;
        std::shared_ptr<AResource> pResource;
        std::vector<LoadCallback> vecCallback;
    };

    std::unordered_map<std::string, PendingLoad> mapPending;

    static bool isAlive(const AResourceManager* pManager);
    void onJobFinished(const std::string& strKey, const std::shared_ptr<AResource>& pResource, JobResult result);
    void destroyResource(const std::string& strKey, bool bNotify);
};
