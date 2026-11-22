// ---------------------------------------------------------------------------
// Responsibilities: find texture files, load them as resources, hand them out by
// key, unload. The registry, the reference counts and the unload events come
// from AResourceManager; the decoding lives in TextureResource.
// ---------------------------------------------------------------------------

#include "TextureManager.h"
#include "TextureResource.h"
#include "AssetPath.h"
#include <iostream>
#include <algorithm>
#include "AssetTimer.h"
#include "ThreadGuard.h"

// load: O(1) lookup + the decode cost of one file (see TextureResource::loadData).
// If the key already exists the file is added to it as another frame, unless it
// is already one of its frames (then only a reference is added).
bool TextureManager::load(std::string assetPath, std::string strName)
{
    SDL_Log("[TextureManager] Loading texture via asset: %s with key: %s",
        assetPath.c_str(), strName.c_str());

    std::vector<std::string> vecFrame;
    vecFrame.push_back(assetPath);

    if (!this->loadFrames(strName, assetPath, vecFrame)) return false;

    SDL_Log("[TextureManager] Successfully loaded: %s", assetPath.c_str());
    return true;
}

bool TextureManager::acquireFrames(const std::string& strKey, const std::vector<std::string>& vecPath)
{
    if (vecPath.empty()) return false;
    return this->loadFrames(strKey, vecPath[0], vecPath);
}

// loadFromFolder: O(F) where F = number of files processed. Finding the frames costs
// file-name probes (see collectFrames); the decode cost is paid once for the
// whole folder by the TextureResource.
bool TextureManager::loadFromFolder(std::string strPath, std::string strName)
{
    ASSET_TIMER_OUTER("folder", strPath);
    SDL_Log("[TextureManager] Loading from folder: %s", strPath.c_str());

    // Remove trailing slash if present
    while (!strPath.empty() && strPath.back() == '/')
    {
        strPath.pop_back();
    }

    // NOTE: Do NOT prepend "Assets/" here. AssetPath owns that rule (desktop adds
    // the prefix, Android uses the path as-is), so adding it here would double it.
    std::vector<std::string> vecFrame;
    this->collectFrames(strPath, vecFrame);

    if (vecFrame.empty())
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "[TextureManager] Could not load any files from: %s", strPath.c_str());
        return false;
    }

    return this->loadFrames(strName, strPath, vecFrame);
}

// reloadAfterDeviceReset: O(T x F) decodes and uploads for T textures with F frames. A hitch, but a
// device reset is rare and nothing can be drawn without the textures anyway.
bool TextureManager::reloadAfterDeviceReset()
{
    ASSERT_MAIN_THREAD();

    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "[TextureManager] render device reset: rebuilding the textures");
    ASSET_TIMER_OUTER("device-reset", "textures");

    bool bAll = true;
    size_t nFrames = 0;
    std::vector<AResource*> vecResource = this->getAll();
    for (AResource* pResource : vecResource)
    {
        if (!pResource->isLoaded()) continue;   // still loading: no GPU object yet, it finalizes on the new device

        TextureResource* pTexture = static_cast<TextureResource*>(pResource);

        // the materials that were made from the old textures have to go before them
        this->notifyUnloading(pTexture);

        std::vector<std::pair<SDL_Texture*, SDL_Texture*>> vecPair;
        if (!pTexture->recreate(vecPair))
        {
            bAll = false;
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                "[TextureManager] could not rebuild every frame of '%s'", pTexture->getKey().c_str());
        }

        for (const auto& pair : vecPair)
        {
            // an entry that pointed at the texture that has just been replaced now points at the new one
            for (auto& entry : this->mapRemap)
            {
                if (entry.second == pair.first) entry.second = pair.second;
            }
            this->mapRemap[pair.first] = pair.second;

            Retired retired;
            retired.pTexture = pair.first;
            retired.nFramesLeft = RETIRE_FRAMES;
            this->vecRetired.push_back(retired);
            nFrames++;
        }

        this->notifyLoaded(pTexture);
    }

    this->nEpoch++;
    SDL_Log("[TextureManager] %zu textures rebuilt (%zu frames), epoch %d%s",
        vecResource.size(), nFrames, this->nEpoch, bAll ? "" : ", some failed");
    return bAll;
}

int TextureManager::getEpoch()
{
    return P_SHARED_INSTANCE ? P_SHARED_INSTANCE->nEpoch : 0;
}

SDL_Texture* TextureManager::remap(SDL_Texture* pOld) const
{
    auto it = this->mapRemap.find(pOld);
    return it == this->mapRemap.end() ? pOld : it->second;
}

// collectRetired: the old textures of a reset are destroyed after RETIRE_FRAMES frames, by which time
// everything that draws has taken the new ones; the remap goes with the last of them
void TextureManager::collectRetired()
{
    if (this->vecRetired.empty()) return;

    size_t nKept = 0;
    for (Retired& retired : this->vecRetired)
    {
        if (--retired.nFramesLeft <= 0)
        {
            SDL_DestroyTexture(retired.pTexture);
        }
        else
        {
            this->vecRetired[nKept++] = retired;
        }
    }
    this->vecRetired.resize(nKept);

    if (this->vecRetired.empty()) this->mapRemap.clear();
}

// acquireFramesAsync / loadFromFolderAsync: the background versions of the two above
bool TextureManager::acquireFramesAsync(const std::string& strKey, const std::vector<std::string>& vecPath, int nPriority, LoadCallback onFinished)
{
    if (vecPath.empty())
    {
        if (onFinished) onFinished(strKey, JobResult::FAILED);
        return false;
    }
    return this->loadFramesAsync(strKey, vecPath[0], vecPath, nPriority, onFinished);
}

// finding the frames is the file-name probing of collectFrames (main thread); the decoding is what moves to the worker
bool TextureManager::loadFromFolderAsync(std::string strPath, const std::string& strName, int nPriority, LoadCallback onFinished)
{
    ASSERT_MAIN_THREAD();

    while (!strPath.empty() && strPath.back() == '/')
    {
        strPath.pop_back();
    }

    std::vector<std::string> vecFrame;
    this->collectFrames(strPath, vecFrame);

    if (vecFrame.empty())
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "[TextureManager] Could not load any files from: %s", strPath.c_str());
        if (onFinished) onFinished(strName, JobResult::FAILED);
        return false;
    }

    return this->loadFramesAsync(strName, strPath, vecFrame, nPriority, onFinished);
}

// collectFrames: finds the frame files of a folder, in play order. Nothing is
// loaded here.
void TextureManager::collectFrames(const std::string& strPath, std::vector<std::string>& vecFrameOut)
{
    // Method 1: pattern-based probing (explicit frame lists replace it in step 4.3)
    if (vecFrameOut.empty())
    {
        SDL_Log("[TextureManager] Trying pattern-based loading for: %s", strPath.c_str());
        ASSET_COUNT("folder-by-probing");

        // Try common patterns
        std::vector<std::string> patterns = {
                "Set", "set", "Frame", "frame",
                "SET", "FRAME",  // Uppercase variations
                "img", "Img", "IMG",
                "image", "Image", "IMAGE"
        };

        // Try up to 100 frames for each pattern
        for (const auto& pattern : patterns)
        {
            for (int i = 0; i < 100; i++)
            {
                // AssetPath::exists also tries the ".png" spelling, so one probe covers both
                std::string path = strPath + "/" + pattern + std::to_string(i) + ".PNG";

                ASSET_COUNT("file-probe");
                if (AssetPath::exists(path))
                {
                    vecFrameOut.push_back(path);
                }
                else
                {
                    // If we haven't found any files with this pattern after 10 attempts, break
                    if (i > 10 && vecFrameOut.empty())
                    {
                        break;
                    }
                }
            }

            // If we found files with this pattern, don't try other patterns
            if (!vecFrameOut.empty())
            {
                SDL_Log("[TextureManager] Found files using pattern: %s", pattern.c_str());
                break;
            }
        }
    }

    // Method 2: Try files with parentheses (e.g., "frame (01).PNG")
    if (vecFrameOut.empty())
    {
        SDL_Log("[TextureManager] Trying parenthesized pattern for: %s", strPath.c_str());
        ASSET_COUNT("folder-by-probing-2");

        for (int i = 0; i < 100; i++)
        {
            // Format with leading zeros
            std::string number = (i < 10) ? "0" + std::to_string(i) : std::to_string(i);

            std::string path1 = strPath + "/frame (" + number + ").PNG";
            std::string path2 = strPath + "/Frame (" + number + ").PNG";

            ASSET_COUNT("file-probe");
            if (AssetPath::exists(path1)) vecFrameOut.push_back(path1);
            else if (AssetPath::exists(path2)) vecFrameOut.push_back(path2);
        }
    }
}

// loadFrames: the one place a texture key is created or extended.
// - key already there: the frames that are not in it yet are added, plus one reference
// - new key: the frames are handed to createResource() and the base class runs
//   both load stages (and the timer, the log and the "loaded" event)
bool TextureManager::loadFrames(const std::string& strName, const std::string& strPath, const std::vector<std::string>& vecFrame)
{
    ASSERT_MAIN_THREAD();

    TextureResource* pExisting = this->findTexture(strName);
    if (pExisting)
    {
        bool bAny = false;
        for (const std::string& strFrame : vecFrame)
        {
            if (pExisting->appendFrame(strFrame)) bAny = true;
        }

        if (bAny) this->addRef(strName);
        return bAny;
    }

    this->vecPendingFrame = vecFrame;
    bool bSuccess = AResourceManager::load(strPath, strName);
    this->vecPendingFrame.clear();
    return bSuccess;
}

// loadFramesAsync: the one place a texture key is created or extended in the background.
// createResource() is called inside AResourceManager::loadAsync, so the pending frames are
// only needed for that call.
bool TextureManager::loadFramesAsync(const std::string& strName, const std::string& strPath, const std::vector<std::string>& vecFrame, int nPriority, LoadCallback onFinished)
{
    ASSERT_MAIN_THREAD();

    // loaded already: the frames it lacks are added on this thread, like loadFrames() does
    if (this->findTexture(strName))
    {
        bool bSuccess = this->loadFrames(strName, strPath, vecFrame);
        if (onFinished) onFinished(strName, bSuccess ? JobResult::LOADED : JobResult::FAILED);
        return bSuccess;
    }

    this->vecPendingFrame = vecFrame;
    bool bStarted = AResourceManager::loadAsync(strPath, strName, nPriority, onFinished);
    this->vecPendingFrame.clear();
    return bStarted;
}

AResource* TextureManager::createResource(const std::string& strKey, const std::string& strPath)
{
    std::vector<std::string> vecFrame = this->vecPendingFrame;
    if (vecFrame.empty()) vecFrame.push_back(strPath);

    return new TextureResource(strKey, strPath, this->pRenderer, vecFrame);
}

// unload: forced, whatever the reference count says (the old behaviour). O(T) for
// the T textures of the key; no global vector to filter any more.
void TextureManager::unload(std::string strName)
{
    AResourceManager::unload(strName);
}

TextureResource* TextureManager::findTexture(const std::string& strName) const
{
    // O(1): one lookup, nothing is inserted
    return static_cast<TextureResource*>(this->find(strName));
}

// getTexture: O(T) to build the returned vector. Callers that only need one frame
// should use getFrame(), which copies nothing.
std::vector<SDL_Texture*> TextureManager::getTexture(std::string strName, int nStart, int nEnd)
{
    TextureResource* pTexture = this->findTexture(strName);
    if (!pTexture) return {};

    int nCount = (int)pTexture->getFrameCount();
    if (nStart == -1)
    {
        nStart = 0;
        nEnd = nCount;
    }
    else if (nEnd == -1)
    {
        nEnd = nStart + 1;
    }

    if (nStart < 0 || nEnd > nCount || nStart > nEnd) return {};

    std::vector<SDL_Texture*> vecTexture;
    vecTexture.reserve(nEnd - nStart);
    for (int i = nStart; i < nEnd; i++) vecTexture.push_back(pTexture->getTexture(i));
    return vecTexture;
}

// get: O(1) fetch of the first texture of a key (nullptr if there is none)
SDL_Texture* TextureManager::get(const std::string& strName)
{
    return this->getFrame(strName, 0);
}

SDL_Texture* TextureManager::getFrame(const std::string& strName, int nIndex) const
{
    TextureResource* pTexture = this->findTexture(strName);
    if (!pTexture || nIndex < 0) return nullptr;
    return pTexture->getTexture((size_t)nIndex);
}

int TextureManager::getFrameCount(const std::string& strName) const
{
    TextureResource* pTexture = this->findTexture(strName);
    return pTexture ? (int)pTexture->getFrameCount() : 0;
}

/* * * * * * * * * * * * * * * * * * * * *
 *       SINGLETON-RELATED CONTENT       *
 * * * * * * * * * * * * * * * * * * * * */
TextureManager* TextureManager::P_SHARED_INSTANCE = NULL;

// the textures are destroyed here, so TextureManager::destroy() has to run while
// the renderer still exists (it does: Runner destroys the systems before the renderer)
TextureManager::~TextureManager()
{
    this->unloadAll();

    for (Retired& retired : this->vecRetired) SDL_DestroyTexture(retired.pTexture);
    this->vecRetired.clear();
    this->mapRemap.clear();
}

void TextureManager::initialize(SDL_Renderer* pRenderer)
{
    P_SHARED_INSTANCE = new TextureManager();
    P_SHARED_INSTANCE->pRenderer = pRenderer;
}

void TextureManager::destroy()
{
    delete P_SHARED_INSTANCE;
    P_SHARED_INSTANCE = NULL;
}

TextureManager* TextureManager::getInstance()
{
    return P_SHARED_INSTANCE;
}
/* * * * * * * * * * * * * * * * * * * * */
