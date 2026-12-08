#pragma once
#include "AAnimator.h"
#include "RigData.h"
#include "RigPose.h"
#include <functional>
#include <string>

class RigRenderer;

// ---------------------------------------------------------------------------
// RigAnimator: plays the animations of a rig on a Rig object. It is an ANIMATOR component, so
// GameObjectManager::update runs it after the scripts, and the RigRenderer of the same object draws the result.
//
// Every frame it builds the pose from the setup pose:
//   1. the animation that is playing (and the one that is fading out, when there is a crossfade),
//   2. the procedural function, if there is one: code that changes bones on top of the animation,
//   3. the renderer turns the locals into world matrices and draws.
//
// What it plays is asked for by name and looked up when the rig is loaded, so play() can be called right
// after the object is created, while the rig is still loading in the background.
//
//   AnimationType::ONCE       plays to the end, calls the listeners, then holds the last frame
//   AnimationType::LOOP       starts over
//   AnimationType::YOYO       forward, back, forward, ... until stopped
//   AnimationType::YOYO_ONCE  forward and back once, calls the listeners, then holds the first frame
//
// Procedural code works in RIG SPACE: relative to the rig's root, y down, in the pixels of the artwork, whatever
// the owner's position, rotation, scale and camera are (RigPose::lookAt and RigRenderer::screenToRig use the same space):
//
//   pAnimator->setProcedural([pRenderer](RigPose& pose, float fDeltaTime)
//   {
//       pose.lookAt(pose.getData()->findBone("head"), pRenderer->screenToRig(mouseOnScreen), 0.3f);
//   });
//
// Main thread only.
// ---------------------------------------------------------------------------
class RigAnimator : public AAnimator
{
public:
    // called every frame after the animation, before the pose is turned into world matrices
    typedef std::function<void(RigPose&, float)> ProceduralFunction;

private:
    struct Playback
    {
        int nIndex = -1;                           // in RigData::vecAnimation, -1 = nothing
        float fTime = 0.0f;
        AnimationType EType = AnimationType::LOOP;
        bool bReverse = false;                     // YOYO and YOYO_ONCE on the way back
        bool bFinished = false;                    // ONCE and YOYO_ONCE reached their end and hold
    };

    RigRenderer* pRenderer;

    // what was asked for last, kept until the rig is there to look it up in
    bool bHasRequest;
    std::string strRequested;
    AnimationType ERequestedType;
    float fRequestedFade;

    Playback current;
    Playback previous;                             // fading out while a crossfade runs
    float fFadeElapsed;
    float fFadeDuration;

    float fSpeed;
    ProceduralFunction onProcedural;

public:
    RigAnimator();

    // Builds the pose of this frame. O(T log K) for the T tracks of the animations that play, plus the procedural function.
    void perform() override;

    // Starts an animation at once (a running one is dropped).
    void play(const std::string& strName, AnimationType EType = AnimationType::LOOP);

    // Starts an animation and blends to it from the one that is playing over fSeconds; bones that only the old
    // animation moves return to their setup pose over the same time. Without a running animation it is play().
    void crossfadeTo(const std::string& strName, float fSeconds, AnimationType EType = AnimationType::LOOP);

    void pause() { this->bIsPlaying = false; }
    void resume() { this->bIsPlaying = this->current.nIndex >= 0 && !this->current.bFinished; }

    // Stops and returns to the setup pose (procedural code still runs).
    void stop();

    void setSpeed(float fSpeed) { this->fSpeed = fSpeed < 0.0f ? 0.0f : fSpeed; }
    float getSpeed() const { return this->fSpeed; }

    // seconds into the current animation
    void setTime(float fTime);
    float getTime() const { return this->current.fTime; }
    float getDuration() const;
    bool isPlaying() const { return this->bIsPlaying; }
    bool isCrossfading() const { return this->previous.nIndex >= 0; }
    std::string getCurrentName() const;

    // Code that changes bones on top of the animation every frame (see above). An empty function removes it.
    void setProcedural(ProceduralFunction onProcedural) { this->onProcedural = onProcedural; }

private:
    bool resolveRenderer();
    void startRequest(const RigData* pData);
    bool advance(Playback& playback, float fDuration, float fDelta);
    void fadeOutOnlyPrevious(RigPose& pose, const RigData& data, const RigAnimationData& old, const RigAnimationData& now, float fWeight);
};
