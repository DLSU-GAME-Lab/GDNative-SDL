#pragma once

class AResourceManager;
class AResource;

// ---------------------------------------------------------------------------
// IResourceListener: lets a system react when a resource is loaded or goes away,
// so managers don't need hard-coded calls into each other (for example the
// shader materials that reference a normal map texture).
// Add it to a manager with AResourceManager::addListener().
// ---------------------------------------------------------------------------
class IResourceListener
{
public:
    virtual ~IResourceListener() {}

    // called after the resource is fully loaded and registered
    virtual void onResourceLoaded(AResourceManager* pManager, AResource* pResource) {}

    // called right before the resource is unloaded, it is still valid here
    virtual void onResourceUnloading(AResourceManager* pManager, AResource* pResource) {}
};
