#include "BubblePop.h"
#include "AGameObject.h"

// how long a bubble lives (seconds)
static const float BUBBLE_DURATION = 0.5f;

BubblePop::BubblePop() : AComponent("BubblePop", ComponentType::SCRIPT)
{
    this->pRenderer = NULL;
    this->vecStart = Vector2D(0.0f);
    this->fDiameter = 0.0f;
    this->fRise = 0.0f;
    this->fBaseScale = 1.0f;
    this->fDelay = 0.0f;
    this->nStartTicks = 0;
    this->bPlaying = false;
}

BubblePop::~BubblePop()
{

}

void BubblePop::perform()
{
    if (!this->bPlaying) return;

    float fElapsed = (float)(SDL_GetTicks() - this->nStartTicks) / 1000.0f - this->fDelay;
    if (fElapsed < 0.0f) return;

    float fProgress = fElapsed / BUBBLE_DURATION;
    if (fProgress >= 1.0f)
    {
        this->bPlaying = false;
        this->pOwner->setEnabled(false);
        return;
    }

    this->apply(fProgress);
}

void BubblePop::play(Vector2D vecPos, float fDiameter, float fDelay, float fRise)
{
    this->pRenderer = (SpriteRenderer*)this->pOwner->findComponentByName("SpriteRenderer");
    if (this->pRenderer == NULL) return;

    // the size on screen is given, so the scale depends on how big the texture is
    float fTexWidth = 0.0f;
    float fTexHeight = 0.0f;
    this->fBaseScale = 1.0f;
    if (this->pRenderer->getTexture() != NULL && SDL_GetTextureSize(this->pRenderer->getTexture(), &fTexWidth, &fTexHeight) && fTexWidth > 0.0f)
        this->fBaseScale = fDiameter / fTexWidth;

    this->vecStart = vecPos;
    this->fDiameter = fDiameter;
    this->fRise = fRise;
    this->fDelay = fDelay;
    this->nStartTicks = SDL_GetTicks();
    this->bPlaying = true;

    // invisible until its delay is over
    this->pOwner->setEnabled(true);
    this->pOwner->setPos(vecPos);
    this->pRenderer->setColor(SDL_Color{ 255, 255, 255, 0 });
}

bool BubblePop::isPlaying() const
{
    return this->bPlaying;
}

// fProgress goes from 0 to 1: grows in, floats, then grows a little more while it fades (the pop)
void BubblePop::apply(float fProgress)
{
    float fScale = 1.0f;
    float fAlpha = 0.9f;

    if (fProgress < 0.25f)
    {
        float fK = fProgress / 0.25f;
        fK = 1.0f - (1.0f - fK) * (1.0f - fK);
        fScale = 0.3f + 0.7f * fK;
        fAlpha = 0.9f * fK;
    }
    else if (fProgress >= 0.7f)
    {
        float fK = (fProgress - 0.7f) / 0.3f;
        fScale = 1.0f + 0.35f * fK;
        fAlpha = 0.9f * (1.0f - fK);
    }

    float fRise = this->fRise * (1.0f - (1.0f - fProgress) * (1.0f - fProgress));
    float fFinalScale = this->fBaseScale * fScale;

    this->pOwner->setPos(Vector2D(this->vecStart.x, this->vecStart.y - fRise));
    this->pOwner->setScale(Vector2D(fFinalScale, fFinalScale));
    this->pRenderer->setColor(SDL_Color{ 255, 255, 255, (Uint8)(fAlpha * 255.0f) });
}
