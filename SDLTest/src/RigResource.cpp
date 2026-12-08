// ---------------------------------------------------------------------------
// Responsibilities: read a .rig.json through AssetPath and parse it. There is no second
// (main-thread) stage: a rig owns no GPU object.
// ---------------------------------------------------------------------------

#include "RigResource.h"
#include "RigSerializer.h"
#include "AssetPath.h"
#include <SDL3/SDL.h>

RigResource::RigResource(const std::string& strKey, const std::string& strPath)
    : AResource(strKey, strPath)
{}

// loadData: O(N) for the N bytes of the file. WORKER-SAFE.
bool RigResource::loadData()
{
    AssetBuffer buffer;
    std::string strError;
    if (!AssetPath::read(this->getPath(), buffer, &strError))
    {
        this->setError(strError);
        return false;
    }

    if (this->isCancelled()) return false;

    RigData parsed;
    if (!RigSerializer::parse(reinterpret_cast<const char*>(buffer.data()), buffer.size(), parsed, strError))
    {
        this->setError(strError);
        return false;
    }

    this->data = std::move(parsed);
    return true;
}

void RigResource::unload()
{
    this->data = RigData();
}

// getMemoryBytes: an estimate (the containers and the keys); a rig is a few KB
size_t RigResource::getMemoryBytes() const
{
    size_t nBytes = sizeof(RigData);
    nBytes += this->data.vecBone.size() * sizeof(RigBoneData);
    nBytes += this->data.vecSlot.size() * sizeof(RigSlotData);
    nBytes += this->data.vecTexture.size() * sizeof(RigTextureRef);

    for (const RigAnimationData& anim : this->data.vecAnimation)
    {
        nBytes += sizeof(RigAnimationData);
        for (const RigTrack& track : anim.vecTrack)
        {
            nBytes += sizeof(RigTrack) + track.vecKey.size() * sizeof(RigKey);
        }
    }
    return nBytes;
}
