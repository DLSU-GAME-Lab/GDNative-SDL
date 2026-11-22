// ---------------------------------------------------------------------------
// Responsibilities: read a font file once and open its sizes from memory.
// ---------------------------------------------------------------------------

#include "FontResource.h"

FontResource::FontResource(const std::string& strKey, const std::string& strPath, const std::vector<int>& vecSize)
    : AResource(strKey, strPath)
    , vecPendingSize(vecSize)
{}

FontResource::~FontResource()
{
    this->unload();   // safe to repeat, the manager normally has done it already
}

// loadData: O(file size). Works for APK assets too (AssetPath reads through SDL).
bool FontResource::loadData()
{
    std::string strError;
    if (!AssetPath::read(this->getPath(), this->buffer, &strError))
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "[ERROR] TTF: can't read %s : %s", this->getPath().c_str(), strError.c_str());
        this->setError(strError);
        return false;
    }
    return true;
}

// finalize: opens the sizes that were asked for with the load. A family can also
// be loaded without any size (the sizes are then added with addSize).
bool FontResource::finalize()
{
    bool bAny = this->vecPendingSize.empty();
    for (int nSize : this->vecPendingSize)
    {
        if (this->addSize(nSize)) bAny = true;
    }
    this->vecPendingSize.clear();
    return bAny;
}

// unload: safe in any state. The fonts are closed before the bytes they read from go.
void FontResource::unload()
{
    for (auto& pair : this->mapFont)
    {
        if (pair.second) TTF_CloseFont(pair.second);
    }
    this->mapFont.clear();
    this->vecPendingSize.clear();
    this->buffer.reset();
}

bool FontResource::addSize(int nSize)
{
    if (this->mapFont.contains(nSize)) return true;

    TTF_Font* pFont = this->openSize(nSize);
    if (!pFont) return false;

    this->mapFont[nSize] = pFont;
    return true;
}

TTF_Font* FontResource::getFont(int nSize) const
{
    auto it = this->mapFont.find(nSize);
    return it == this->mapFont.end() ? nullptr : it->second;
}

// the buffer stays alive until unload(), so the stream can read from it directly
TTF_Font* FontResource::openSize(int nSize)
{
    if (this->buffer.empty())
    {
        this->setError("the font file is not loaded");
        return nullptr;
    }

    SDL_IOStream* pIO = SDL_IOFromConstMem(this->buffer.data(), this->buffer.size());
    if (!pIO)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "[ERROR] TTF: SDL_IOFromConstMem failed for %s : %s ", this->getPath().c_str(), SDL_GetError());
        this->setError("SDL_IOFromConstMem failed");
        return nullptr;
    }

    TTF_Font* pFont = TTF_OpenFontIO(pIO, true, (float)nSize);
    if (!pFont)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "[ERROR] Failed to load font [%s_%d] : %s", this->getKey().c_str(), nSize, SDL_GetError());
        this->setError(std::string("TTF_OpenFontIO failed for ") + this->getKey());
        return nullptr;
    }
    return pFont;
}
