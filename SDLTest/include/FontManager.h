#pragma once
#include "SDL3/SDL.h"
#include "SDL3/SDL_test_font.h"
#include "SDL3_ttf/SDL_ttf.h"
#include "AResourceManager.h"
#include "TextCache.h"
#include "unordered_map"
#include "iostream"
#include "string"
#include "vector"
#include "unordered_set"

class FontResource;

// ---------------------------------------------------------------------------
// FontManager: the font registry, on top of AResourceManager. A key (the "font
// key", the file name without .ttf / .otf) owns a FontResource: the font file read
// once, and one TTF_Font per size opened from it. The functions below keep the
// old API, so the games don't change.
//
// loadFont() means "make sure this font and size are available": it loads the
// file the first time, adds a size to a family that is already loaded, and does
// nothing when the size is open already. It does not count references, and
// unloadFontFamily() / unloadAllFonts() are forced, as before.
// ---------------------------------------------------------------------------
class FontManager : public AResourceManager, private IResourceListener
{
private:
    std::vector<int> vecPendingSize;   // sizes handed to createResource() by loadFont()

    // families that loadFont() loaded on first use, with nobody having asked for them
    // through a group. Each holds the one reference loadFont() took (see unloadLazyFonts).
    std::unordered_set<std::string> setLazy;

    TextCache* pTextCache = nullptr;   // made on the first text, see acquireText()

public:
    ~FontManager();

    const char* getName() const override { return "FontManager"; }

    // use this
    TTF_Font* getFont(const std::string& fontKey, int fontSize);
    bool loadFont(const std::string& fileName, const std::string& fontKey, int fontSize);   // false when it failed

    // For ResourceGroup: takes one reference on the family (loading it if needed)
    // and makes sure the sizes are open. False when no reference was taken.
    bool acquire(const std::string& fileName, const std::string& fontKey, const std::vector<int>& vecSize);

    // The same in the background: the font file is read on a worker thread, the sizes
    // are opened on the main thread when the family is ready. The callback is called
    // once, on the main thread (at once for a family that is loaded already). See
    // AResourceManager::loadAsync. A size that fails to open is logged and does not
    // fail the family.
    bool acquireAsync(const std::string& fileName, const std::string& fontKey, const std::vector<int>& vecSize, int nPriority, LoadCallback onFinished);
    void unloadFontFamily(const std::string& fontKey);
    void unloadAllFonts();

    // Drops the families that were only loaded on first use (a Text that was not
    // declared in a group). A family a group holds stays, because the group's
    // reference is still there. SceneManager calls this after a scene is unloaded;
    // it replaces the scenes' unloadAllFonts(), which would also pull fonts out from
    // under a shared group.
    void unloadLazyFonts();

    // Text textures through the TextCache: one white texture per (font, size, wrap width, text), shared by
    // every caller that asks for the same one (the colour is a tint the caller applies when it draws).
    // acquireText() takes a reference and gives the texture; releaseText() gives it back. A handle of 0
    // means the text could not be made. The textures of a render device reset are dropped by the cache
    // itself (TextureManager's epoch). MAIN THREAD ONLY.
    TextCache::Handle acquireText(SDL_Renderer* pRenderer, const std::string& fontKey, int fontSize, const std::string& strText, SDL_Texture** ppTexture, int wrapWidth = 0);
    void releaseText(TextCache::Handle nHandle);
    void trimTextCache();   // low memory: the cached texts nobody holds go
    const TextCache* getTextCache() const { return pTextCache; }   // nullptr until the first text

    // text helpers
    static std::string getFontKey(const std::string& fileName);
    SDL_Texture* createTextTexture(SDL_Renderer* pRenderer, const std::string& fontKey, int fontSize, const std::string& strText, SDL_Color color, int wrapWidth = 0);

protected:
    AResource* createResource(const std::string& strKey, const std::string& strPath) override;

    /* * * * * * * * * * * * * * * * * * * * *
   *       SINGLETON-RELATED CONTENT       *
   * * * * * * * * * * * * * * * * * * * * */
private:
    static FontManager* P_SHARED_INSTANCE;

private:
    FontManager() { this->addListener(this); }   // hears its own families being unloaded
    FontManager(const FontManager&) = delete;
    FontManager& operator = (const FontManager&) = delete;

    FontResource* findFont(const std::string& fontKey) const;
    void onResourceUnloading(AResourceManager* pManager, AResource* pResource) override;

public:
    static void initialize();
    static void destroy();

    static FontManager* getInstance();
    /* * * * * * * * * * * * * * * * * * * * */
};