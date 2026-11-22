// ---------------------------------------------------------------------------
// Responsibilities: acquire and release the resources a group declares.
// ---------------------------------------------------------------------------

#include "ResourceGroup.h"
#include "TextureManager.h"
#include "AudioManager.h"
#include "FontManager.h"
#include "DataAssetManager.h"
#include "ShaderManager.h"
#include "AssetTimer.h"
#include "ThreadGuard.h"
#include "ResourceLoader.h"
#include <SDL3/SDL.h>
#include <algorithm>

// the shared groups, for releaseIdle(). Every group constructor touches this first,
// so it is built before the first group and destroyed after the last one.
static std::vector<ResourceGroup*>& sharedGroups()
{
    static std::vector<ResourceGroup*> vecShared;
    return vecShared;
}

ResourceGroup::ResourceGroup(const std::string& strName)
    : strName(strName)
    , pAsync(std::make_shared<AsyncState>())
{
    this->pAsync->pGroup = this;
    sharedGroups();
}

// a group that is still loaded when the program ends is released here; the
// managers may be gone by then, which release() allows for
ResourceGroup::~ResourceGroup()
{
    this->releaseAll();
    this->pAsync->pGroup = nullptr;   // callbacks that are still queued must not reach this group

    std::vector<ResourceGroup*>& vecShared = sharedGroups();
    vecShared.erase(std::remove(vecShared.begin(), vecShared.end(), this), vecShared.end());
}

ResourceGroup& ResourceGroup::addTexture(const std::string& strPath, const std::string& strKey)
{
    Item item;
    item.kind = Kind::TEXTURE;
    item.strPath = strPath;
    item.strKey = strKey;
    this->vecItem.push_back(item);
    return *this;
}

// "gems/mine.png" -> "gems/mine_n.png" and "gems/mine_mask.png"
ResourceGroup& ResourceGroup::addTextureWithMaps(const std::string& strPath, const std::string& strKey)
{
    size_t nSlash = strPath.find_last_of('/');
    size_t nDot = strPath.rfind('.');
    if (nDot == std::string::npos || (nSlash != std::string::npos && nDot < nSlash))
    {
        nDot = strPath.size();   // no extension
    }
    const std::string strStem = strPath.substr(0, nDot);
    const std::string strExt = strPath.substr(nDot);

    this->addTexture(strPath, strKey);
    this->addTexture(strStem + "_n" + strExt, strKey + ShaderManager::normalSuffix());
    this->addTexture(strStem + "_mask" + strExt, strKey + ShaderManager::maskSuffix());
    return *this;
}

ResourceGroup& ResourceGroup::addTextureFolder(const std::string& strFolder, const std::string& strKey)
{
    Item item;
    item.kind = Kind::TEXTURE_FOLDER;
    item.strPath = strFolder;
    item.strKey = strKey;
    this->vecItem.push_back(item);
    return *this;
}

ResourceGroup& ResourceGroup::addAudio(const std::string& strPath, const std::string& strKey)
{
    Item item;
    item.kind = Kind::AUDIO;
    item.strPath = strPath;
    item.strKey = strKey;
    this->vecItem.push_back(item);
    return *this;
}

ResourceGroup& ResourceGroup::addTextureFrames(const std::string& strKey, const std::vector<std::string>& vecPath)
{
    Item item;
    item.kind = Kind::TEXTURE_FRAMES;
    item.strKey = strKey;
    item.vecPath = vecPath;
    this->vecItem.push_back(item);
    return *this;
}

ResourceGroup& ResourceGroup::addTextureSequence(const std::string& strKey, const std::string& strPrefix, int nCount, const std::string& strExt)
{
    std::vector<std::string> vecPath;
    for (int i = 0; i < nCount; i++)
    {
        vecPath.push_back(strPrefix + std::to_string(i) + strExt);
    }
    return this->addTextureFrames(strKey, vecPath);
}

ResourceGroup& ResourceGroup::addFont(const std::string& strFileName, int nSize)
{
    return this->addFontItem(strFileName, FontManager::getFontKey(strFileName), nSize);
}

ResourceGroup& ResourceGroup::addFont(const std::string& strFileName, const std::string& strFontKey, int nSize)
{
    return this->addFontItem(strFileName, strFontKey, nSize);
}

ResourceGroup& ResourceGroup::addFontItem(const std::string& strFileName, const std::string& strFontKey, int nSize)
{
    for (Item& item : this->vecItem)
    {
        if (item.kind == Kind::FONT && item.strKey == strFontKey)
        {
            for (int nKnown : item.vecSize)
            {
                if (nKnown == nSize) return *this;
            }
            item.vecSize.push_back(nSize);
            return *this;
        }
    }

    Item item;
    item.kind = Kind::FONT;
    item.strPath = strFileName;
    item.strKey = strFontKey;
    item.vecSize.push_back(nSize);
    this->vecItem.push_back(item);
    return *this;
}

ResourceGroup& ResourceGroup::addDataAsset(const std::string& strKey, std::function<ADataAsset*()> factory)
{
    Item item;
    item.kind = Kind::DATA_ASSET;
    item.strKey = strKey;
    item.factory = factory;
    this->vecItem.push_back(item);
    return *this;
}

// loadAll: O(N) over the declared items, plus whatever each load costs. The
// "group" line of the load-time log is the total for this group.
bool ResourceGroup::loadAll()
{
    // a background load that is running is waited for, not started twice
    if (this->nPendingAsync > 0) this->waitUntilReady();

    // nothing to do (a shared group that is still loaded): no timer, no log
    if (this->isLoaded()) return true;

    ASSET_TIMER_OUTER("group", this->strName);

    this->nFailed = 0;
    for (Item& item : this->vecItem)
    {
        if (item.bHeld) continue;

        if (this->acquire(item))
        {
            item.bHeld = true;
            this->nHeld++;
        }
        else
        {
            this->nFailed++;
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                "[ResourceGroup] '%s': could not load '%s'", this->strName.c_str(), item.strKey.c_str());
        }
    }

    SDL_Log("[ResourceGroup] '%s': %zu of %zu items held", this->strName.c_str(), this->nHeld, this->vecItem.size());
    return this->isLoaded();
}

void ResourceGroup::releaseAll()
{
    this->bKeepWarm = false;

    // a background load in progress is abandoned: from now on its callbacks are ignored
    this->pAsync->nGeneration++;
    this->nPendingAsync = 0;
    this->nAsyncTotal = 0;
    this->nAsyncFinished = 0;
    this->nAsyncBytes = 0;
    this->vecDone.clear();

    // reverse order, so what was loaded last goes first
    for (size_t i = this->vecItem.size(); i > 0; i--)
    {
        Item& item = this->vecItem[i - 1];

        // still loading: giving the reference back cancels the job when nobody else wants it
        if (item.bRequested)
        {
            this->release(item);
            item.bRequested = false;
            continue;
        }

        if (!item.bHeld) continue;

        this->release(item);
        item.bHeld = false;
        this->nHeld--;
    }
    this->nFailed = 0;
    this->nUsers = 0;
}

bool ResourceGroup::isLoaded() const
{
    return this->nHeld == this->vecItem.size();
}

// use / unuse / releaseIdle: see the header. A shared group is listed the first time
// it is used.
void ResourceGroup::registerShared()
{
    if (!this->bRegistered)
    {
        sharedGroups().push_back(this);
        this->bRegistered = true;
    }
}

bool ResourceGroup::use()
{
    this->registerShared();
    this->nUsers++;
    return this->loadAll();
}

void ResourceGroup::useAsync(DoneCallback onDone, int nPriority)
{
    this->registerShared();
    this->nUsers++;
    this->loadAsync(onDone, nPriority);
}

void ResourceGroup::unuse()
{
    if (this->nUsers > 0) this->nUsers--;
}

void ResourceGroup::releaseIdle(bool bIncludeWarm)
{
    std::vector<ResourceGroup*> vecCopy = sharedGroups();
    for (ResourceGroup* pGroup : vecCopy)
    {
        if (pGroup->nUsers != 0) continue;
        if (pGroup->bKeepWarm && !bIncludeWarm) continue;

        if (pGroup->nHeld > 0 || pGroup->nPendingAsync > 0) pGroup->releaseAll();
    }
}

// prefetchAsync: the group is listed as a shared group (so releaseIdle() knows it) and loads like
// loadAsync() would, but nobody is a user of it. O(N) to start, the loading runs on the workers.
void ResourceGroup::prefetchAsync(int nPriority)
{
    ASSERT_MAIN_THREAD();

    this->registerShared();
    this->bKeepWarm = true;
    this->loadAsync(DoneCallback(), nPriority);
}

void ResourceGroup::cancelPrefetch()
{
    this->bKeepWarm = false;
}

// ---------------------------------------------------------------------------
// Background loading. Every item takes its reference when loadAsync() asks for it
// (bRequested), and becomes held (bHeld) when its resource is finished. A callback from
// a manager carries the group's generation: after releaseAll() or the destructor the
// generation is different and a late callback is ignored.
// ---------------------------------------------------------------------------

// loadAsync: O(N) over the items to start; the loading itself runs on the workers.
void ResourceGroup::loadAsync(DoneCallback onDone, int nPriority)
{
    ASSERT_MAIN_THREAD();

    if (onDone) this->vecDone.push_back(onDone);

    if (this->nPendingAsync > 0) return;   // already loading, only the callback was added

    if (this->isLoaded())
    {
        this->finishAsync();
        return;
    }

    this->nFailed = 0;
    this->nAsyncTotal = 0;
    this->nAsyncFinished = 0;
    this->nAsyncBytes = 0;
    this->dAsyncStartMs = ASSET_TIMER_NOW();

    // count first, so an item that ends at once (no loader: it is loaded on the spot) cannot
    // end the whole load before the others have been started
    for (Item& item : this->vecItem)
    {
        if (item.bHeld || item.bRequested) continue;

        item.bRequested = true;
        this->nPendingAsync++;
        this->nAsyncTotal++;
    }

    SDL_Log("[ResourceGroup] '%s': loading %zu of %zu items in the background",
        this->strName.c_str(), this->nAsyncTotal, this->vecItem.size());

    const unsigned nGeneration = this->pAsync->nGeneration;
    for (size_t i = 0; i < this->vecItem.size(); i++)
    {
        // the load can be abandoned from a callback (releaseAll) while this loop runs
        if (this->pAsync->nGeneration != nGeneration) return;
        if (!this->vecItem[i].bRequested) continue;

        if (!this->startAsync(i, nPriority)) this->onAsyncItem(i, JobResult::FAILED);
    }
}

// startAsync: asks the item's manager to load it. False when there is no manager for it.
// The manager calls the callback exactly once, possibly before this returns.
bool ResourceGroup::startAsync(size_t nIndex, int nPriority)
{
    Item& item = this->vecItem[nIndex];

    std::shared_ptr<AsyncState> pState = this->pAsync;
    const unsigned nGeneration = pState->nGeneration;
    AResourceManager::LoadCallback onFinished = [pState, nGeneration, nIndex](const std::string&, JobResult result)
    {
        if (!pState->pGroup || pState->nGeneration != nGeneration) return;
        pState->pGroup->onAsyncItem(nIndex, result);
    };

    switch (item.kind)
    {
    case Kind::TEXTURE:
    {
        TextureManager* pTextures = TextureManager::getInstance();
        if (!pTextures) return false;
        static_cast<AResourceManager*>(pTextures)->loadAsync(item.strPath, item.strKey, nPriority, onFinished);
        return true;
    }

    case Kind::TEXTURE_FRAMES:
    {
        TextureManager* pTextures = TextureManager::getInstance();
        if (!pTextures) return false;
        pTextures->acquireFramesAsync(item.strKey, item.vecPath, nPriority, onFinished);
        return true;
    }

    case Kind::TEXTURE_FOLDER:
    {
        TextureManager* pTextures = TextureManager::getInstance();
        if (!pTextures) return false;
        pTextures->loadFromFolderAsync(item.strPath, item.strKey, nPriority, onFinished);
        return true;
    }

    case Kind::AUDIO:
    {
        AudioManager* pAudio = AudioManager::getInstance();
        if (!pAudio) return false;
        static_cast<AResourceManager*>(pAudio)->loadAsync(item.strPath, item.strKey, nPriority, onFinished);
        return true;
    }

    case Kind::FONT:
    {
        FontManager* pFonts = FontManager::getInstance();
        if (!pFonts) return false;
        pFonts->acquireAsync(item.strPath, item.strKey, item.vecSize, nPriority, onFinished);
        return true;
    }

    case Kind::DATA_ASSET:
    {
        // a code-defined asset is made by its factory, on this thread, at once
        this->onAsyncItem(nIndex, this->acquire(item) ? JobResult::LOADED : JobResult::FAILED);
        return true;
    }
    }
    return false;
}

// onAsyncItem: one item ended (main thread). A failed or cancelled key was removed by its
// manager together with every reference, so there is nothing to give back.
void ResourceGroup::onAsyncItem(size_t nIndex, JobResult result)
{
    Item& item = this->vecItem[nIndex];
    if (!item.bRequested) return;

    item.bRequested = false;
    this->nPendingAsync--;
    this->nAsyncFinished++;

    if (result == JobResult::LOADED)
    {
        item.bHeld = true;
        this->nHeld++;

        AResourceManager* pManager = this->getManager(item);
        AResource* pResource = pManager ? pManager->find(item.strKey) : nullptr;
        if (pResource) this->nAsyncBytes += pResource->getMemoryBytes();
    }
    else
    {
        this->nFailed++;
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "[ResourceGroup] '%s': could not load '%s'", this->strName.c_str(), item.strKey.c_str());
    }

    if (this->nPendingAsync == 0) this->finishAsync();
}

// the callbacks may release this group or start another load, so they run from a copy
void ResourceGroup::finishAsync()
{
    SDL_Log("[ResourceGroup] '%s': background load ended, %zu of %zu items held, %.1f ms",
        this->strName.c_str(), this->nHeld, this->vecItem.size(), ASSET_TIMER_NOW() - this->dAsyncStartMs);

    std::vector<DoneCallback> vecCallback;
    vecCallback.swap(this->vecDone);

    const bool bAllLoaded = this->isLoaded();
    for (DoneCallback& onDone : vecCallback)
    {
        if (onDone) onDone(*this, bAllLoaded);
    }
}

bool ResourceGroup::waitUntilReady()
{
    ASSERT_MAIN_THREAD();

    while (this->nPendingAsync > 0)
    {
        if (!ResourceLoader::hasInstance()) break;   // nothing will end it

        ResourceLoader::getInstance()->update(50.0f);
        if (this->nPendingAsync > 0) SDL_Delay(1);
    }

    return this->isLoaded();
}

ResourceGroup::Progress ResourceGroup::getProgress() const
{
    Progress progress;
    progress.nItems = this->nAsyncTotal;
    progress.nFinished = this->nAsyncFinished;
    progress.nFailed = this->nFailed;
    progress.nBytes = this->nAsyncBytes;
    progress.fFraction = this->nAsyncTotal > 0
        ? (float)this->nAsyncFinished / (float)this->nAsyncTotal
        : (this->isLoaded() ? 1.0f : 0.0f);
    return progress;
}

AResourceManager* ResourceGroup::getManager(const Item& item) const
{
    switch (item.kind)
    {
    case Kind::TEXTURE:
    case Kind::TEXTURE_FRAMES:
    case Kind::TEXTURE_FOLDER: return TextureManager::getInstance();
    case Kind::AUDIO:          return AudioManager::hasInstance() ? AudioManager::getInstance() : nullptr;
    case Kind::FONT:           return FontManager::getInstance();
    case Kind::DATA_ASSET:     return DataAssetManager::getInstance();
    }
    return nullptr;
}

// Each case takes exactly one reference when it returns true. The textures and the
// audio go through AResourceManager::load, which counts references and warns when
// a key is already loaded from another path.
bool ResourceGroup::acquire(Item& item)
{
    switch (item.kind)
    {
    case Kind::TEXTURE:
    {
        TextureManager* pTextures = TextureManager::getInstance();
        return pTextures && static_cast<AResourceManager*>(pTextures)->load(item.strPath, item.strKey);
    }

    case Kind::TEXTURE_FRAMES:
    {
        TextureManager* pTextures = TextureManager::getInstance();
        return pTextures && pTextures->acquireFrames(item.strKey, item.vecPath);
    }

    case Kind::TEXTURE_FOLDER:
    {
        TextureManager* pTextures = TextureManager::getInstance();
        return pTextures && pTextures->loadFromFolder(item.strPath, item.strKey);
    }

    case Kind::AUDIO:
    {
        AudioManager* pAudio = AudioManager::getInstance();
        return pAudio && static_cast<AResourceManager*>(pAudio)->load(item.strPath, item.strKey);
    }

    case Kind::FONT:
    {
        FontManager* pFonts = FontManager::getInstance();
        return pFonts && pFonts->acquire(item.strPath, item.strKey, item.vecSize);
    }

    case Kind::DATA_ASSET:
    {
        DataAssetManager* pAssets = DataAssetManager::getInstance();
        if (!pAssets) return false;

        if (pAssets->find(item.strKey)) return pAssets->addRef(item.strKey);
        return item.factory && pAssets->addDataAsset(item.strKey, item.factory());
    }
    }
    return false;
}

// the manager may already be gone when a static group is destroyed at exit
void ResourceGroup::release(Item& item)
{
    AResourceManager* pManager = nullptr;
    switch (item.kind)
    {
    case Kind::TEXTURE:
    case Kind::TEXTURE_FRAMES:
    case Kind::TEXTURE_FOLDER: pManager = TextureManager::getInstance(); break;
    case Kind::AUDIO:          pManager = AudioManager::hasInstance() ? AudioManager::getInstance() : nullptr; break;
    case Kind::FONT:           pManager = FontManager::getInstance(); break;
    case Kind::DATA_ASSET:     pManager = DataAssetManager::getInstance(); break;
    }

    if (pManager) pManager->release(item.strKey);
}
