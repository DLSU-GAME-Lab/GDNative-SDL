#pragma once
#include "AResource.h"
#include "AssetPath.h"
#include <SDL3/SDL.h>
#include <string>

// ---------------------------------------------------------------------------
// ShaderResource: one SPIR-V fragment shader (the only kind the game uses).
//   loadData() : read the SPIR-V file. WORKER-SAFE (only reads the file).
//   finalize() : create the SDL_GPUShader on the GPU device and drop the bytes.
//                MAIN THREAD ONLY.
// The device belongs to the renderer and is never destroyed here. Anything built
// from the shader (the render states of the materials) has to be destroyed before
// unload(); ShaderManager does that when it hears the unloading event.
// ---------------------------------------------------------------------------
class ShaderResource : public AResource
{
private:
    SDL_GPUDevice* pDevice;
    int nSamplers;
    int nUniformBuffers;
    AssetBuffer code;        // only between loadData() and finalize()
    size_t nCodeBytes;       // size of the SPIR-V, kept for the debug panel
    SDL_GPUShader* pShader;

public:
    ShaderResource(const std::string& strKey, const std::string& strPath,
        SDL_GPUDevice* pDevice, int nSamplers, int nUniformBuffers);
    ~ShaderResource() override;

    const char* getTypeName() const override { return "shader"; }
    bool loadData() override;
    bool finalize() override;
    void unload() override;
    size_t getMemoryBytes() const override { return nCodeBytes; }

    SDL_GPUShader* getShader() const { return pShader; }
};
