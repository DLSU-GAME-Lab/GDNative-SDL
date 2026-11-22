// ---------------------------------------------------------------------------
// Responsibilities: decode texture files and turn them into SDL_Textures.
// ---------------------------------------------------------------------------

#include "TextureResource.h"
#include "AssetPath.h"
#include "AssetTimer.h"
#include "ThreadGuard.h"
#include <SDL3_image/SDL_image.h>

TextureResource::TextureResource(const std::string& strKey, const std::string& strPath,
    SDL_Renderer* pRenderer, const std::vector<std::string>& vecFramePath)
    : AResource(strKey, strPath)
    , pRenderer(pRenderer)
{
    for (const std::string& strFrame : vecFramePath)
    {
        Frame frame;
        frame.strPath = strFrame;
        this->vecFrame.push_back(frame);
    }
}

TextureResource::~TextureResource()
{
    this->unload();   // safe to repeat, the manager normally has done it already
}

// loadData: O(F) file reads + decodes, F = number of frames. This is where the
// time goes, and the only part that can move to a worker thread later.
bool TextureResource::loadData()
{
    size_t i = 0;
    while (i < this->vecFrame.size())
    {
        if (this->isCancelled()) return false;

        if (this->decodeFrame(this->vecFrame[i]))
        {
            i++;
        }
        else
        {
            this->vecFrame.erase(this->vecFrame.begin() + i);   // already logged
        }
    }

    return !this->vecFrame.empty();
}

// finalize: O(F) texture uploads. MAIN THREAD ONLY (it uses the renderer).
bool TextureResource::finalize()
{
    ASSERT_MAIN_THREAD();

    if (!this->pRenderer)
    {
        this->setError("no renderer to create the texture with");
        return false;
    }

    size_t i = 0;
    while (i < this->vecFrame.size())
    {
        if (!this->vecFrame[i].pSurface)
        {
            i++;   // already has its texture (a frame added with appendFrame)
        }
        else if (this->createTexture(this->vecFrame[i]))
        {
            i++;
        }
        else
        {
            this->vecFrame.erase(this->vecFrame.begin() + i);
        }
    }

    return !this->vecFrame.empty();
}

// unload: safe in any state, including after a failed load
void TextureResource::unload()
{
    for (Frame& frame : this->vecFrame) freeFrame(frame);
    this->vecFrame.clear();
}

size_t TextureResource::getMemoryBytes() const
{
    size_t nBytes = 0;
    for (const Frame& frame : this->vecFrame) nBytes += frame.nBytes;
    return nBytes;
}

bool TextureResource::appendFrame(const std::string& strPath)
{
    ASSERT_MAIN_THREAD();

    const std::string strResolved = AssetPath::resolve(strPath);
    for (const Frame& frame : this->vecFrame)
    {
        if (AssetPath::resolve(frame.strPath) == strResolved) return true;
    }

    ASSET_TIMER("texture", this->getKey());

    Frame frame;
    frame.strPath = strPath;
    if (!this->pRenderer || !this->decodeFrame(frame) || !this->createTexture(frame)) return false;

    this->vecFrame.push_back(frame);
    return true;
}

// recreate: O(F) file reads, decodes and uploads, on the main thread (a device reset is rare and
// everything has to be back before the next frame is drawn)
bool TextureResource::recreate(std::vector<std::pair<SDL_Texture*, SDL_Texture*>>& vecPairOut)
{
    ASSERT_MAIN_THREAD();

    bool bAll = true;
    for (Frame& frame : this->vecFrame)
    {
        SDL_Texture* pOld = frame.pTexture;
        frame.pTexture = nullptr;

        // createTexture() frees the surface either way and leaves pTexture null when it fails
        if (this->pRenderer && this->decodeFrame(frame) && this->createTexture(frame))
        {
            vecPairOut.emplace_back(pOld, frame.pTexture);
        }
        else
        {
            frame.pTexture = pOld;
            bAll = false;
        }
    }
    return bAll;
}

SDL_Texture* TextureResource::getTexture(size_t nIndex) const
{
    return nIndex < this->vecFrame.size() ? this->vecFrame[nIndex].pTexture : nullptr;
}

// reads the file through AssetPath (desktop/Android path rule and the extension
// case fallback) and decodes it from memory. WORKER-SAFE.
bool TextureResource::decodeFrame(Frame& frame)
{
    AssetBuffer buffer;
    std::string strError;
    if (!AssetPath::read(frame.strPath, buffer, &strError))
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "[TextureResource] can't read '%s': %s", frame.strPath.c_str(), strError.c_str());
        this->setError(strError);
        return false;
    }

    SDL_IOStream* pIO = SDL_IOFromConstMem(buffer.data(), buffer.size());
    SDL_Surface* pSurface = pIO ? IMG_Load_IO(pIO, true) : nullptr;
    if (!pSurface)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "[TextureResource] can't decode '%s': %s", frame.strPath.c_str(), SDL_GetError());
        this->setError(std::string("can't decode ") + frame.strPath);
        return false;
    }

    frame.pSurface = pSurface;
    frame.nBytes = (size_t)pSurface->w * (size_t)pSurface->h * 4;
    return true;
}

// the surface is freed either way
bool TextureResource::createTexture(Frame& frame)
{
    frame.pTexture = SDL_CreateTextureFromSurface(this->pRenderer, frame.pSurface);
    SDL_DestroySurface(frame.pSurface);
    frame.pSurface = nullptr;

    if (!frame.pTexture)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "[TextureResource] can't create the texture for '%s': %s", frame.strPath.c_str(), SDL_GetError());
        this->setError(std::string("can't create the texture for ") + frame.strPath);
        return false;
    }
    return true;
}

void TextureResource::freeFrame(Frame& frame)
{
    if (frame.pTexture)
    {
        ASSERT_MAIN_THREAD();   // a texture belongs to the renderer
        SDL_DestroyTexture(frame.pTexture);
        frame.pTexture = nullptr;
    }
    if (frame.pSurface)
    {
        SDL_DestroySurface(frame.pSurface);
        frame.pSurface = nullptr;
    }
}
