#pragma once
#include <SDL3/SDL.h>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// AssetBuffer: the bytes of one asset file. Freed automatically, move-only, so a
// worker thread can hand it to the main thread later.
// ---------------------------------------------------------------------------
class AssetBuffer
{
private:
    void* pData;
    size_t nSize;

public:
    AssetBuffer() : pData(nullptr), nSize(0) {}
    AssetBuffer(void* pData, size_t nSize) : pData(pData), nSize(nSize) {}
    ~AssetBuffer() { reset(); }

    AssetBuffer(const AssetBuffer&) = delete;
    AssetBuffer& operator=(const AssetBuffer&) = delete;
    AssetBuffer(AssetBuffer&& other) noexcept : pData(other.pData), nSize(other.nSize)
    {
        other.pData = nullptr;
        other.nSize = 0;
    }
    AssetBuffer& operator=(AssetBuffer&& other) noexcept
    {
        if (this != &other)
        {
            reset();
            pData = other.pData;
            nSize = other.nSize;
            other.pData = nullptr;
            other.nSize = 0;
        }
        return *this;
    }

    const Uint8* data() const { return static_cast<const Uint8*>(pData); }
    size_t size() const { return nSize; }
    bool empty() const { return pData == nullptr || nSize == 0; }

    // gives up ownership, the caller must SDL_free the pointer
    void* release()
    {
        void* p = pData;
        pData = nullptr;
        nSize = 0;
        return p;
    }

    void reset();
};

// ---------------------------------------------------------------------------
// AssetPath: the one place that knows where assets live and how to read them.
//   Desktop:  "textures/a.png" -> "Assets/textures/a.png"
//   Android:  "textures/a.png" -> "textures/a.png" (APK assets have no prefix)
// A path that already starts with "Assets/" is accepted on both. Reading goes
// through SDL, which also reads APK assets. Everything here is safe to call from
// a worker thread.
// ---------------------------------------------------------------------------
class AssetPath
{
public:
    // path for this platform
    static std::string resolve(const std::string& strPath);

    // same, for either platform (used by resolve, and by tests)
    static std::string resolveFor(const std::string& strPath, bool bAndroid);

    // the exact path first, then the same name with a lower-case and an
    // upper-case extension (".PNG" / ".png"), because Android is case sensitive
    static std::vector<std::string> candidates(const std::string& strPath);

    // true if the asset can be opened
    static bool exists(const std::string& strPath);

    // reads the whole asset, trying the candidates in order. Returns false and
    // fills strError (when given) on failure.
    static bool read(const std::string& strPath, AssetBuffer& bufferOut, std::string* pError = nullptr);
};
