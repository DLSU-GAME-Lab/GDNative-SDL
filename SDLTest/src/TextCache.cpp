// ---------------------------------------------------------------------------
// Responsibilities: share the textures of rendered text, keep the ones nobody holds up to a
// budget, and drop everything when the render device was reset.
// ---------------------------------------------------------------------------

#include "TextCache.h"
#include "ThreadGuard.h"

TextCache::TextCache(Factory factory, EpochFunction epochFunction, size_t nMaxUnusedEntries, size_t nMaxUnusedBytes)
    : factory(factory)
    , epochFunction(epochFunction)
    , nMaxUnusedEntries(nMaxUnusedEntries)
    , nMaxUnusedBytes(nMaxUnusedBytes)
{
    if (this->epochFunction) this->nEpoch = this->epochFunction();
}

TextCache::~TextCache()
{
    this->flush();
}

// makeKey: the separator can not be part of a font key, a number or (in practice) of a text
std::string TextCache::makeKey(const std::string& strFontKey, int nFontSize, int nWrapWidth, const std::string& strText)
{
    std::string strKey = strFontKey;
    strKey += '\x1f';
    strKey += std::to_string(nFontSize);
    strKey += '\x1f';
    strKey += std::to_string(nWrapWidth);
    strKey += '\x1f';
    strKey += strText;
    return strKey;
}

// acquire: O(1) on a hit (one hash lookup); a miss also pays for the rasterizing and the upload
TextCache::Handle TextCache::acquire(const std::string& strFontKey, int nFontSize, const std::string& strText, int nWrapWidth, SDL_Texture** ppTextureOut)
{
    ASSERT_MAIN_THREAD();

    if (ppTextureOut) *ppTextureOut = nullptr;
    this->checkEpoch();

    const std::string strKey = makeKey(strFontKey, nFontSize, nWrapWidth, strText);

    auto itKey = this->mapKey.find(strKey);
    if (itKey != this->mapKey.end())
    {
        Entry& entry = this->mapEntry[itKey->second];
        if (entry.nRefs == 0)
        {
            this->setUnused.erase(std::make_pair(entry.nLastRelease, entry.nId));
            this->nUnusedBytes -= entry.nBytes;
        }
        entry.nRefs++;
        this->nHits++;

        if (ppTextureOut) *ppTextureOut = entry.pTexture;
        return entry.nId;
    }

    this->nMisses++;

    SDL_Texture* pTexture = this->factory ? this->factory(strFontKey, nFontSize, nWrapWidth, strText) : nullptr;
    if (!pTexture) return 0;

    float fWidth = 0.0f, fHeight = 0.0f;
    SDL_GetTextureSize(pTexture, &fWidth, &fHeight);

    Entry entry;
    entry.nId = ++this->nNextId;
    entry.strKey = strKey;
    entry.pTexture = pTexture;
    entry.nRefs = 1;
    entry.nBytes = (size_t)fWidth * (size_t)fHeight * 4;

    this->nBytes += entry.nBytes;
    this->mapKey[strKey] = entry.nId;
    this->mapEntry[entry.nId] = entry;

    if (ppTextureOut) *ppTextureOut = pTexture;
    return entry.nId;
}

void TextCache::release(Handle nHandle)
{
    ASSERT_MAIN_THREAD();

    auto it = this->mapEntry.find(nHandle);
    if (it == this->mapEntry.end()) return;   // flushed since, or never a handle

    Entry& entry = it->second;
    if (entry.nRefs <= 0) return;

    if (--entry.nRefs == 0)
    {
        entry.nLastRelease = ++this->nClock;
        this->setUnused.insert(std::make_pair(entry.nLastRelease, entry.nId));
        this->nUnusedBytes += entry.nBytes;
        this->trim();
    }
}

SDL_Texture* TextCache::get(Handle nHandle) const
{
    auto it = this->mapEntry.find(nHandle);
    return it == this->mapEntry.end() ? nullptr : it->second.pTexture;
}

// trim: the oldest released entries go until the unused ones fit the budget
void TextCache::trim()
{
    while (!this->setUnused.empty() &&
        (this->setUnused.size() > this->nMaxUnusedEntries || this->nUnusedBytes > this->nMaxUnusedBytes))
    {
        this->evict(this->setUnused.begin()->second);
    }
}

void TextCache::evict(Handle nId)
{
    auto it = this->mapEntry.find(nId);
    if (it == this->mapEntry.end()) return;

    Entry& entry = it->second;
    if (entry.nRefs == 0)
    {
        this->setUnused.erase(std::make_pair(entry.nLastRelease, entry.nId));
        this->nUnusedBytes -= entry.nBytes;
    }

    this->nBytes -= entry.nBytes;
    SDL_DestroyTexture(entry.pTexture);
    this->mapKey.erase(entry.strKey);
    this->mapEntry.erase(it);
    this->nEvicted++;
}

void TextCache::trimUnused()
{
    ASSERT_MAIN_THREAD();

    while (!this->setUnused.empty())
    {
        this->evict(this->setUnused.begin()->second);
    }
}

void TextCache::flush()
{
    for (auto& pair : this->mapEntry)
    {
        SDL_DestroyTexture(pair.second.pTexture);
    }
    this->mapEntry.clear();
    this->mapKey.clear();
    this->setUnused.clear();
    this->nUnusedBytes = 0;
    this->nBytes = 0;
}

// checkEpoch: after a render device reset every texture is gone. The holders refresh when they see the
// epoch change and ask again, so the cache starts empty; the old handles are never issued again.
void TextCache::checkEpoch()
{
    if (!this->epochFunction) return;

    const int nCurrent = this->epochFunction();
    if (nCurrent == this->nEpoch) return;

    this->nEpoch = nCurrent;
    this->flush();
}

TextCache::Stats TextCache::getStats() const
{
    Stats stats;
    stats.nHits = this->nHits;
    stats.nMisses = this->nMisses;
    stats.nEvicted = this->nEvicted;
    stats.nEntries = this->mapEntry.size();
    stats.nInUse = this->mapEntry.size() - this->setUnused.size();
    stats.nBytes = this->nBytes;
    return stats;
}
