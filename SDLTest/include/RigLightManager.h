#pragma once
#include "IResourceListener.h"
#include "RigLighting.h"
#include <SDL3/SDL.h>
#include <map>
#include <memory>
#include <string>
#include <utility>

// ---------------------------------------------------------------------------
// RigLightMaterial: the render state of the lighting shader for one normal map and one mask. Like ShaderMaterial, it is
// bound around a draw and unbound after it; its uniforms are the part's own and are set before the draw.
// ---------------------------------------------------------------------------
class RigLightMaterial
{
private:
    SDL_GPURenderState* pState = nullptr;
    RigLightUniforms last;
    bool bHasUniforms = false;

    friend class RigLightManager;

public:
    ~RigLightMaterial();

    // Every uniform change makes SDL flush the queued draws, so unchanged data is skipped.
    bool setUniforms(const RigLightUniforms& uniforms);
    bool bind(SDL_Renderer* pRenderer);
    static void unbind(SDL_Renderer* pRenderer);
};

// ---------------------------------------------------------------------------
// RigLightManager: the lighting shader (shaders/rig_lit.frag.spv), its sampler, the flat textures for a part that has no
// map, and the materials, one per (normal map, mask) pair. It is what ShaderManager is for the shimmer shader, and works
// the same way: it only exists on the GPU renderer (isSupported()), and it drops a material when a texture it uses is unloaded.
//
// Create it after TextureManager and ShaderManager, destroy it before them (GemHunterMatch::initializeSystems / destroySystems).
// Main thread only.
// ---------------------------------------------------------------------------
class RigLightManager : public IResourceListener
{
private:
    SDL_Renderer* pRenderer = nullptr;
    SDL_GPUDevice* pDevice = nullptr;
    bool bSupported = false;
    bool bLoaded = false;
    bool bFailed = false;

    SDL_GPUShader* pShader = nullptr;
    SDL_GPUSampler* pSampler = nullptr;
    SDL_Texture* pFlatNormal = nullptr;   // a normal that points at the viewer, for a part with no normal map
    SDL_Texture* pFlatMask = nullptr;     // no rim, for a part with no mask

    std::map<std::pair<SDL_Texture*, SDL_Texture*>, std::unique_ptr<RigLightMaterial>> mapMaterial;

public:
    ~RigLightManager();

    bool isSupported() const { return this->bSupported && !this->bFailed; }

    // The material for this normal map and mask (TextureManager keys; an empty key = flat normal / no rim). nullptr when a
    // named texture is not loaded or the shader is not available: the caller draws plain. O(log M) for M materials.
    RigLightMaterial* getMaterial(const std::string& strNormalKey, const std::string& strMaskKey);

    void onResourceUnloading(AResourceManager* pManager, AResource* pResource) override;

    /* * * * * * * * * * * * * * * * * * * * *
     *       SINGLETON-RELATED CONTENT       *
     * * * * * * * * * * * * * * * * * * * * */
private:
    static RigLightManager* P_SHARED_INSTANCE;

private:
    RigLightManager() {};
    RigLightManager(const RigLightManager&) = delete;
    RigLightManager& operator=(const RigLightManager&) = delete;

    bool init(SDL_Renderer* pRenderer);
    bool loadResources();
    void releaseResources();
    void shutdown();
    RigLightMaterial* createMaterial(SDL_Texture* pNormalTexture, SDL_Texture* pMaskTexture);

public:
    static void initialize(SDL_Renderer* pRenderer);
    static void destroy();

    static RigLightManager* getInstance();
    /* * * * * * * * * * * * * * * * * * * * */
};
