#pragma once
// ---------------------------------------------------------------------------
// ShaderManager: owns custom fragment shaders + SDL_GPURenderState "materials"
// for the SDL GPU renderer (SDL 3.4+).
//
// Game-independent: nothing in here knows about a game's art, scenes or gems.
// Shaders are opt-in per sprite, so a scene that never asks for one pays
// nothing (the SPIR-V is only loaded the first time a material is requested).
//
// The SPIR-V shader is a resource of this manager ("shimmer", a ShaderResource), so
// it is read and created like every other asset and shows up in the debug panel.
// The materials are a cache kept here: they hold GPU textures, so the manager
// listens to TextureManager and drops the materials of a texture that is unloaded.
//
// If the renderer is NOT a GPU renderer (creation failed / old Android device
// without Vulkan), isSupported() is false and callers must draw plain. Nothing
// here is ever required for the game to run.
// ---------------------------------------------------------------------------
#include <SDL3/SDL.h>
#include <string>
#include <unordered_map>
#include <map>
#include <utility>
#include <memory>
#include "ShaderMaterial.h"
#include "AResourceManager.h"

class ShaderResource;

class ShaderManager : public AResourceManager, private IResourceListener
{
public:
    ~ShaderManager();

    const char* getName() const override { return "ShaderManager"; }

    // Creates the renderer for a window: the GPU renderer when bUseGPU is set
    // (required for custom shaders), the normal SDL renderer otherwise or when
    // the GPU renderer can't be created. Replaces the renderer block in Runner.
    static SDL_Renderer* createRenderer(SDL_Window* pWindow, bool bUseGPU);

    // Naming convention shared by every game: a texture loaded as "<name>" finds
    // its normal map as "<name>_Normal" and its mask as "<name>_Mask".
    static const char* normalSuffix() { return "_Normal"; }
    static const char* maskSuffix() { return "_Mask"; }

    bool isSupported() const { return bSupported && bEnabled && !bShimmerFailed; }

    // Lets a scene switch shaders off (and on again): sprites are drawn plain
    // while disabled. Does not free anything.
    void setEnabled(bool bEnabled) { this->bEnabled = bEnabled; }

    // Style used by every sprite that did not set its own, so a game or a scene
    // tunes the look in one place.
    void setDefaultStyle(const ShimmerUniforms& style) { this->defaultStyle = style; }
    const ShimmerUniforms& getDefaultStyle() const { return defaultStyle; }

    // Shimmer material for a normal map and a mask registered in TextureManager
    // under `normalMapKey` / `maskKey`. The mask uses its red channel and limits
    // where the glint shows. An empty normal key uses a built-in flat normal
    // (plain glint), an empty mask key uses a built-in white mask (whole sprite).
    // Returns nullptr if unsupported or a named texture doesn't exist.
    // Do not cache the pointer across frames/scene loads; look it up each time.
    ShaderMaterial* getShimmerMaterial(const std::string& normalMapKey, const std::string& maskKey = "");

    // Starts reading the shimmer SPIR-V in the background, so the first material request
    // finds the shader ready (or waits only for what is left) instead of reading the file
    // on the main thread. Safe to call more than once; does nothing when shaders are
    // not available. Call it when a scene that uses shimmer starts loading.
    void prefetchShimmer(int nPriority = 0);

    // Drops every material that uses this texture, so none keeps a dangling GPU
    // texture. Called through TextureManager's unloading event (see initialize()).
    void onTextureDestroyed(SDL_Texture* pTexture);

private:
    SDL_Renderer* pRenderer = nullptr;
    SDL_GPUDevice* pDevice = nullptr;      // owned by the renderer; never destroy
    SDL_GPUShader* pShimmerShader = nullptr;   // owned by the "shimmer" ShaderResource
    SDL_GPUSampler* pLinearSampler = nullptr;
    SDL_Texture* pFlatNormal = nullptr;  // 1x1 (0.5, 0.5, 1.0)
    SDL_Texture* pFlatMask = nullptr;    // 1x1 white
    bool            bSupported = false;       // GPU renderer with SPIR-V support
    bool            bEnabled = true;          // scene-level switch
    bool            bShimmerLoaded = false;   // shader + helper textures created
    bool            bShimmerFailed = false;   // loading failed once, not retried
    ShimmerUniforms defaultStyle;

    // what createResource() gives the next shader (set by loadShimmerResources)
    int             nPendingSamplers = 0;
    int             nPendingUniformBuffers = 0;

    // one material per (normal map, mask) pair
    std::map<std::pair<SDL_Texture*, SDL_Texture*>, std::unique_ptr<ShaderMaterial>> mapShimmer;

    bool init(SDL_Renderer* pRenderer);
    bool loadShimmerResources();
    void releaseResources();
    void shutdown();
    ShaderMaterial* createShimmerMaterial(SDL_Texture* pNormalTexture, SDL_Texture* pMaskTexture);
    ShaderResource* findShader(const std::string& strKey) const;

    AResource* createResource(const std::string& strKey, const std::string& strPath) override;
    void onResourceUnloading(AResourceManager* pManager, AResource* pResource) override;

    /* * * * * * * * * * * * * * * * * * * * *
     *       SINGLETON-RELATED CONTENT       *
     * * * * * * * * * * * * * * * * * * * * */
private:
    static ShaderManager* P_SHARED_INSTANCE;

private:
    ShaderManager() { this->addListener(this); }   // hears its own shader being unloaded
    ShaderManager(const ShaderManager&) = delete;
    ShaderManager& operator=(const ShaderManager&) = delete;

public:
    static void initialize(SDL_Renderer* pRenderer);
    static void destroy();
    static ShaderManager* getInstance();
    /* * * * * * * * * * * * * * * * * * * * */
};