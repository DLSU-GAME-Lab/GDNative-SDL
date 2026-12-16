#include "StoreItem.h"
#include "Sprite.h"
#include "SpriteRenderer.h"
#include "Text.h"
#include "GUIButton.h"
#include "GUIToggle.h"
#include "BuyButtonState.h"
#include "Settings.h"

StoreItem::StoreItem(std::string strName, std::string strLabel, int nPrice, Vector2D vecPos, std::string strSpriteName, float fIconScale) :AGameObject(strName)
{
	this->strLabel = strLabel;
	this->fIconScale = fIconScale;
	this->nPrice = nPrice;
	this->vecPos = vecPos;
	this->strSpriteName = strSpriteName;
}

StoreItem::~StoreItem()
{

}

void StoreItem::initialize()
{
	Sprite* pItemBackground = new Sprite("ItemBackground", "UI_Panel", Vector2D(0, 0), Vector2D(1, 1), 0.0f, false);
	this->attachChild(pItemBackground);
	SpriteRenderer* pRenderer = (SpriteRenderer*)pItemBackground->findComponentByName("SpriteRenderer");
	pRenderer->setNineSlice(true, 42);
	pItemBackground->setPos(this->vecPos);
	pItemBackground->setScale(Vector2D(3.5f, 1));
	Sprite* pItemSprite = new Sprite("ItemIcon", this->strSpriteName, Vector2D(0, 0), Vector2D(1, 1), 0.0f, false);
	pItemBackground->attachChild(pItemSprite);
	pItemSprite->setLocalPos(Vector2D(-200, 0));
	pItemSprite->setScale(Vector2D(this->fIconScale, this->fIconScale));
	std::string strMessage;
	if (this->getName() == "Coins")
	{
		strMessage = "Coinsx100";
	}
	else
	{
		strMessage = this->getName();

	}

	Text* pNameText = new Text("NameText", "CurseCasual.ttf", 35);
	pNameText->setMessage(this->strLabel);
	pNameText->setColor(colorWhite);
	pNameText->setIsScreenObject(true);
	pItemBackground->attachChild(pNameText);
	pNameText->setLocalPos(Vector2D(-75, 0));
	pNameText->setScale(Vector2D(1, 1));

	Sprite* pCoinSprite = new Sprite("PriceIcon", "Coin", Vector2D(0, 0), Vector2D(1, 1), 0.0f, false);

	pItemBackground->attachChild(pCoinSprite);
	pCoinSprite->setLocalPos(Vector2D(35, 0));
	pCoinSprite->setScale(Vector2D(.5, .5));

	Text* pPriceText = new Text("PriceText", "CurseCasual.ttf", 25);
	pPriceText->setMessage(std::to_string(this->nPrice));
	pPriceText->setColor(colorWhite);
	pPriceText->setPivot(Vector2D(1.0f, 0.5f));
	pPriceText->setIsScreenObject(true);
	pItemBackground->attachChild(pPriceText);
	pPriceText->setLocalPos(Vector2D(95, 0));
	pPriceText->setScale(Vector2D(1, 1));
	GUIButton* pBuyButton = new GUIButton(this->getName(), "Blue_Button");
	GUIToggle* pBuyToggle = new GUIToggle(EventKey::SHOP_PURCHASE);
	pBuyButton->attachComponent(pBuyToggle);
	pBuyButton->attachComponent(new BuyButtonState(this->nPrice));
	pItemBackground->attachChild(pBuyButton);
	pBuyButton->setLocalPos(Vector2D(180, 0));
	pBuyButton->setScale(Vector2D(.5, .5));

	Text* pBuyText = new Text("BuyText", "CurseCasual.ttf", 35);
	pBuyText->setMessage("Buy");
	pBuyText->setIsScreenObject(true);
	pBuyButton->attachChild(pBuyText);
	pBuyText->setLocalPos(Vector2D(0, 0));
	pBuyText->setScale(Vector2D(1, 1));

}