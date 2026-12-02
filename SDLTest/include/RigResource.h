#pragma once
#include "AResource.h"
#include "RigData.h"

// ---------------------------------------------------------------------------
// RigResource: one loaded .rig.json. It only holds the parsed RigData: the textures the rig lists are
// separate TextureManager resources, taken by the ResourceGroup that declares the rig (see
// ResourceGroup::addRig), so they are decoded on the workers like every other texture and shared by
// reference count.
// ---------------------------------------------------------------------------
class RigResource : public AResource
{
private:
    RigData data;

public:
    RigResource(const std::string& strKey, const std::string& strPath);

    const char* getTypeName() const override { return "rig"; }

    bool loadData() override;   // worker-safe: read and parse the file
    void unload() override;
    size_t getMemoryBytes() const override;

    // valid while the resource is LOADED
    const RigData& getData() const { return this->data; }
    RigData& getData() { return this->data; }
};
