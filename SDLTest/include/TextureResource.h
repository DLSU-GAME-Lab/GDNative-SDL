#pragma once
#include "AResource.h"
#include <SDL3/SDL.h>
#include <string>
#include <utility>
#include <vector>

// ---------------------------------------------------------------------------
// TextureResource: one texture key made of one or more frames (a sprite has one,
// an animation loaded from a folder has several, in play order).
//   loadData() : read and decode every frame into an SDL_Surface. WORKER-SAFE:
//                no renderer, no GPU, no manager.
//   finalize() : turn the surfaces into SDL_Textures and free the surfaces.
//                MAIN THREAD ONLY.
// A frame that can't be read or decoded is dropped and logged, like the old
// loader did; the resource only fails when no frame is left.
// ---------------------------------------------------------------------------
class TextureResource : public AResource
{
private:
    struct Frame
    {
        std::string strPath;
        SDL_Surface* pSurface = nullptr;   // only between loadData() and finalize()
        SDL_Texture* pTexture = nullptr;
        size_t nBytes = 0;
    };

    SDL_Renderer* pRenderer;
    std::vector<Frame> vecFrame;

public:
    TextureResource(const std::string& strKey, const std::string& strPath,
        SDL_Renderer* pRenderer, const std::vector<std::string>& vecFramePath);
    ~TextureResource() override;

    const char* getTypeName() const override { return "texture"; }
    bool loadData() override;
    bool finalize() override;
    void unload() override;
    size_t getMemoryBytes() const override;

    // Adds one more frame to a resource that is already loaded (both stages, on
    // this thread). A path that is already a frame is not added twice; returns
    // true in that case too. MAIN THREAD ONLY.
    bool appendFrame(const std::string& strPath);

    // After a render device reset the textures are gone: every frame is decoded again from its
    // file and uploaded as a new texture. Adds (old, new) pairs to vecPairOut, the old textures
    // are NOT destroyed here (the caller keeps them for a while, see TextureManager). A frame that
    // can't be rebuilt keeps its old texture. Returns false when any frame failed. MAIN THREAD ONLY.
    bool recreate(std::vector<std::pair<SDL_Texture*, SDL_Texture*>>& vecPairOut);

    size_t getFrameCount() const { return vecFrame.size(); }
    SDL_Texture* getTexture(size_t nIndex) const;

private:
    bool decodeFrame(Frame& frame);
    bool createTexture(Frame& frame);
    static void freeFrame(Frame& frame);
};
