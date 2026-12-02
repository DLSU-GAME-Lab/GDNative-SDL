#pragma once
#include "RigData.h"
#include "RigMatrix.h"
#include <vector>

// ---------------------------------------------------------------------------
// RigBoneLocal: the current local transform of one bone.
// ---------------------------------------------------------------------------
struct RigBoneLocal
{
    Vector2D pos = Vector2D(0.0f, 0.0f);
    float fRotation = 0.0f;
    Vector2D scale = Vector2D(1.0f, 1.0f);
};

// ---------------------------------------------------------------------------
// RigPose: the state of one rig instance. One RigData can be shared by many poses.
//
// A frame is built in this order:
//   1. setToSetup()            every bone back to its setup values
//   2. applyAnimation(...)     one or more animations, each one mixed over what is there
//                              (weight 1 replaces, less than 1 blends: this is the crossfade)
//   3. procedural code         change getLocal(), call lookAt(), ...
//   4. updateWorld()           the world matrices, parent first
// Reading getWorld() before step 4 gives the matrices of the previous frame.
//
// Not thread safe, main thread. Nothing here touches SDL or the renderer.
// ---------------------------------------------------------------------------
class RigPose
{
private:
    const RigData* pData;
    std::vector<RigBoneLocal> vecLocal;
    std::vector<RigMatrix> vecWorld;
    RigMatrix rootMatrix;   // where the whole rig stands: the world transform of the object that owns it

public:
    explicit RigPose(const RigData* pData);

    const RigData* getData() const { return this->pData; }
    int getBoneCount() const { return (int)this->vecLocal.size(); }

    // Every bone back to its setup values. O(B).
    void setToSetup();

    // Mixes the animation at fTime into the current locals. Only the bones the animation has
    // tracks for change. O(T log K) for T tracks. Rotations blend by the shortest way round, but at
    // weight 1 the value is taken as it is, so a spin of 360 degrees still spins.
    void applyAnimation(const RigAnimationData& anim, float fTime, float fWeight = 1.0f);

    // Computes the world matrices. O(B).
    void updateWorld();

    // --- procedural access ---
    RigBoneLocal& getLocal(int nBone) { return this->vecLocal[nBone]; }
    const RigBoneLocal& getLocal(int nBone) const { return this->vecLocal[nBone]; }

    // the world matrix as of the last updateWorld()
    const RigMatrix& getWorld(int nBone) const { return this->vecWorld[nBone]; }

    // the world matrix computed from the current locals, up the chain: O(depth). For procedural code that
    // runs between applyAnimation() and updateWorld().
    RigMatrix computeWorld(int nBone) const;

    void setRootMatrix(const RigMatrix& matrix) { this->rootMatrix = matrix; }
    const RigMatrix& getRootMatrix() const { return this->rootMatrix; }

    Vector2D getWorldPosition(int nBone) const;
    // where the bone ends (its position plus its length along its x axis), as of the last updateWorld()
    Vector2D getWorldTip(int nBone) const;

    // Turns the bone so that its x axis points at a point given in the same space as the world
    // matrices (root matrix included). fWeight blends from the current rotation; fOffsetDegrees is
    // added to the aim (for a bone whose art does not point along x). Uses the current locals of the
    // parents: O(depth).
    void lookAt(int nBone, const Vector2D& target, float fWeight = 1.0f, float fOffsetDegrees = 0.0f);

    // move cur towards target by the shortest way round; weight 1 returns target as it is
    static float blendAngle(float fCurrent, float fTarget, float fWeight);
};
