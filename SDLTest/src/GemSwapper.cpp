#include "GemSwapper.h"
#include "GemManager.h"

GemSwapper::GemSwapper(ButtonInput* pInput) : AComponent("GemSwapper", ComponentType::SCRIPT)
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
	Vector2D vecSwipe;
	if (pInput->consumeSwipe(vecSwipe))
	{
		// a swipe swaps the gem with its neighbour in that direction, it is not a tap
		pInput->setClicked(false);
		GemManager::getInstance()->swipeGem((Gem*)this->pOwner, (int)vecSwipe.y, (int)vecSwipe.x);
		return;
	}

	if (pInput->getClicked())
	{
		pInput->setClicked(false);
		GemManager::getInstance()->setSelected((Gem*)this->pOwner);
	}
}
