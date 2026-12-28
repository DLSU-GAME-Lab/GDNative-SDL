#include "MatchEffects.h"
#include "BubblePop.h"
#include "GameObjectManager.h"
#include "AudioManager.h"
#include "Sprite.h"
#include <algorithm>
#include <cstdlib>
#include <string>

// a removed gem uses up to 5 bubbles (one big, four small); when many gems go at once they share the pool,
// so it has to be at least as large as the biggest board
static const int BUBBLES_PER_GEM = 5;
static const int BUBBLE_POOL_SIZE = BUBBLES_PER_GEM * 48;

MatchEffects::MatchEffects() : AComponent("MatchEffects", ComponentType::SCRIPT)
{
    this->createBubblePool();
}

// the bubbles run themselves, there is nothing to do every frame
void MatchEffects::perform()
{

}

// the bubbles are made once, so nothing is created or deleted while the game runs
void MatchEffects::createBubblePool()
{
    for (int i = 0; i < BUBBLE_POOL_SIZE; i++)
    {
        Sprite* pBubble = new Sprite("Match_Bubble_" + std::to_string(i), "Bubble", Vector2D(0.0f), Vector2D(1.0f));
        pBubble->setIsScreenObject(true);
        pBubble->setEnabled(false);

        BubblePop* pPop = new BubblePop();
        pBubble->attachComponent(pPop);
        GameObjectManager::getInstance()->addObject(pBubble);
        this->vecBubbles.push_back(pPop);
    }
}

// a big bubble as large as the gem takes its place, with a few small ones around it
void MatchEffects::showPops(const std::vector<PopTarget>& vecTargets, float fDefaultSize)
{
    if (vecTargets.empty()) return;

    // the first bubble is the big one; offsets, diameters and rises are fractions of the gem size, delays are seconds
    static const float arrOffsetX[BUBBLES_PER_GEM] = { 0.00f, -0.50f, 0.52f, 0.38f, -0.40f };
    static const float arrOffsetY[BUBBLES_PER_GEM] = { 0.00f, -0.30f, -0.18f, 0.46f, 0.44f };
    static const float arrDiameter[BUBBLES_PER_GEM] = { 1.00f, 0.28f, 0.22f, 0.18f, 0.24f };
    static const float arrRise[BUBBLES_PER_GEM] = { 0.12f, 0.35f, 0.40f, 0.30f, 0.38f };
    static const float arrDelay[BUBBLES_PER_GEM] = { 0.00f, 0.04f, 0.07f, 0.10f, 0.06f };

    // every gem gets at least its big bubble
    const int nPerGem = std::max(1, std::min(BUBBLES_PER_GEM, BUBBLE_POOL_SIZE / (int)vecTargets.size()));

    size_t nNext = 0;
    for (const PopTarget& target : vecTargets)
    {
        const float fGemSize = this->getGemSize(target.gem, fDefaultSize);

        int nShown = 0;
        while (nShown < nPerGem && nNext < this->vecBubbles.size())
        {
            BubblePop* pPop = this->vecBubbles[nNext++];
            if (pPop->isPlaying()) continue;

            Vector2D vecBubblePos = target.vecPos + Vector2D(arrOffsetX[nShown] * fGemSize, arrOffsetY[nShown] * fGemSize);
            pPop->play(vecBubblePos, arrDiameter[nShown] * fGemSize, arrDelay[nShown], arrRise[nShown] * fGemSize);
            ++nShown;
        }
    }
}

void MatchEffects::playRemovalSounds(int nCrateBreaks, bool bBomb)
{
    for (int i = 0; i < nCrateBreaks; i++)
        AudioManager::getInstance()->play(new AudioPlayer("Break_SFX", AudioGroupTag::SFX));

    if (bBomb)
    {
        AudioManager::getInstance()->play(new AudioPlayer("Bomb_SFX", AudioGroupTag::SFX));
    }
    else
    {
        std::string sfxName = "Match_";
        sfxName += std::to_string((rand() % 3) + 1);
        AudioManager::getInstance()->play(new AudioPlayer(sfxName, AudioGroupTag::SFX));
    }
}

// how big a gem looks on screen, in pixels
float MatchEffects::getGemSize(Gem* pGem, float fDefaultSize)
{
    SpriteRenderer* pRenderer = (SpriteRenderer*)pGem->findComponentByName("SpriteRenderer");
    float fTexWidth = 0.0f;
    float fTexHeight = 0.0f;
    if (pRenderer != NULL && pRenderer->getTexture() != NULL && SDL_GetTextureSize(pRenderer->getTexture(), &fTexWidth, &fTexHeight))
        return fTexWidth * pGem->getScale().x;

    return fDefaultSize;
}
