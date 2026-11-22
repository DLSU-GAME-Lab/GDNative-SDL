#pragma once
#include <SDL3/SDL.h>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>

// ---------------------------------------------------------------------------
// TextCache: one texture per (font, size, wrap width, text), shared by everything that asks for it.
// A TextRenderer used to rasterize its text and upload a texture every time the text changed and keep
// it for itself; with the cache a text that comes back (a counter that goes back to a value, labels
// that several objects share, an object that is destroyed and made again with the same text) is a
// lookup. Only the white text is cached: the colour is a tint the renderer applies when it draws.
//
//   Handle h = cache.acquire("Roboto", 40, "Score 120", 0, &pTexture);   // a reference, rendering on a miss
//   ... draw pTexture ...
//   cache.release(h);                                                     // gives the reference back
//
// Entries that nobody holds are kept, up to a budget (entries and bytes), least recently released
// first to go, so a text that comes back is still there. Entries in use are never evicted.
// A handle is a number that is never used twice, so a holder that kept one across flush() (a render
// device reset) releases something that no longer exists and nothing else is touched.
// The cache does not know how to rasterize: the factory it is given does (FontManager::createTextTexture).
// The epoch function tells it when the render device was reset (TextureManager::getEpoch): every
// texture is gone then and the cache starts empty. Main thread only.
// ---------------------------------------------------------------------------
class TextCache
{
public:
    typedef unsigned long long Handle;   // 0 = none

    typedef std::function<SDL_Texture*(const std::string& strFontKey, int nFontSize, int nWrapWidth, const std::string& strText)> Factory;
    typedef std::function<int()> EpochFunction;

    struct Stats
    {
        size_t nHits = 0;
        size_t nMisses = 0;
        size_t nEvicted = 0;
        size_t nEntries = 0;       // in the cache now
        size_t nInUse = 0;         // of those, held by somebody
        size_t nBytes = 0;         // all entries, width x height x 4
    };

    // default budget for the entries nobody holds
    static constexpr size_t DEFAULT_MAX_UNUSED_ENTRIES = 256;
    static constexpr size_t DEFAULT_MAX_UNUSED_BYTES = 4 * 1024 * 1024;

private:
    struct Entry
    {
        Handle nId = 0;
        std::string strKey;
        SDL_Texture* pTexture = nullptr;
        int nRefs = 0;
        size_t nBytes = 0;
        unsigned long long nLastRelease = 0;
    };

    Factory factory;
    EpochFunction epochFunction;
    size_t nMaxUnusedEntries;
    size_t nMaxUnusedBytes;

    std::unordered_map<std::string, Handle> mapKey;
    std::unordered_map<Handle, Entry> mapEntry;
    std::set<std::pair<unsigned long long, Handle>> setUnused;   // by release order, oldest first

    Handle nNextId = 0;
    unsigned long long nClock = 0;
    size_t nUnusedBytes = 0;
    size_t nBytes = 0;
    int nEpoch = 0;

    size_t nHits = 0;
    size_t nMisses = 0;
    size_t nEvicted = 0;

public:
    TextCache(Factory factory, EpochFunction epochFunction = EpochFunction(),
        size_t nMaxUnusedEntries = DEFAULT_MAX_UNUSED_ENTRIES, size_t nMaxUnusedBytes = DEFAULT_MAX_UNUSED_BYTES);
    ~TextCache();   // destroys every texture: the renderer must still exist

    TextCache(const TextCache&) = delete;
    TextCache& operator=(const TextCache&) = delete;

    // A reference on the texture for this text; the texture is made on the first request. Returns 0
    // and a null texture when it can not be made (nothing is cached for that, so it is tried again).
    Handle acquire(const std::string& strFontKey, int nFontSize, const std::string& strText, int nWrapWidth, SDL_Texture** ppTextureOut);

    // gives the reference back; a handle that is not known (flushed, or 0) is ignored
    void release(Handle nHandle);

    SDL_Texture* get(Handle nHandle) const;   // nullptr when the handle is not known

    // destroys the entries nobody holds (low memory)
    void trimUnused();

    // destroys everything, held entries included (the render device was reset)
    void flush();

    Stats getStats() const;

private:
    void checkEpoch();
    void evict(Handle nId);
    void trim();
    static std::string makeKey(const std::string& strFontKey, int nFontSize, int nWrapWidth, const std::string& strText);
};
