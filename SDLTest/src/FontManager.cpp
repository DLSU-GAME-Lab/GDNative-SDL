#include "FontManager.h"
#include "FontResource.h"
#include "AssetTimer.h"
#include "TextCache.h"
#include "TextureManager.h"
#include "ThreadGuard.h"

// getFont: O(1), two lookups (family, size) and no string building
TTF_Font* FontManager::getFont(const std::string& fontKey, int fontSize)
{
    FontResource* pFont = this->findFont(fontKey);
    TTF_Font* font = pFont ? pFont->getFont(fontSize) : nullptr;
    if (font) return font;

    SDL_LogError(
        SDL_LOG_CATEGORY_APPLICATION,
        "[ERROR] Font [%s_%d] not found.",
        fontKey.c_str(), fontSize
    );
    return nullptr;
}

// loadFont: the file is read once per family and every size is opened from those
// bytes. A family that is already loaded only gets the new size.
bool FontManager::loadFont(const std::string& fileName, const std::string& fontKey, int fontSize)
{
    ASSERT_MAIN_THREAD();

    const std::string fullKey = fontKey + "_" + std::to_string(fontSize);

    FontResource* pExisting = this->findFont(fontKey);
    if (pExisting)
    {
        if (pExisting->getFont(fontSize)) return true;

        ASSET_TIMER("font", fullKey);
        if (!pExisting->addSize(fontSize)) return false;

        SDL_Log("[DEBUG] %s has been loaded from: %s", fullKey.c_str(), pExisting->getPath().c_str());
        return true;
    }

    // "Fonts/<file>": AssetPath adds the platform prefix ("Assets/" on desktop)
    const std::string assetPath = "Fonts/" + fileName;

    this->vecPendingSize.clear();
    this->vecPendingSize.push_back(fontSize);
    bool bSuccess = AResourceManager::load(assetPath, fontKey);
    this->vecPendingSize.clear();

    if (bSuccess)
    {
        // a family that was still loading in the background is waited for, and was not given this size
        FontResource* pLoaded = this->findFont(fontKey);
        if (pLoaded && !pLoaded->getFont(fontSize)) pLoaded->addSize(fontSize);

        this->setLazy.insert(fontKey);   // loaded on first use: unloadLazyFonts() gives its reference back
        SDL_Log("[DEBUG] %s has been loaded from: %s", fullKey.c_str(), assetPath.c_str());
    }
    return bSuccess;
}

// acquire: the reference-counted way in. A family that is loaded gets one more
// reference (release() gives it back), otherwise it is loaded with these sizes.
// A size that fails to open is logged by FontResource and does not undo the reference.
bool FontManager::acquire(const std::string& fileName, const std::string& fontKey, const std::vector<int>& vecSize)
{
    ASSERT_MAIN_THREAD();

    if (this->findFont(fontKey))
    {
        this->addRef(fontKey);
        for (int nSize : vecSize) this->loadFont(fileName, fontKey, nSize);
        return true;
    }

    this->vecPendingSize = vecSize;
    bool bSuccess = AResourceManager::load("Fonts/" + fileName, fontKey);
    this->vecPendingSize.clear();
    return bSuccess;
}

// acquireAsync: the family is created with the sizes (they are opened in finalize()). A family
// that is loaded already, or still loading for someone else, gets its missing sizes when it is ready.
bool FontManager::acquireAsync(const std::string& fileName, const std::string& fontKey, const std::vector<int>& vecSize, int nPriority, LoadCallback onFinished)
{
    ASSERT_MAIN_THREAD();

    LoadCallback onReady = [this, fontKey, vecSize, onFinished](const std::string& strKey, JobResult result)
    {
        if (result == JobResult::LOADED)
        {
            FontResource* pFont = this->findFont(fontKey);
            if (pFont)
            {
                for (int nSize : vecSize)
                {
                    if (!pFont->getFont(nSize)) pFont->addSize(nSize);
                }
            }
        }
        if (onFinished) onFinished(strKey, result);
    };

    this->vecPendingSize = vecSize;
    bool bStarted = AResourceManager::loadAsync("Fonts/" + fileName, fontKey, nPriority, onReady);
    this->vecPendingSize.clear();
    return bStarted;
}

// closes every size of the family and frees its file bytes
void FontManager::unloadFontFamily(const std::string& fontKey)
{
    AResourceManager::unload(fontKey);
}

void FontManager::unloadAllFonts()
{
    if (this->getCount() == 0)
    {
        std::cout << "[FontManager] No fonts to unload.\n";
        return;
    }

    this->unloadAll();

    std::cout << "[FontManager] All fonts unloaded.\n";
}

// unloadLazyFonts: gives back the reference loadFont() took for each family it loaded on
// first use. A family a group also holds keeps the group's reference and stays.
void FontManager::unloadLazyFonts()
{
    ASSERT_MAIN_THREAD();

    std::vector<std::string> vecKey(this->setLazy.begin(), this->setLazy.end());
    this->setLazy.clear();

    for (const std::string& strKey : vecKey)
    {
        if (this->find(strKey)) this->release(strKey);
    }
}

// whatever way a family goes away, it is no longer "lazy"
void FontManager::onResourceUnloading(AResourceManager* pManager, AResource* pResource)
{
    ASSERT_MAIN_THREAD();

    this->setLazy.erase(pResource->getKey());
}

AResource* FontManager::createResource(const std::string& strKey, const std::string& strPath)
{
    return new FontResource(strKey, strPath, this->vecPendingSize);
}

FontResource* FontManager::findFont(const std::string& fontKey) const
{
    return static_cast<FontResource*>(this->find(fontKey));
}

// strips the .ttf / .otf extension so a font file name can be used as a font key
std::string FontManager::getFontKey(const std::string& fileName)
{
    std::string key = fileName;

    size_t ttfPos = key.rfind(".ttf");
    size_t otfPos = key.rfind(".otf");

    if (ttfPos != std::string::npos && ttfPos == key.length() - 4)
    {
        key = key.substr(0, ttfPos);
    }
    else if (otfPos != std::string::npos && otfPos == key.length() - 4)
    {
        key = key.substr(0, otfPos);
    }

    return key;
}

// renders text into a new texture owned by the caller, returns NULL on failure.
// wrapWidth is in pixels, 0 = no wrapping (only newlines)
SDL_Texture* FontManager::createTextTexture(SDL_Renderer* pRenderer, const std::string& fontKey, int fontSize, const std::string& strText, SDL_Color color, int wrapWidth)
{
    ASSERT_MAIN_THREAD();

    TTF_Font* font = this->getFont(fontKey, fontSize);
    if (!font) return nullptr;

    if (strText.empty())
    {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "[FontManager] empty text for %s", fontKey.c_str());
        return nullptr;
    }

    // note: signature requires length BEFORE color
    SDL_Surface* textSurface = TTF_RenderText_Blended_Wrapped(font, strText.c_str(), strText.size(), color, wrapWidth);
    if (!textSurface)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[FontManager] TTF_Render failed: %s", SDL_GetError());
        return nullptr;
    }

    SDL_Texture* pTexture = SDL_CreateTextureFromSurface(pRenderer, textSurface);
    SDL_DestroySurface(textSurface);

    if (!pTexture)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[FontManager] CreateTextureFromSurface failed: %s", SDL_GetError());
        return nullptr;
    }

    return pTexture;
}

// acquireText: O(1) for a text that is cached; a new one is rasterized in white by createTextTexture
TextCache::Handle FontManager::acquireText(SDL_Renderer* pRenderer, const std::string& fontKey, int fontSize, const std::string& strText, SDL_Texture** ppTexture, int wrapWidth)
{
    ASSERT_MAIN_THREAD();

    if (!this->pTextCache)
    {
        // the renderer of the first request is the one the cache makes its textures with
        this->pTextCache = new TextCache(
            [this, pRenderer](const std::string& strFontKey, int nFontSize, int nWrapWidth, const std::string& strCachedText)
            {
                SDL_Color white = { 255, 255, 255, 255 };
                return this->createTextTexture(pRenderer, strFontKey, nFontSize, strCachedText, white, nWrapWidth);
            },
            [] { return TextureManager::getEpoch(); });
    }

    return this->pTextCache->acquire(fontKey, fontSize, strText, wrapWidth, ppTexture);
}

void FontManager::releaseText(TextCache::Handle nHandle)
{
    ASSERT_MAIN_THREAD();

    if (this->pTextCache) this->pTextCache->release(nHandle);
}

void FontManager::trimTextCache()
{
    ASSERT_MAIN_THREAD();

    if (this->pTextCache) this->pTextCache->trimUnused();
}

/* * * * * * * * * * * * * * * * * * * * *
 *       SINGLETON-RELATED CONTENT       *
 * * * * * * * * * * * * * * * * * * * * */
FontManager* FontManager::P_SHARED_INSTANCE = NULL;

// the fonts are closed here, so FontManager::destroy() closes them before TTF_Quit()
FontManager::~FontManager()
{
    // the cached text textures go before the renderer does (FontManager::destroy() runs before it)
    delete this->pTextCache;
    this->pTextCache = nullptr;

    this->unloadAll();
}

void FontManager::initialize()
{
    ASSERT_MAIN_THREAD();

    P_SHARED_INSTANCE = new FontManager();
    //Initialize font loading
    if (TTF_Init() == false)
    {
        SDL_Log("SDL_ttf could not initialize! SDL_ttf error: %s\n", SDL_GetError());
    }
    else
    {
        SDL_Log("SDL_ttf initialized successfully");
    }
}

void FontManager::destroy()
{
    ASSERT_MAIN_THREAD();

    if (P_SHARED_INSTANCE)
    {
        P_SHARED_INSTANCE->unloadAllFonts();
        delete P_SHARED_INSTANCE;
        P_SHARED_INSTANCE = nullptr;
        TTF_Quit();   // only when SDL_ttf was started by initialize()
    }
}

FontManager* FontManager::getInstance()
{
    return P_SHARED_INSTANCE;
}
/* * * * * * * * * * * * * * * * * * * * */