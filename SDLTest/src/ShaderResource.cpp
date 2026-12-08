// ---------------------------------------------------------------------------
// Responsibilities: read a SPIR-V fragment shader and create the GPU shader.
// ---------------------------------------------------------------------------

#include "ShaderResource.h"

ShaderResource::ShaderResource(const std::string& strKey, const std::string& strPath,
    SDL_GPUDevice* pDevice, int nSamplers, int nUniformBuffers)
    : AResource(strKey, strPath)
    , pDevice(pDevice)
    , nSamplers(nSamplers)
    , nUniformBuffers(nUniformBuffers)
    , nCodeBytes(0)
    , pShader(nullptr)
{}

ShaderResource::~ShaderResource()
{
    this->unload();   // safe to repeat, the manager normally has done it already
}

// loadData: reads APK assets on Android too (AssetPath reads through SDL)
bool ShaderResource::loadData()
{
    std::string strError;
    if (!AssetPath::read(this->getPath(), this->code, &strError))
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "[ShaderResource] Can't load '%s': %s", this->getPath().c_str(), strError.c_str());
        this->setError(strError);
        return false;
    }

    this->nCodeBytes = this->code.size();
    return true;
}

bool ShaderResource::finalize()
{
    if (!this->pDevice)
    {
        this->setError("no GPU device to create the shader with");
        return false;
    }

    SDL_GPUShaderCreateInfo info;
    SDL_zero(info);
    info.code = this->code.data();
    info.code_size = this->code.size();
    info.entrypoint = "main";
    info.format = SDL_GPU_SHADERFORMAT_SPIRV;
    info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.num_samplers = this->nSamplers;
    info.num_uniform_buffers = this->nUniformBuffers;

    this->pShader = SDL_CreateGPUShader(this->pDevice, &info);
    this->code.reset();   // the GPU has its own copy now

    if (!this->pShader)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "[ShaderResource] SDL_CreateGPUShader('%s') failed: %s", this->getPath().c_str(), SDL_GetError());
        this->setError("SDL_CreateGPUShader failed");
        return false;
    }
    return true;
}

// unload: safe in any state, including after a failed load
void ShaderResource::unload()
{
    if (this->pShader && this->pDevice)
    {
        SDL_ReleaseGPUShader(this->pDevice, this->pShader);
    }
    this->pShader = nullptr;
    this->code.reset();
    this->nCodeBytes = 0;
}
