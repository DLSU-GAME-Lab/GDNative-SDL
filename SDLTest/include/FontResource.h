#pragma once
#include "AResource.h"
#include "AssetPath.h"
#include "SDL3_ttf/SDL_ttf.h"
#include <string>
#include <unordered_map>
#include <vector>

// ---------------------------------------------------------------------------
// FontResource: one font family (one font file) and the sizes opened from it.
//   loadData() : read the font file into memory, once. WORKER-SAFE.
//   finalize() : open the requested sizes with TTF_OpenFontIO. MAIN THREAD ONLY
//                (a TTF_Font must not be used from two threads at once).
// Every size is opened from the same bytes, so the file is read once however many
// sizes are used. The bytes are kept until the family is unloaded, because the
// open fonts keep reading from them.
// ---------------------------------------------------------------------------
class FontResource : public AResource
{
private:
    AssetBuffer buffer;                           // the font file
    std::vector<int> vecPendingSize;              // sizes finalize() opens
    std::unordered_map<int, TTF_Font*> mapFont;   // size -> font

public:
    FontResource(const std::string& strKey, const std::string& strPath, const std::vector<int>& vecSize);
    ~FontResource() override;

    const char* getTypeName() const override { return "font"; }
    bool loadData() override;
    bool finalize() override;
    void unload() override;
    size_t getMemoryBytes() const override { return buffer.size(); }

    // Opens one more size from the bytes already in memory (true if it is open
    // afterwards). MAIN THREAD ONLY.
    bool addSize(int nSize);

    // nullptr when this size is not open
    TTF_Font* getFont(int nSize) const;
    size_t getSizeCount() const { return mapFont.size(); }

private:
    TTF_Font* openSize(int nSize);
};
