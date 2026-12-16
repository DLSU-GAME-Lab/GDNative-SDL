#include "StoreGUI.h"
#include "GameObjectManager.h"
#include "Sprite.h"
#include "GUIUtils.h"
#include "EventBroadcaster.h"
#include "GUIButton.h"
#include "GUIToggle.h"
#include "StoreItem.h"
#include "StoreManager.h"
#include "SpriteRenderer.h"
#include "Settings.h"

StoreGUI::StoreGUI(std::string strName) :AGameObject(strName)
{
	this->bEnabled = true;
	this->EKey = EventKey::SHOP_TOGGLE;
	this->bListenerEnabled = true;
}

StoreGUI::~StoreGUI()
{
	if (EventBroadcaster::getInstance()) EventBroadcaster::getInstance()->unregisterListener(this);
}

void StoreGUI::initialize()
{
	// dims the game behind the popup, oversized so the panel corners stay off screen
	Sprite* pDim = new Sprite("Store_Dim", "UI_Panel", Vector2D(0, 0), Vector2D(12, 24), 0.0f, false);
	pDim->setIsScreenObject(true);
	GUIUtils::setGUIMidCenter(pDim, Vector2D(0, 0));
	this->attachChild(pDim);
	SpriteRenderer* pDimRenderer = (SpriteRenderer*)pDim->findComponentByName("SpriteRenderer");
	pDimRenderer->setNineSlice(true, 42);
	pDimRenderer->setColor({ 0, 0, 0, 150 });

	Sprite* pStoreContainer = new Sprite("Store_Container", "UI_Container", Vector2D(0, 0), Vector2D(1, 1), 0.0f, false);
	pStoreContainer->setIsScreenObject(true);
	GUIUtils::setGUIMidCenter(pStoreContainer, Vector2D(-20));
	this->attachChild(pStoreContainer);
	SpriteRenderer* pRenderer = (SpriteRenderer*)pStoreContainer->findComponentByName("SpriteRenderer");
	pRenderer->setNineSlice(true, 42);
	pStoreContainer->setPos(Vector2D(304, 590));
	pStoreContainer->setLocalScale(Vector2D(3, 6));

	GUIButton* pCloseButton = new GUIButton("CloseButton", "Blue_Button");
	GUIToggle* pShopCloseToggle = new GUIToggle(EventKey::SHOP_TOGGLE);
	pCloseButton->attachComponent(pShopCloseToggle);
	pStoreContainer->attachChild(pCloseButton);
	pCloseButton->setPos(Vector2D(304, 945));
	pCloseButton->setScale(Vector2D(1.2f, .65f));

	Text* pExitText = new Text("ExitText", "CurseCasual.ttf", 45);
	pExitText->setMessage("Exit");
	pExitText->setColor(colorWhite);
	pExitText->setIsScreenObject(true);
	pCloseButton->attachChild(pExitText);
	pExitText->setLocalPos(Vector2D(0, 0));
	pExitText->setScale(Vector2D(1, 1));

	// drop shadow, attached first so it is drawn behind the title
	Text* pShadowText = new Text("Store Title Shadow", "CurseCasual.ttf", 75, 0, false);
	pShadowText->setMessage("Shop");
	pShadowText->setColor({ 60, 50, 110, 255 });
	pShadowText->setIsScreenObject(true);
	pStoreContainer->attachChild(pShadowText);
	pShadowText->setLocalPos(Vector2D(0, -385));
	pShadowText->setScale(Vector2D(1, 1));

	Text* pTitleText = new Text("Store Title", "CurseCasual.ttf", 75, 0, false);
	pTitleText->setMessage("Shop");
	pTitleText->setColor(colorWhite);
	pTitleText->setIsScreenObject(true);
	pStoreContainer->attachChild(pTitleText);
	pTitleText->setLocalPos(Vector2D(0, -390));
	pTitleText->setScale(Vector2D(1, 1));

	// item ID, label, price, icon texture key
	struct ShopEntry
	{
		std::string strID;
		std::string strLabel;
		int nPrice;
		std::string strTextureKey;
		float fIconScale;
	};

	// Life still uses the "Coin" placeholder until there is a heart texture
	const ShopEntry arrEntries[] =
	{
		{ "Coins", "Coin x100", 0, "Coin", .75f },
		{ "Life", "Life", 50, "Heart", .5f },
		{ "Bomb_Powerup", "Bomb", 20, "Small_Bomb", .4f },
		{ "Vert_Powerup", "Bomb", 30, "Eliminate_Vert", .4f },
		{ "Hori_Powerup", "Bomb", 30, "Eliminate_Hori", .4f },
		{ "Color_Powerup", "Color", 150, "Color_Target", .35f }
	};

	// rows are stacked downwards, 108 px apart
	float fRowY = 300.0f;
	for (const ShopEntry& entry : arrEntries)
	{
		StoreManager::getInstance()->addStoreItem(entry.strID, entry.nPrice, entry.strTextureKey);
		StoreItem* pItem = new StoreItem(entry.strID, entry.strLabel, entry.nPrice, Vector2D(304, fRowY), entry.strTextureKey, entry.fIconScale);
		pStoreContainer->attachChild(pItem);
		fRowY += 108.0f;
	}

	StoreManager::getInstance()->setShopOpen(false);
	EventBroadcaster::getInstance()->registerListener(this);

}

void StoreGUI::onEventTrigger(std::unordered_map<std::string, void*> mapParameter)
{
	std::string name = *static_cast<std::string*>(mapParameter["Sender"]);

	if (this->getEnabled() && name == "CloseButton")
	{
		this->setEnabled(false);
		StoreManager::getInstance()->setShopOpen(false);
		EventBroadcaster::getInstance()->enableAllListeners();

	}
	else
	{
		this->setEnabled(true);
		StoreManager::getInstance()->setShopOpen(true);
		EventBroadcaster::getInstance()->disableOtherListenerExcept(this);
		EventBroadcaster::getInstance()->enableListener("StoreManager");

	}

}

EventKey StoreGUI::getKey()
{
	return this->EKey;
}

bool StoreGUI::isListenerEnabled()
{
	return this->bListenerEnabled;
}

void StoreGUI::setListenerEnabled(bool bListenerEnabled)
{
	this->bListenerEnabled = bListenerEnabled;
}

std::string StoreGUI::getListenerOwnerName()
{
	return this->strName;
}