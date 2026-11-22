#include "ShaderManager.h"
#include "TextureManager.h"
#include "TextureResource.h"
#include "ShaderResource.h"
#include "ThreadGuard.h"

SDL_Renderer* ShaderManager::createRenderer(SDL_Window* pWindow, bool bUseGPU)
{
    ASSERT_MAIN_THREAD();

    SDL_Renderer* pRenderer = nullptr;
    if (bUseGPU)
    {
        SDL_SetHint(SDL_HINT_GPU_DRIVER, "vulkan");        // we ship SPIR-V only
        pRenderer = SDL_CreateGPURenderer(NULL, pWindow);  // renderer creates AND owns the GPU device
        if (pRenderer)
        {
            SDL_Log("GPU renderer created");
        }
        else
        {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "GPU renderer unavailable (%s), falling back", SDL_GetError());
        }
    }
    if (!pRenderer) pRenderer = SDL_CreateRenderer(pWindow, NULL);
    return pRenderer;
}

// Only checks that custom shaders can work at all, the shader itself is loaded
// on first use (see loadShimmerResources).
bool ShaderManager::init(SDL_Renderer* renderer)
{
    ASSERT_MAIN_THREAD();

    pRenderer = renderer;
    pDevice = renderer ? SDL_GetGPURendererDevice(renderer) : nullptr;   // NULL if not a GPU renderer
    if (!pDevice)
    {
        SDL_Log("[ShaderManager] Not a GPU renderer - custom shaders disabled.");
        return false;
    }

    if (!(SDL_GetGPUShaderFormats(pDevice) & SDL_GPU_SHADERFORMAT_SPIRV))
    {
        SDL_Log("[ShaderManager] GPU device has no SPIR-V support - custom shaders disabled.");
        return false;
    }

    SDL_Log("[ShaderManager] GPU renderer ready (SPIR-V), shaders load on first use.");
    return true;
}

// prefetchShimmer: only queues the file read; loadShimmerResources() takes the finished
// shader (or waits for it) the first time a material is asked for.
void ShaderManager::prefetchShimmer(int nPriority)
{
    ASSERT_MAIN_THREAD();

    if (!isSupported() || bShimmerLoaded || bShimmerFailed) return;
    if (this->findShader("shimmer") || this->isPending("shimmer")) return;

    this->nPendingSamplers = 3;
    this->nPendingUniformBuffers = 1;
    AResourceManager::loadAsync("shaders/sprite_shimmer.frag.spv", "shimmer", nPriority);
    this->nPendingSamplers = 0;
    this->nPendingUniformBuffers = 0;
}

// Creates the shader and the helper objects the first time a material is asked
// for. A failure is logged once and shaders stay off for the rest of the run.
// The shader is a resource of this manager ("shimmer"); the sampler and the two
// 1x1 textures stay with the manager. Anything that already exists is reused.
bool ShaderManager::loadShimmerResources()
{
    ASSERT_MAIN_THREAD();

    if (bShimmerLoaded) return true;
    if (bShimmerFailed) return false;

    // Slot 0 = the sprite SDL draws, slot 1 = normal map, slot 2 = mask. One uniform block.
    if (!this->findShader("shimmer"))
    {
        this->nPendingSamplers = 3;
        this->nPendingUniformBuffers = 1;
        bool bLoaded = AResourceManager::load("shaders/sprite_shimmer.frag.spv", "shimmer");
        this->nPendingSamplers = 0;
        this->nPendingUniformBuffers = 0;

        if (!bLoaded) { bShimmerFailed = true; return false; }
    }
    pShimmerShader = this->findShader("shimmer")->getShader();

    if (!pLinearSampler)
    {
        SDL_GPUSamplerCreateInfo si;
        SDL_zero(si);
        si.min_filter = SDL_GPU_FILTER_LINEAR;
        si.mag_filter = SDL_GPU_FILTER_LINEAR;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        si.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        si.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        pLinearSampler = SDL_CreateGPUSampler(pDevice, &si);
        if (!pLinearSampler)
        {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[ShaderManager] SDL_CreateGPUSampler failed: %s", SDL_GetError());
            releaseResources();
            bShimmerFailed = true;
            return false;
        }
    }

    // Flat normal (pointing straight at the viewer) for sprites with no normal map.
    if (!pFlatNormal)
    {
        const Uint8 flat[4] = { 128, 128, 255, 255 };
        pFlatNormal = SDL_CreateTexture(pRenderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 1, 1);
        if (!pFlatNormal || !SDL_UpdateTexture(pFlatNormal, NULL, flat, 4))
        {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[ShaderManager] flat normal texture failed: %s", SDL_GetError());
            releaseResources();
            bShimmerFailed = true;
            return false;
        }
    }

    // White mask for sprites with no mask, so the whole sprite can shimmer.
    if (!pFlatMask)
    {
        const Uint8 white[4] = { 255, 255, 255, 255 };
        pFlatMask = SDL_CreateTexture(pRenderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 1, 1);
        if (!pFlatMask || !SDL_UpdateTexture(pFlatMask, NULL, white, 4))
        {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[ShaderManager] flat mask texture failed: %s", SDL_GetError());
            releaseResources();
            bShimmerFailed = true;
            return false;
        }
    }

    SDL_Log("[ShaderManager] Shimmer shader loaded.");
    bShimmerLoaded = true;
    return true;
}

ShaderMaterial* ShaderManager::createShimmerMaterial(SDL_Texture* pNormalTexture, SDL_Texture* pMaskTexture)
{
    ASSERT_MAIN_THREAD();

    SDL_GPUTexture* gpuNormal = (SDL_GPUTexture*)SDL_GetPointerProperty(
        SDL_GetTextureProperties(pNormalTexture), SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER, NULL);
    SDL_GPUTexture* gpuMask = (SDL_GPUTexture*)SDL_GetPointerProperty(
        SDL_GetTextureProperties(pMaskTexture), SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER, NULL);
    if (!gpuNormal || !gpuMask)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[ShaderManager] Texture has no GPU texture pointer");
        return nullptr;
    }

    // bound after the sprite SDL draws: [0] = slot 1 (normal map), [1] = slot 2 (mask)
    SDL_GPUTextureSamplerBinding bindings[2];
    SDL_zero(bindings);
    bindings[0].texture = gpuNormal;
    bindings[0].sampler = pLinearSampler;
    bindings[1].texture = gpuMask;
    bindings[1].sampler = pLinearSampler;

    SDL_GPURenderStateCreateInfo ci;
    SDL_zero(ci);
    ci.fragment_shader = pShimmerShader;
    ci.num_sampler_bindings = 2;
    ci.sampler_bindings = bindings;

    SDL_GPURenderState* state = SDL_CreateGPURenderState(pRenderer, &ci);
    if (!state)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[ShaderManager] SDL_CreateGPURenderState failed: %s", SDL_GetError());
        return nullptr;
    }

    ShaderMaterial* mat = new ShaderMaterial();
    mat->pState = state;
    mat->setShimmerUniforms(defaultStyle);   // sane defaults until the first real update
    return mat;
}

ShaderMaterial* ShaderManager::getShimmerMaterial(const std::string& normalMapKey, const std::string& maskKey)
{
    ASSERT_MAIN_THREAD();

    if (!isSupported() || !loadShimmerResources()) return nullptr;

    SDL_Texture* normalTex = pFlatNormal;
    if (!normalMapKey.empty())
    {
        normalTex = TextureManager::getInstance()->get(normalMapKey);
        if (!normalTex) return nullptr;     // missing normal map: caller draws plain
    }

    SDL_Texture* maskTex = pFlatMask;
    if (!maskKey.empty())
    {
        maskTex = TextureManager::getInstance()->get(maskKey);
        if (!maskTex) return nullptr;       // missing mask: caller draws plain
    }

    auto key = std::make_pair(normalTex, maskTex);
    auto it = mapShimmer.find(key);
    if (it != mapShimmer.end()) return it->second.get();

    ShaderMaterial* mat = createShimmerMaterial(normalTex, maskTex);
    if (!mat) return nullptr;
    mapShimmer[key].reset(mat);
    return mat;
}

void ShaderManager::onTextureDestroyed(SDL_Texture* pTexture)
{
    ASSERT_MAIN_THREAD();

    // destroys every render state that references it, as the normal map or the mask
    for (auto it = mapShimmer.begin(); it != mapShimmer.end(); )
    {
        if (it->first.first == pTexture || it->first.second == pTexture)
            it = mapShimmer.erase(it);
        else
            ++it;
    }
}

// Releases whatever loadShimmerResources created (also used when it fails partway).
// The shader is unloaded first: that event drops the materials, which must not
// outlive the shader they were made from.
void ShaderManager::releaseResources()
{
    ASSERT_MAIN_THREAD();

    if (this->findShader("shimmer")) AResourceManager::unload("shimmer");

    if (pDevice && pLinearSampler) SDL_ReleaseGPUSampler(pDevice, pLinearSampler);
    if (pFlatNormal) SDL_DestroyTexture(pFlatNormal);
    if (pFlatMask) SDL_DestroyTexture(pFlatMask);
    pLinearSampler = nullptr;
    pShimmerShader = nullptr;
    pFlatNormal = nullptr;
    pFlatMask = nullptr;
    bShimmerLoaded = false;
}

void ShaderManager::shutdown()
{
    ASSERT_MAIN_THREAD();

    if (pDevice) SDL_SetGPURenderState(pRenderer, NULL);   // only a GPU renderer has a render state

    TextureManager* pTextures = TextureManager::getInstance();
    if (pTextures) pTextures->removeListener(this);

    mapShimmer.clear();
    releaseResources();
}

ShaderResource* ShaderManager::findShader(const std::string& strKey) const
{
    return static_cast<ShaderResource*>(this->find(strKey));
}

AResource* ShaderManager::createResource(const std::string& strKey, const std::string& strPath)
{
    return new ShaderResource(strKey, strPath, this->pDevice, this->nPendingSamplers, this->nPendingUniformBuffers);
}

// Both kinds of unloading arrive here, while the resource is still valid:
// - this manager's shader: no material may outlive it, and the cached pointer goes
// - a texture of the TextureManager: the materials that use any of its frames go
void ShaderManager::onResourceUnloading(AResourceManager* pManager, AResource* pResource)
{
    ASSERT_MAIN_THREAD();

    if (pManager == this)
    {
        mapShimmer.clear();
        pShimmerShader = nullptr;
        bShimmerLoaded = false;
        return;
    }

    if (pManager == TextureManager::getInstance())
    {
        TextureResource* pTexture = static_cast<TextureResource*>(pResource);
        for (size_t i = 0; i < pTexture->getFrameCount(); i++)
        {
            this->onTextureDestroyed(pTexture->getTexture(i));
        }
    }
}

/* * * * * * * * * * * * * * * * * * * * *
 *       SINGLETON-RELATED CONTENT       *
 * * * * * * * * * * * * * * * * * * * * */
ShaderManager* ShaderManager::P_SHARED_INSTANCE = NULL;

ShaderManager::~ShaderManager()
{
    this->unloadAll();   // destroy() has normally done this already
}

void ShaderManager::initialize(SDL_Renderer* pRenderer)
{
    ASSERT_MAIN_THREAD();

    if (P_SHARED_INSTANCE) destroy();
    P_SHARED_INSTANCE = new ShaderManager();
    P_SHARED_INSTANCE->bSupported = P_SHARED_INSTANCE->init(pRenderer);

    // materials hold GPU textures, so they have to go when a texture is unloaded
    // (TextureManager is created before this manager and destroyed after it)
    if (P_SHARED_INSTANCE->bSupported && TextureManager::getInstance())
    {
        TextureManager::getInstance()->addListener(P_SHARED_INSTANCE);
    }
}

void ShaderManager::destroy()
{
    ASSERT_MAIN_THREAD();

    if (!P_SHARED_INSTANCE) return;
    P_SHARED_INSTANCE->shutdown();
    delete P_SHARED_INSTANCE;
    P_SHARED_INSTANCE = NULL;
}

ShaderManager* ShaderManager::getInstance()
{
    return P_SHARED_INSTANCE;
}