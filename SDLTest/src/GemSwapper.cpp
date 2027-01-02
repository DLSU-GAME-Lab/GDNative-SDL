#include "GemSwapper.h"
#include "GemManager.h"

GemSwapper::GemSwapper(SwipeInput* pInput) : AComponent("GemSwapper", ComponentType::SCRIPT)
{
	this->pInput = pInput;
}

GemSwapper::~GemSwapper()
{

}

void GemSwapper::onAttach()
{

}

void GemSwapper::perform()
{
	Gem* pGem = (Gem*)this->pOwner;

	// while a booster is selected, touching a gem uses it right away
	if (pInput->consumePress() && GemManager::getInstance()->applyBooster(pGem))
	{
		pInput->cancel();
		return;
	}

	Vector2D vecSwipe;
	if (pInput->consumeSwipe(vecSwipe))
	{
		// a swipe swaps the gem with its neighbour in that direction
		GemManager::getInstance()->swipeGem(pGem, (int)vecSwipe.y, (int)vecSwipe.x);
	}
}
