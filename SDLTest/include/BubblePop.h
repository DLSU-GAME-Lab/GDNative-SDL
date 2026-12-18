#pragma once
#include "AComponent.h"
#include "Vector2D.h"
#include "SpriteRenderer.h"

// one bubble of the match animation: it grows in where a gem was, floats up and pops
class BubblePop : public AComponent
{
private:
    SpriteRenderer* pRenderer;
    Vector2D vecStart;
    float fDiameter;
    float fRise;
    float fBaseScale;
    float fDelay;
    Uint64 nStartTicks;
    bool bPlaying;

public:
    BubblePop();
    ~BubblePop();

    // Inherited via AComponent
    void perform() override;

    // fDiameter and fRise (how far it floats up) are in pixels, fDelay (seconds) holds the bubble
    // back so the bubbles of one gem do not all appear together
    void play(Vector2D vecPos, float fDiameter, float fDelay, float fRise);
    bool isPlaying() const;

private:
    void apply(float fProgress);
};
