#include "AResourceManager.h"
#include "AssetTimer.h"
#include "AssetPath.h"
#include "ThreadGuard.h"
#include <SDL3/SDL.h>
#include <algorithm>

// all managers, so tools can list them. A function-local static avoids any
// static-initialisation order problem.
// how long one ResourceLoader::update() may take while waitFor() is blocking anyway
static const float WAIT_BUDGET_MS = 50.0f;

static std::vector<AResourceManager*>& managerList()
{
    static std::vector<AResourceManager*> vecManager;
    return vecManager;
}

AResourceManager::AResourceManager()
{
    managerList().push_back(this);
}

// Derived managers call unloadAll() in their own destructor when listeners have
// to be told; here the resources are only dropped, because the derived part of
// the manager (and getName()) no longer exists.
AResourceManager::~AResourceManager()
{
    std::vector<std::string> vecKey;
    for (const auto& pair : mapResource) vecKey.push_back(pair.first);
    for (const std::string& strKey : vecKey) destroyResource(strKey, false);

    std::vector<AResourceManager*>& vecManager = managerList();
    vecManager.erase(std::remove(vecManager.begin(), vecManager.end(), this), vecManager.end());
}

const std::vector<AResourceManager*>& AResourceManager::getManagers()
{
    return managerList();
}

bool AResourceManager::load(const std::string& strPath, const std::string& strKey)
{
    ASSERT_MAIN_THREAD();

    auto it = mapResource.find(strKey);
    if (it != mapResource.end())
    {
        // a key is loaded once; a different path for it is most likely a mistake
        if (AssetPath::resolve(it->second->getPath()) != AssetPath::resolve(strPath))
        {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "[%s] '%s' is already loaded from '%s', ignoring the path '%s'",
                this->getName(), strKey.c_str(), it->second->getPath().c_str(), strPath.c_str());
        }

        it->second->nRefCount++;

        // still loading in the background: wait, so that load() keeps meaning
        // "available when it returns" (a failed wait removes the key and its references)
        if (this->isPending(strKey)) return this->waitFor(strKey);
        return true;
    }

    std::shared_ptr<AResource> pResource(this->createResource(strKey, strPath));
    if (!pResource)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[%s] can't create a resource for '%s'",
            this->getName(), strKey.c_str());
        return false;
    }

    bool bSuccess = false;
    {
        ASSET_TIMER(pResource->getTypeName(), strKey);

        pResource->state = ResourceState::LOADING;
        bSuccess = pResource->loadData() && pResource->finalize();
    }

    if (!bSuccess)
    {
        pResource->state = ResourceState::FAILED;
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[%s] failed to load '%s' (%s): %s",
            this->getName(), strKey.c_str(), strPath.c_str(), pResource->getError().c_str());
        pResource->unload();   // free whatever was loaded before the failure
        return false;
    }

    pResource->state = ResourceState::LOADED;
    pResource->nRefCount = 1;
    mapResource[strKey] = pResource;

    this->notifyLoaded(pResource.get());
    return true;
}

bool AResourceManager::isAlive(const AResourceManager* pManager)
{
    const std::vector<AResourceManager*>& vecManager = managerList();
    return std::find(vecManager.begin(), vecManager.end(), pManager) != vecManager.end();
}

// loadAsync: O(1) here (create, register, queue); the cost is paid by the worker
// (loadData) and by ResourceLoader::update (finalize).
bool AResourceManager::loadAsync(const std::string& strPath, const std::string& strKey, int nPriority, LoadCallback onFinished)
{
    ASSERT_MAIN_THREAD();

    auto it = mapResource.find(strKey);
    if (it != mapResource.end())
    {
        if (AssetPath::resolve(it->second->getPath()) != AssetPath::resolve(strPath))
        {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "[%s] '%s' is already loaded from '%s', ignoring the path '%s'",
                this->getName(), strKey.c_str(), it->second->getPath().c_str(), strPath.c_str());
        }

        it->second->nRefCount++;

        auto itPending = mapPending.find(strKey);
        if (itPending != mapPending.end())
        {
            if (onFinished) itPending->second.vecCallback.push_back(onFinished);   // told when the first request ends
        }
        else if (onFinished)
        {
            onFinished(strKey, JobResult::LOADED);
        }
        return true;
    }

    ResourceLoader* pLoader = ResourceLoader::hasInstance() ? ResourceLoader::getInstance() : nullptr;
    if (!pLoader || pLoader->getWorkerCount() == 0)
    {
        bool bSuccess = this->load(strPath, strKey);
        if (onFinished) onFinished(strKey, bSuccess ? JobResult::LOADED : JobResult::FAILED);
        return bSuccess;
    }

    std::shared_ptr<AResource> pResource(this->createResource(strKey, strPath));
    if (!pResource)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[%s] can't create a resource for '%s'",
            this->getName(), strKey.c_str());
        if (onFinished) onFinished(strKey, JobResult::FAILED);
        return false;
    }

    pResource->nRefCount = 1;
    mapResource[strKey] = pResource;

    PendingLoad pending;
    pending.pResource = pResource;
    if (onFinished) pending.vecCallback.push_back(onFinished);

    // the manager can be gone by the time the job ends (the loader is normally destroyed first)
    AResourceManager* pSelf = this;
    pending.nJob = pLoader->submit(pResource, nPriority,
        [pSelf, strKey, pResource](const std::shared_ptr<AResource>&, JobResult result)
        {
            if (!AResourceManager::isAlive(pSelf)) return;
            pSelf->onJobFinished(strKey, pResource, result);
        });

    if (pending.nJob == 0)
    {
        // refused (the loader is shutting down): do it here
        mapResource.erase(strKey);
        bool bSuccess = this->load(strPath, strKey);
        if (onFinished) onFinished(strKey, bSuccess ? JobResult::LOADED : JobResult::FAILED);
        return bSuccess;
    }

    mapPending[strKey] = pending;
    return true;
}

bool AResourceManager::isPending(const std::string& strKey) const
{
    return mapPending.find(strKey) != mapPending.end();
}

bool AResourceManager::waitFor(const std::string& strKey)
{
    ASSERT_MAIN_THREAD();

    while (this->isPending(strKey))
    {
        if (!ResourceLoader::hasInstance()) return false;   // nothing will ever finish it

        ResourceLoader::getInstance()->update(WAIT_BUDGET_MS);
        if (this->isPending(strKey)) SDL_Delay(1);
    }

    return this->isLoaded(strKey);
}

// onJobFinished: the main-thread end of a loadAsync(), called by the loader.
void AResourceManager::onJobFinished(const std::string& strKey, const std::shared_ptr<AResource>& pResource, JobResult result)
{
    auto it = mapResource.find(strKey);
    bool bCurrent = it != mapResource.end() && it->second == pResource;

    // this job is not what the registry holds any more (it was unloaded while it
    // loaded, and the key may have been asked for again): nobody owns it
    if (!bCurrent)
    {
        if (result == JobResult::LOADED)
        {
            pResource->unload();
            pResource->state = ResourceState::UNLOADED;
        }
        return;
    }

    std::vector<LoadCallback> vecCallback;
    auto itPending = mapPending.find(strKey);
    if (itPending != mapPending.end() && itPending->second.pResource == pResource)
    {
        vecCallback = std::move(itPending->second.vecCallback);
        mapPending.erase(itPending);
    }

    if (result == JobResult::LOADED)
    {
        this->notifyLoaded(pResource.get());
    }
    else
    {
        mapResource.erase(strKey);   // failed: not kept, so it can be asked for again
    }

    for (LoadCallback& onFinished : vecCallback)
    {
        if (onFinished) onFinished(strKey, result);
    }
}

bool AResourceManager::addRef(const std::string& strKey)
{
    ASSERT_MAIN_THREAD();

    auto it = mapResource.find(strKey);
    if (it == mapResource.end()) return false;

    it->second->nRefCount++;
    return true;
}

void AResourceManager::release(const std::string& strKey)
{
    ASSERT_MAIN_THREAD();

    auto it = mapResource.find(strKey);
    if (it == mapResource.end())
    {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "[%s] release: '%s' is not loaded",
            this->getName(), strKey.c_str());
        return;
    }

    it->second->nRefCount--;
    if (it->second->nRefCount <= 0)
    {
        this->destroyResource(strKey, true);
    }
}

void AResourceManager::unload(const std::string& strKey)
{
    ASSERT_MAIN_THREAD();

    if (mapResource.find(strKey) == mapResource.end()) return;
    this->destroyResource(strKey, true);
}

void AResourceManager::unloadAll()
{
    ASSERT_MAIN_THREAD();

    std::vector<std::string> vecKey;
    for (const auto& pair : mapResource) vecKey.push_back(pair.first);
    for (const std::string& strKey : vecKey) this->destroyResource(strKey, true);
}

AResource* AResourceManager::find(const std::string& strKey) const
{
    ASSERT_MAIN_THREAD();

    auto it = mapResource.find(strKey);
    if (it == mapResource.end() || !it->second->isLoaded()) return nullptr;
    return it->second.get();
}

bool AResourceManager::isLoaded(const std::string& strKey) const
{
    AResource* pResource = this->find(strKey);
    return pResource && pResource->isLoaded();
}

size_t AResourceManager::getMemoryBytes() const
{
    // a pending resource may be in use by a worker, so only finished ones are counted
    size_t nBytes = 0;
    for (const auto& pair : mapResource)
    {
        if (pair.second->isLoaded()) nBytes += pair.second->getMemoryBytes();
    }
    return nBytes;
}

std::vector<AResource*> AResourceManager::getAll() const
{
    std::vector<AResource*> vecResource;
    vecResource.reserve(mapResource.size());
    for (const auto& pair : mapResource) vecResource.push_back(pair.second.get());
    return vecResource;
}

void AResourceManager::addListener(IResourceListener* pListener)
{
    if (pListener) vecListener.push_back(pListener);
}

void AResourceManager::removeListener(IResourceListener* pListener)
{
    vecListener.erase(std::remove(vecListener.begin(), vecListener.end(), pListener), vecListener.end());
}

void AResourceManager::destroyResource(const std::string& strKey, bool bNotify)
{
    // copied first: the caller's reference may point into the map that is erased below
    const std::string strOwnKey = strKey;

    auto it = mapResource.find(strOwnKey);
    if (it == mapResource.end()) return;

    std::shared_ptr<AResource> pResource = it->second;

    // still loading in the background: the job is cancelled and the loader unloads
    // the resource from update(). Nobody heard it was loaded, so nobody is told.
    auto itPending = mapPending.find(strOwnKey);
    if (itPending != mapPending.end())
    {
        PendingLoad pending = std::move(itPending->second);
        mapPending.erase(itPending);
        mapResource.erase(strOwnKey);

        if (ResourceLoader::hasInstance()) ResourceLoader::getInstance()->cancel(pending.nJob);

        if (bNotify)
        {
            for (LoadCallback& onFinished : pending.vecCallback)
            {
                if (onFinished) onFinished(strOwnKey, JobResult::CANCELLED);
            }
        }
        return;
    }

    if (bNotify) this->notifyUnloading(pResource.get());

    pResource->bCancelled = true;
    pResource->unload();
    pResource->state = ResourceState::UNLOADED;
    mapResource.erase(strOwnKey);
}

// listeners may add or remove listeners while they are called, so a copy is used;
// a listener removed by an earlier listener in the same round is skipped
void AResourceManager::notifyLoaded(AResource* pResource)
{
    std::vector<IResourceListener*> vecCopy = vecListener;
    for (IResourceListener* pListener : vecCopy)
    {
        if (!pListener) continue;
        if (std::find(vecListener.begin(), vecListener.end(), pListener) == vecListener.end()) continue;
        pListener->onResourceLoaded(this, pResource);
    }
}

void AResourceManager::notifyUnloading(AResource* pResource)
{
    std::vector<IResourceListener*> vecCopy = vecListener;
    for (IResourceListener* pListener : vecCopy)
    {
        if (!pListener) continue;
        if (std::find(vecListener.begin(), vecListener.end(), pListener) == vecListener.end()) continue;
        pListener->onResourceUnloading(this, pResource);
    }
}