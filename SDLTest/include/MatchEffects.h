#pragma once
#include "AComponent.h"
#include "Gem.h"
#include "Vector2D.h"
#include <vector>

class BubblePop;

// a gem that left the board and where it was on screen
struct PopTarget
{
    Gem* gem;
    Vector2D vecPos;
};

// the bubbles and sounds of gems leaving the board, it knows nothing about the board itself
class MatchEffects : public AComponent
{
private:
    std::vector<BubblePop*> vecBubbles;   // made once and reused

public:
    MatchEffects();

    // Inherited via AComponent
    void perform() override;

    // call before the gems are deleted, fDefaultSize is used when a gem has no texture
    void showPops(const std::vector<PopTarget>& vecTargets, float fDefaultSize);
    void playRemovalSounds(int nCrateBreaks, bool bBomb);

private:
    void createBubblePool();
    float getGemSize(Gem* pGem, float fDefaultSize);
};
