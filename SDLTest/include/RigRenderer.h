#pragma once
#include "ARenderer.h"
#include "RigData.h"
#include "RigPose.h"
#include "ShaderMaterial.h"
#include "RigLighting.h"
class RigLightMaterial;
#include <SDL3/SDL.h>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// RigRenderer: draws one rig instance. It owns the RigPose, takes the shared RigData from RigManager
// (so the rig has to be in a ResourceGroup of the scene, see ResourceGroup::addRig) and draws every
// visible slot as a textured quad with SDL_RenderGeometry, so rotation, non-uniform scale, mirroring
// and the camera all apply to the corners exactly.
//
// The owner object places the rig: its position, rotation and scale (AGameObject, rotation counter-
// clockwise like everywhere else) become the root matrix of the pose, and a screen object skips the camera.
// For a world object the camera is asked what it does to a point (where the object stands), how much it
// magnifies and how much it turns, the way SpriteRenderer uses it: a sprite is positioned and scaled by the
// camera but never drawn mirrored, so a camera whose y axis points up does not turn the rig upside down.
//
// Nothing is loaded here: the rig is looked up lazily, so an object can be created while the rig is
// still loading in the background (it draws once the data and its textures are there). Textures are
// looked up by key, and again after a render device reset (TextureManager::getEpoch), like SpriteRenderer.
//
// The shader system works like it does on a sprite (see SpriteRenderer): setLit(true) lights every slot that has a
// normal map, setShimmer(true) adds the sweeping highlight as well. The maps are the textures "<key>_Normal" and
// "<key>_Mask" of a slot's texture, which ResourceGroup::addRig(path, key, true) loads. A slot without a normal map
// is drawn plain (or only while a sweep passes, like a sprite). A slot that uses the shader is drawn on its own with
// the material bound around the draw; plain slots keep batching.
//
// The rig can also be lit by static lights (setLighting, see RigLighting and shaders/rig_lit.frag): the lights stand in the
// world, so the shading stays where the lights are while the rig moves, turns, or a part swings. This needs the normal
// maps and masks (ResourceGroup::addRig with bWithMaps) and the RigLightManager; a part without a normal map is lit as a
// flat surface with no rim. When the lighting is on it takes the place of the shimmer shader.
//
// Main thread only (it draws).
// ---------------------------------------------------------------------------
class RigRenderer : public ARenderer
{
private:
    struct SlotState
    {
        SDL_Texture* pTexture = nullptr;
        float fWidth = 0.0f;
        float fHeight = 0.0f;
        bool bVisible = true;      // runtime copy of the slot's flag, so one instance can swap looks
        bool bMapsDeclared = false;   // the rig file lists a normal map for this slot's texture
        bool bNormal = false;      // the normal map is loaded (under "<key>_Normal")
        bool bMask = false;        // so is the mask
        std::string strNormalKey;
        std::string strMaskKey;
    };

    std::string strRigKey;
    const RigData* pData;
    RigPose* pPose;
    std::vector<SlotState> vecSlot;

    RigMatrix matRoot;             // the root matrix of the last draw (screen space)

    // the shader system, as on SpriteRenderer
    bool bShimmer;                 // slots with a normal map go through the shader
    bool bSweep;                   // and the highlight sweeps (setShimmer), or only lights (setLit)
    bool bHasStyle;
    ShimmerUniforms style;
    float fShimmerSpeed;           // sweeps per second while sweeping
    float fShimmerCooldown;        // seconds of rest between two sweeps
    float fShimmerOffset;          // seconds, so several rigs do not sweep together
    float fShimmerStagger;         // seconds added per slot, so the parts sweep one after the other

    bool bLighting;                // static lights (setLighting)
    RigLighting lighting;

    int nTextureEpoch;
    bool bTexturesMissing;         // a slot has no texture yet (still loading): look again next frame
    int nWaitFrames;               // frames spent without the rig or a texture, to warn once

    std::vector<SDL_Vertex> vecVertex;   // kept between frames, so drawing allocates nothing
    std::vector<int> vecIndex;

    static constexpr int WARN_AFTER_FRAMES = 300;

public:
    explicit RigRenderer(const std::string& strRigKey);
    ~RigRenderer();

    RigRenderer(const RigRenderer&) = delete;
    RigRenderer& operator=(const RigRenderer&) = delete;

    // Updates the pose's root matrix from the owner and draws. O(B + S): one pass over the bones and one over the slots.
    void perform() override;

    // The pose of this instance, for the animator and for procedural code. nullptr until the rig is loaded.
    RigPose* getPose();

    // A point on the screen (a touch, the mouse) in rig space, the space procedural code works in (see
    // RigAnimator::setProcedural): relative to the rig's root, y down, in the pixels of the artwork. Uses the root
    // matrix of the last draw, so it is exact for the frame that is on the screen. O(1).
    Vector2D screenToRig(const Vector2D& screenPoint) const;
    const RigData* getData() const { return this->pData; }
    const std::string& getRigKey() const { return this->strRigKey; }
    bool isReady() const { return this->pPose != nullptr; }

    // --- slot looks (a mouth shape, a closed hand): one instance can show another one without touching the shared data ---
    int findSlot(const std::string& strSlotName) const;
    void setSlotVisible(int nSlot, bool bVisible);
    void setSlotVisible(const std::string& strSlotName, bool bVisible);
    bool isSlotVisible(int nSlot) const;

    // --- the shader system ---
    // lit by the normal maps, no sweep
    void setLit(bool bEnabled);
    // lit and the highlight sweeps over the parts
    void setShimmer(bool bEnabled);
    void setShimmerTiming(float fSpeed, float fCooldown, float fOffset);
    // seconds added to the sweep of every following slot (0 = all parts sweep together)
    void setShimmerStagger(float fSeconds) { this->fShimmerStagger = fSeconds; }
    // the look of the highlight and the light; the phase and the flips are set per slot
    void setShimmerStyle(const ShimmerUniforms& style);
    bool isShimmer() const { return this->bShimmer; }

    // --- static lighting ---
    // Lights the rig with these lights (a copy is kept). Fixed in the world: see RigLighting.
    void setLighting(const RigLighting& lighting);
    void clearLighting();
    bool hasLighting() const { return this->bLighting; }
    const RigLighting& getLighting() const { return this->lighting; }

private:
    bool resolve();
    void refreshTextures();
    void drawBatch(SDL_Texture* pTexture, ShaderMaterial* pMaterial, float fPhase, float fFlipX, RigLightMaterial* pLitMaterial, const RigLightUniforms* pLitUniforms);
    bool getShimmerPhase(float fExtraOffset, float& fPhase) const;
};
