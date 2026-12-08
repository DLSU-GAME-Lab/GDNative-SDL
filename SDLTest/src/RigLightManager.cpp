// ---------------------------------------------------------------------------
// Responsibilities: create and keep the GPU objects of the rig lighting shader. The structure and the SDL calls follow
// ShaderManager (the same shader interface: the picture, the normal map and the mask as samplers 0 to 2, one uniform block).
// ---------------------------------------------------------------------------

#include "RigLightManager.h"
#include "TextureManager.h"
#include "TextureResource.h"
#include "AssetPath.h"
#include "ThreadGuard.h"

static const char* SHADER_PATH = "shaders/rig_lit.frag.spv";

RigLightMaterial::~RigLightMaterial()
{
    if (this->pState) SDL_DestroyGPURenderState(this->pState);
}

bool RigLightMaterial::setUniforms(const RigLightUniforms& uniforms)
{
    if (this->bHasUniforms && std::memcmp(&this->last, &uniforms, sizeof(uniforms)) == 0) return true;
    if (!this->pState || !SDL_SetGPURenderStateFragmentUniforms(this->pState, 0, &uniforms, sizeof(uniforms))) return false;

    this->last = uniforms;
    this->bHasUniforms = true;
    return true;
}

bool RigLightMaterial::bind(SDL_Renderer* pRenderer)
{
    return this->pState && SDL_SetGPURenderState(pRenderer, this->pState);
}

void RigLightMaterial::unbind(SDL_Renderer* pRenderer)
{
    SDL_SetGPURenderState(pRenderer, NULL);
}

// init: only checks that custom shaders can work at all, then reads the shader
bool RigLightManager::init(SDL_Renderer* pRenderer)
{
    ASSERT_MAIN_THREAD();

    this->pRenderer = pRenderer;
    this->pDevice = pRenderer ? SDL_GetGPURendererDevice(pRenderer) : nullptr;   // NULL if not a GPU renderer
    if (!this->pDevice)
    {
        SDL_Log("[RigLightManager] Not a GPU renderer - rig lighting disabled.");
        return false;
    }

    if (!(SDL_GetGPUShaderFormats(this->pDevice) & SDL_GPU_SHADERFORMAT_SPIRV))
    {
        SDL_Log("[RigLightManager] GPU device has no SPIR-V support - rig lighting disabled.");
        return false;
    }

    return this->loadResources();
}

// loadResources: the shader, the sampler and the two flat textures. A failure is logged once and the lighting stays off.
bool RigLightManager::loadResources()
{
    ASSERT_MAIN_THREAD();

    if (this->bLoaded) return true;
    if (this->bFailed) return false;

    AssetBuffer code;
    std::string strError;
    if (!AssetPath::read(SHADER_PATH, code, &strError))
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[RigLightManager] Can't load '%s': %s", SHADER_PATH, strError.c_str());
        this->bFailed = true;
        return false;
    }

    // slot 0 = the picture SDL draws, slot 1 = normal map, slot 2 = mask. One uniform block.
    SDL_GPUShaderCreateInfo info;
    SDL_zero(info);
    info.code = code.data();
    info.code_size = code.size();
    info.entrypoint = "main";
    info.format = SDL_GPU_SHADERFORMAT_SPIRV;
    info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.num_samplers = 3;
    info.num_uniform_buffers = 1;

    this->pShader = SDL_CreateGPUShader(this->pDevice, &info);
    if (!this->pShader)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[RigLightManager] SDL_CreateGPUShader('%s') failed: %s", SHADER_PATH, SDL_GetError());
        this->bFailed = true;
        return false;
    }

    SDL_GPUSamplerCreateInfo si;
    SDL_zero(si);
    si.min_filter = SDL_GPU_FILTER_LINEAR;
    si.mag_filter = SDL_GPU_FILTER_LINEAR;
    si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    si.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    si.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    this->pSampler = SDL_CreateGPUSampler(this->pDevice, &si);

    const Uint8 aFlatNormal[4] = { 128, 128, 255, 255 };
    const Uint8 aFlatMask[4] = { 0, 0, 0, 255 };
    this->pFlatNormal = SDL_CreateTexture(this->pRenderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 1, 1);
    this->pFlatMask = SDL_CreateTexture(this->pRenderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 1, 1);

    if (!this->pSampler || !this->pFlatNormal || !this->pFlatMask ||
        !SDL_UpdateTexture(this->pFlatNormal, NULL, aFlatNormal, 4) || !SDL_UpdateTexture(this->pFlatMask, NULL, aFlatMask, 4))
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[RigLightManager] sampler or flat textures failed: %s", SDL_GetError());
        this->releaseResources();
        this->bFailed = true;
        return false;
    }

    SDL_Log("[RigLightManager] Rig lighting shader loaded.");
    this->bLoaded = true;
    return true;
}

RigLightMaterial* RigLightManager::createMaterial(SDL_Texture* pNormalTexture, SDL_Texture* pMaskTexture)
{
    ASSERT_MAIN_THREAD();

    SDL_GPUTexture* pGpuNormal = (SDL_GPUTexture*)SDL_GetPointerProperty(
        SDL_GetTextureProperties(pNormalTexture), SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER, NULL);
    SDL_GPUTexture* pGpuMask = (SDL_GPUTexture*)SDL_GetPointerProperty(
        SDL_GetTextureProperties(pMaskTexture), SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER, NULL);
    if (!pGpuNormal || !pGpuMask)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[RigLightManager] Texture has no GPU texture pointer");
        return nullptr;
    }

    // bound after the picture SDL draws: [0] = slot 1 (normal map), [1] = slot 2 (mask)
    SDL_GPUTextureSamplerBinding aBinding[2];
    SDL_zero(aBinding);
    aBinding[0].texture = pGpuNormal;
    aBinding[0].sampler = this->pSampler;
    aBinding[1].texture = pGpuMask;
    aBinding[1].sampler = this->pSampler;

    SDL_GPURenderStateCreateInfo ci;
    SDL_zero(ci);
    ci.fragment_shader = this->pShader;
    ci.num_sampler_bindings = 2;
    ci.sampler_bindings = aBinding;

    SDL_GPURenderState* pState = SDL_CreateGPURenderState(this->pRenderer, &ci);
    if (!pState)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[RigLightManager] SDL_CreateGPURenderState failed: %s", SDL_GetError());
        return nullptr;
    }

    RigLightMaterial* pMaterial = new RigLightMaterial();
    pMaterial->pState = pState;
    return pMaterial;
}

RigLightMaterial* RigLightManager::getMaterial(const std::string& strNormalKey, const std::string& strMaskKey)
{
    ASSERT_MAIN_THREAD();

    if (!this->isSupported() || !this->loadResources()) return nullptr;

    SDL_Texture* pNormal = this->pFlatNormal;
    if (!strNormalKey.empty())
    {
        pNormal = TextureManager::getInstance()->get(strNormalKey);
        if (!pNormal) return nullptr;       // a named map that is not loaded: the caller draws plain
    }

    SDL_Texture* pMask = this->pFlatMask;
    if (!strMaskKey.empty())
    {
        pMask = TextureManager::getInstance()->get(strMaskKey);
        if (!pMask) return nullptr;
    }

    const std::pair<SDL_Texture*, SDL_Texture*> key(pNormal, pMask);
    auto it = this->mapMaterial.find(key);
    if (it != this->mapMaterial.end()) return it->second.get();

    RigLightMaterial* pMaterial = this->createMaterial(pNormal, pMask);
    if (!pMaterial) return nullptr;
    this->mapMaterial[key].reset(pMaterial);
    return pMaterial;
}

// a texture of the TextureManager goes: the materials that use any of its frames go with it
void RigLightManager::onResourceUnloading(AResourceManager* pManager, AResource* pResource)
{
    ASSERT_MAIN_THREAD();

    if (pManager != TextureManager::getInstance()) return;

    TextureResource* pTexture = static_cast<TextureResource*>(pResource);
    for (size_t i = 0; i < pTexture->getFrameCount(); i++)
    {
        SDL_Texture* pFrame = pTexture->getTexture(i);
        for (auto it = this->mapMaterial.begin(); it != this->mapMaterial.end(); )
        {
            if (it->first.first == pFrame || it->first.second == pFrame) it = this->mapMaterial.erase(it);
            else ++it;
        }
    }
}

// releaseResources: also used when loadResources fails partway
void RigLightManager::releaseResources()
{
    ASSERT_MAIN_THREAD();

    this->mapMaterial.clear();
    if (this->pDevice && this->pShader) SDL_ReleaseGPUShader(this->pDevice, this->pShader);
    if (this->pDevice && this->pSampler) SDL_ReleaseGPUSampler(this->pDevice, this->pSampler);
    if (this->pFlatNormal) SDL_DestroyTexture(this->pFlatNormal);
    if (this->pFlatMask) SDL_DestroyTexture(this->pFlatMask);
    this->pShader = nullptr;
    this->pSampler = nullptr;
    this->pFlatNormal = nullptr;
    this->pFlatMask = nullptr;
    this->bLoaded = false;
}

void RigLightManager::shutdown()
{
    ASSERT_MAIN_THREAD();

    if (this->pDevice) SDL_SetGPURenderState(this->pRenderer, NULL);   // only a GPU renderer has a render state

    TextureManager* pTextures = TextureManager::getInstance();
    if (pTextures) pTextures->removeListener(this);

    this->releaseResources();
}

/* * * * * * * * * * * * * * * * * * * * *
 *       SINGLETON-RELATED CONTENT       *
 * * * * * * * * * * * * * * * * * * * * */
RigLightManager* RigLightManager::P_SHARED_INSTANCE = NULL;

RigLightManager::~RigLightManager() {}

void RigLightManager::initialize(SDL_Renderer* pRenderer)
{
    ASSERT_MAIN_THREAD();

    if (P_SHARED_INSTANCE) destroy();
    P_SHARED_INSTANCE = new RigLightManager();
    P_SHARED_INSTANCE->bSupported = P_SHARED_INSTANCE->init(pRenderer);

    // the materials hold GPU textures, so they have to go when a texture is unloaded
    // (TextureManager is created before this manager and destroyed after it)
    if (P_SHARED_INSTANCE->bSupported && TextureManager::getInstance())
    {
        TextureManager::getInstance()->addListener(P_SHARED_INSTANCE);
    }
}

void RigLightManager::destroy()
{
    ASSERT_MAIN_THREAD();

    if (!P_SHARED_INSTANCE) return;
    P_SHARED_INSTANCE->shutdown();
    delete P_SHARED_INSTANCE;
    P_SHARED_INSTANCE = NULL;
}

RigLightManager* RigLightManager::getInstance()
{
    return P_SHARED_INSTANCE;
}
