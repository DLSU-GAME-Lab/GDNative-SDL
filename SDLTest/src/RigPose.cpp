// ---------------------------------------------------------------------------
// Responsibilities: evaluate animations into bone locals and turn the locals into world
// matrices. No SDL, no rendering.
// ---------------------------------------------------------------------------

#include "RigPose.h"
#include <algorithm>
#include <cmath>

RigPose::RigPose(const RigData* pData) : pData(pData)
{
    const size_t nCount = pData ? pData->vecBone.size() : 0;
    this->vecLocal.resize(nCount);
    this->vecWorld.resize(nCount);

    this->setToSetup();
    this->updateWorld();
}

// setToSetup: O(B)
void RigPose::setToSetup()
{
    if (!this->pData) return;

    for (size_t i = 0; i < this->vecLocal.size(); i++)
    {
        const RigBoneData& bone = this->pData->vecBone[i];
        this->vecLocal[i].pos = bone.pos;
        this->vecLocal[i].fRotation = bone.fRotation;
        this->vecLocal[i].scale = bone.scale;
    }
}

float RigPose::blendAngle(float fCurrent, float fTarget, float fWeight)
{
    if (fWeight >= 1.0f) return fTarget;
    if (fWeight <= 0.0f) return fCurrent;

    float fDelta = std::fmod(fTarget - fCurrent, 360.0f);
    if (fDelta > 180.0f) fDelta -= 360.0f;
    else if (fDelta < -180.0f) fDelta += 360.0f;

    return fCurrent + fDelta * fWeight;
}

// applyAnimation: O(T log K) for T tracks of K keys
void RigPose::applyAnimation(const RigAnimationData& anim, float fTime, float fWeight)
{
    if (!this->pData || fWeight <= 0.0f) return;
    fWeight = std::min(1.0f, fWeight);

    const int nBones = (int)this->vecLocal.size();

    for (const RigTrack& track : anim.vecTrack)
    {
        if (track.nBone < 0 || track.nBone >= nBones) continue;

        float fX = 0.0f;
        float fY = 0.0f;
        if (!track.sample(fTime, fX, fY)) continue;

        const RigBoneData& setup = this->pData->vecBone[track.nBone];
        RigBoneLocal& local = this->vecLocal[track.nBone];

        switch (track.EChannel)
        {
        case RigChannel::ROTATE:
            local.fRotation = blendAngle(local.fRotation, setup.fRotation + fX, fWeight);
            break;

        case RigChannel::TRANSLATE:
        {
            const float fTargetX = setup.pos.x + fX;
            const float fTargetY = setup.pos.y + fY;
            local.pos.x += (fTargetX - local.pos.x) * fWeight;
            local.pos.y += (fTargetY - local.pos.y) * fWeight;
            break;
        }

        case RigChannel::SCALE:
        {
            const float fTargetX = setup.scale.x * fX;
            const float fTargetY = setup.scale.y * fY;
            local.scale.x += (fTargetX - local.scale.x) * fWeight;
            local.scale.y += (fTargetY - local.scale.y) * fWeight;
            break;
        }

        default:
            break;
        }
    }
}

// updateWorld: O(B). Bones are stored parent first, so one pass is enough.
void RigPose::updateWorld()
{
    if (!this->pData) return;

    for (size_t i = 0; i < this->vecLocal.size(); i++)
    {
        const RigBoneLocal& local = this->vecLocal[i];
        const RigMatrix matrix = RigMatrix::fromTRS(local.pos, local.fRotation, local.scale);

        const int nParent = this->pData->vecBone[i].nParent;
        this->vecWorld[i] = (nParent >= 0 ? this->vecWorld[nParent] : this->rootMatrix) * matrix;
    }
}

// computeWorld: O(depth)
RigMatrix RigPose::computeWorld(int nBone) const
{
    if (!this->pData || nBone < 0 || nBone >= (int)this->vecLocal.size()) return this->rootMatrix;

    const RigBoneLocal& local = this->vecLocal[nBone];
    const RigMatrix parent = this->computeWorld(this->pData->vecBone[nBone].nParent);
    return parent * RigMatrix::fromTRS(local.pos, local.fRotation, local.scale);
}

Vector2D RigPose::getWorldPosition(int nBone) const
{
    return this->vecWorld[nBone].getPosition();
}

Vector2D RigPose::getWorldTip(int nBone) const
{
    const float fLength = this->pData->vecBone[nBone].fLength;
    return this->vecWorld[nBone].transformPoint(Vector2D(fLength, 0.0f));
}

// lookAt: O(depth)
void RigPose::lookAt(int nBone, const Vector2D& target, float fWeight, float fOffsetDegrees)
{
    if (!this->pData || nBone < 0 || nBone >= (int)this->vecLocal.size()) return;

    // the target in the space the bone's local position is expressed in
    const RigMatrix parent = this->computeWorld(this->pData->vecBone[nBone].nParent);
    const Vector2D local = parent.inverse().transformPoint(target);

    RigBoneLocal& bone = this->vecLocal[nBone];
    const float fDx = local.x - bone.pos.x;
    const float fDy = local.y - bone.pos.y;
    if (fDx == 0.0f && fDy == 0.0f) return;

    // y is down and a positive rotation is counter-clockwise on screen: the x axis of a bone rotated by
    // t points at (cos t, -sin t)
    const float fAim = std::atan2(-fDy, fDx) * RIG_RAD_TO_DEG + fOffsetDegrees;
    bone.fRotation = blendAngle(bone.fRotation, fAim, fWeight);
}
