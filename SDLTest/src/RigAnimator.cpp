// ---------------------------------------------------------------------------
// Responsibilities: advance the playing animation(s), build the pose of the frame and call the procedural
// function. The tracks themselves are evaluated by RigPose::applyAnimation.
// ---------------------------------------------------------------------------

#include "RigAnimator.h"
#include "RigRenderer.h"
#include "AGameObject.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>

RigAnimator::RigAnimator()
    : AAnimator("RigAnimator"), pRenderer(nullptr), bHasRequest(false), ERequestedType(AnimationType::LOOP),
    fRequestedFade(0.0f), fFadeElapsed(0.0f), fFadeDuration(0.0f), fSpeed(1.0f)
{
    this->EType = AnimationType::LOOP;
    this->bIsPlaying = false;
    this->bIsReverse = false;
}

void RigAnimator::play(const std::string& strName, AnimationType EType)
{
    this->crossfadeTo(strName, 0.0f, EType);
}

void RigAnimator::crossfadeTo(const std::string& strName, float fSeconds, AnimationType EType)
{
    this->bHasRequest = true;
    this->strRequested = strName;
    this->ERequestedType = EType;
    this->fRequestedFade = fSeconds > 0.0f ? fSeconds : 0.0f;
}

void RigAnimator::stop()
{
    this->bHasRequest = false;
    this->current = Playback();
    this->previous = Playback();
    this->bIsPlaying = false;
}

void RigAnimator::setTime(float fTime)
{
    if (this->current.nIndex < 0) return;
    this->current.fTime = std::max(0.0f, std::min(fTime, this->getDuration()));
}

float RigAnimator::getDuration() const
{
    if (this->current.nIndex < 0 || !this->pRenderer || !this->pRenderer->getData()) return 0.0f;
    return this->pRenderer->getData()->vecAnimation[this->current.nIndex].fDuration;
}

std::string RigAnimator::getCurrentName() const
{
    if (this->current.nIndex < 0 || !this->pRenderer || !this->pRenderer->getData()) return std::string();
    return this->pRenderer->getData()->vecAnimation[this->current.nIndex].strName;
}

// the RigRenderer that was attached to the same object
bool RigAnimator::resolveRenderer()
{
    if (this->pRenderer) return true;

    AGameObject* pOwner = this->getOwner();
    if (!pOwner) return false;

    this->pRenderer = static_cast<RigRenderer*>(pOwner->findComponentByName("RigRenderer"));
    return this->pRenderer != nullptr;
}

// startRequest: the rig is loaded, so the name can be looked up
void RigAnimator::startRequest(const RigData* pData)
{
    this->bHasRequest = false;

    const int nIndex = pData->findAnimation(this->strRequested);
    if (nIndex < 0)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[RigAnimator] rig '%s' has no animation '%s'",
            this->pRenderer->getRigKey().c_str(), this->strRequested.c_str());
        return;
    }

    if (this->fRequestedFade > 0.0f && this->current.nIndex >= 0)
    {
        this->previous = this->current;
        this->fFadeElapsed = 0.0f;
        this->fFadeDuration = this->fRequestedFade;
    }
    else
    {
        this->previous = Playback();
    }

    this->current = Playback();
    this->current.nIndex = nIndex;
    this->current.EType = this->ERequestedType;
    this->EType = this->ERequestedType;
    this->bIsPlaying = true;
}

// advance: moves one playback by fDelta seconds. True when it reached its end during this call (ONCE, YOYO_ONCE).
bool RigAnimator::advance(Playback& playback, float fDuration, float fDelta)
{
    if (playback.nIndex < 0 || playback.bFinished) return false;

    const bool bOnce = playback.EType == AnimationType::ONCE || playback.EType == AnimationType::YOYO_ONCE;
    if (fDuration <= 0.0f)
    {
        playback.fTime = 0.0f;
        playback.bFinished = bOnce;
        return bOnce;
    }

    playback.fTime += playback.bReverse ? -fDelta : fDelta;

    switch (playback.EType)
    {
    case AnimationType::ONCE:
        if (playback.fTime >= fDuration)
        {
            playback.fTime = fDuration;
            playback.bFinished = true;
            return true;
        }
        break;

    case AnimationType::LOOP:
        playback.fTime = std::fmod(playback.fTime, fDuration);
        break;

    case AnimationType::YOYO:
    case AnimationType::YOYO_ONCE:
        // a long frame can turn more than once: reflect until the time is inside again
        for (int i = 0; i < 8; i++)
        {
            if (!playback.bReverse && playback.fTime >= fDuration)
            {
                playback.fTime = fDuration - (playback.fTime - fDuration);
                playback.bReverse = true;
            }
            else if (playback.bReverse && playback.fTime <= 0.0f)
            {
                if (playback.EType == AnimationType::YOYO_ONCE)
                {
                    playback.fTime = 0.0f;
                    playback.bFinished = true;
                    return true;
                }
                playback.fTime = -playback.fTime;
                playback.bReverse = false;
            }
            else
            {
                break;
            }
        }
        playback.fTime = std::max(0.0f, std::min(playback.fTime, fDuration));
        break;

    default:
        break;
    }

    return false;
}

// fadeOutOnlyPrevious: a bone that only the old animation moves goes back to its setup pose while the fade runs, so it does not
// jump when the old animation is dropped. O(T log K)
void RigAnimator::fadeOutOnlyPrevious(RigPose& pose, const RigData& data, const RigAnimationData& old, const RigAnimationData& now, float fWeight)
{
    for (const RigTrack& track : old.vecTrack)
    {
        if (track.nBone < 0 || track.nBone >= pose.getBoneCount()) continue;
        if (now.findTrack(track.nBone, track.EChannel)) continue;

        const RigBoneData& setup = data.vecBone[track.nBone];
        RigBoneLocal& local = pose.getLocal(track.nBone);

        switch (track.EChannel)
        {
        case RigChannel::ROTATE:
            local.fRotation = RigPose::blendAngle(local.fRotation, setup.fRotation, fWeight);
            break;

        case RigChannel::TRANSLATE:
            local.pos.x += (setup.pos.x - local.pos.x) * fWeight;
            local.pos.y += (setup.pos.y - local.pos.y) * fWeight;
            break;

        case RigChannel::SCALE:
            local.scale.x += (setup.scale.x - local.scale.x) * fWeight;
            local.scale.y += (setup.scale.y - local.scale.y) * fWeight;
            break;

        default:
            break;
        }
    }
}

// perform: once per frame, from GameObjectManager::update
void RigAnimator::perform()
{
    if (!this->resolveRenderer()) return;

    RigPose* pPose = this->pRenderer->getPose();
    if (!pPose) return;   // the rig is still loading
    const RigData* pData = pPose->getData();

    if (this->bHasRequest) this->startRequest(pData);

    // ---- time
    bool bFinishedNow = false;
    const float fDelta = this->bIsPlaying ? this->fDeltaTime * this->fSpeed : 0.0f;

    if (this->current.nIndex >= 0)
    {
        bFinishedNow = this->advance(this->current, pData->vecAnimation[this->current.nIndex].fDuration, fDelta);
        if (bFinishedNow) this->bIsPlaying = false;
    }

    if (this->previous.nIndex >= 0)
    {
        this->advance(this->previous, pData->vecAnimation[this->previous.nIndex].fDuration, fDelta);
        this->fFadeElapsed += this->fDeltaTime;
        if (this->fFadeElapsed >= this->fFadeDuration) this->previous = Playback();
    }

    // ---- the pose of this frame: setup, then the old animation, then the new one blended over it
    pPose->setToSetup();

    if (this->previous.nIndex >= 0)
    {
        pPose->applyAnimation(pData->vecAnimation[this->previous.nIndex], this->previous.fTime, 1.0f);
    }

    if (this->current.nIndex >= 0)
    {
        const RigAnimationData& now = pData->vecAnimation[this->current.nIndex];

        if (this->previous.nIndex >= 0)
        {
            const float fWeight = std::min(1.0f, this->fFadeElapsed / this->fFadeDuration);
            pPose->applyAnimation(now, this->current.fTime, fWeight);
            this->fadeOutOnlyPrevious(*pPose, *pData, pData->vecAnimation[this->previous.nIndex], now, fWeight);
        }
        else
        {
            pPose->applyAnimation(now, this->current.fTime, 1.0f);
        }
    }

    // ---- procedural code, in rig space (the owner's transform is the renderer's business)
    if (this->onProcedural)
    {
        const RigMatrix root = pPose->getRootMatrix();
        pPose->setRootMatrix(RigMatrix());
        this->onProcedural(*pPose, this->fDeltaTime);
        pPose->setRootMatrix(root);
    }

    // ---- listeners last, so one that starts the next animation sees a finished frame
    if (bFinishedNow)
    {
        const std::vector<IAnimatorListener*> vecCopy = this->vecListener;
        for (IAnimatorListener* pListener : vecCopy)
        {
            if (pListener) pListener->onAnimationFinished();
        }
    }
}
