#include "BuyButtonState.h"
#include "AGameObject.h"
#include "SpriteRenderer.h"
#include "StoreManager.h"
#include "Text.h"

BuyButtonState::BuyButtonState(int nPrice) : AComponent("BuyButtonState", ComponentType::SCRIPT)
{
	this->nPrice = nPrice;
	this->nState = -1;
}

BuyButtonState::~BuyButtonState()
{

}

// swap to the grey button while the item is unaffordable, StoreManager rejects the purchase itself
// nState is -1 until the first frame, then 0 (unaffordable) or 1 (affordable), so the texture only changes with it
void BuyButtonState::perform()
{
	const int nNewState = (StoreManager::getInstance()->getCoins() >= this->nPrice) ? 1 : 0;
	if (nNewState == this->nState) return;

	SpriteRenderer* pRenderer = (SpriteRenderer*)this->pOwner->findComponentByName("SpriteRenderer");
	if (pRenderer == NULL) return;
	this->nState = nNewState;

	pRenderer->setTextureKey(nNewState == 1 ? "Blue_Button" : "Gray_Button");

	Text* pText = (Text*)this->pOwner->findChildByName("BuyText");
	if (pText != NULL) pText->setColor(nNewState == 1 ? SDL_Color{ 255, 255, 255, 255 } : SDL_Color{ 235, 235, 240, 255 });
}
