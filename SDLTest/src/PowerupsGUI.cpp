#include "PowerupsGUI.h"
#include "GameObjectManager.h"
#include "GemManager.h"
#include "InventoryManager.h"
#include "StoreManager.h"
#include "ButtonInput.h"
#include "Sprite.h"
#include "SpriteRenderer.h"
#include "Text.h"
#include "GUIUtils.h"
#include "Settings.h"
#include <algorithm>

// how much larger the selected booster is drawn
static const float SELECTED_SCALE = 1.2f;

// how far a press on a booster can move and still count as a tap (pixels)
static const float BOOSTER_DRAG_DISTANCE = 40.0f;

PowerupsGUI::PowerupsGUI(std::string strName) : AGameObject(strName)
{
    this->pDim = NULL;
    this->nSelected = -1;
}

// the sprites and texts belong to the GameObjectManager, there is nothing to free here
PowerupsGUI::~PowerupsGUI()
{

}

void PowerupsGUI::initialize()
{
    this->createDim();

    this->createSlot(0, "Bomb_Powerup", GemType::BOMB, "Small_Bomb", 0.4f);
    this->createSlot(1, "Vert_Powerup", GemType::COL_CLEAR, "Eliminate_Vert", 0.4f);
    this->createSlot(2, "Hori_Powerup", GemType::ROW_CLEAR, "Eliminate_Hori", 0.4f);
    this->createSlot(3, "Color_Powerup", GemType::COLOR_CLEAR, "Color_Target", 0.35f);
}

void PowerupsGUI::update(float fDeltaTime)
{
    AGameObject::update(fDeltaTime);

    // nothing stays selected under the shop or once the level is over
    AGameObject* pEndScreen = GameObjectManager::getInstance()->findObjectByName("EndScreen");
    const bool bClosed = StoreManager::getInstance()->isShopOpen() || (pEndScreen != NULL && pEndScreen->getEnabled());
    if (bClosed) this->select(-1);

    for (int i = 0; i < (int)this->vecSlots.size(); i++)
    {
        Slot& slot = this->vecSlots[i];
        if (!slot.pInput->getClicked()) continue;

        slot.pInput->setClicked(false);
        if (bClosed || GemManager::getInstance()->isBusy()) continue;

        // a tap on the selected booster cancels it, an empty one cannot be picked
        if (this->nSelected == i) this->select(-1);
        else if (InventoryManager::getInstance()->getItemCount(slot.strID) > 0) this->select(i);
    }
}

bool PowerupsGUI::getSelectedPower(GemType& EPower) const
{
    if (this->nSelected < 0) return false;

    EPower = this->vecSlots[this->nSelected].EPower;
    return true;
}

void PowerupsGUI::consumeSelected()
{
    if (this->nSelected < 0) return;

    Slot& slot = this->vecSlots[this->nSelected];
    InventoryManager::getInstance()->removeItem(slot.strID);
    slot.pCount->modifyText(std::to_string(InventoryManager::getInstance()->getItemCount(slot.strID)));
    this->select(-1);
}

// a dark sheet over the background, it goes right under the board so everything after that stays bright
void PowerupsGUI::createDim()
{
    Sprite* pSheet = new Sprite("Powerup_Dim", "UI_Panel", Vector2D(0, 0), Vector2D(12, 24), 0.0f, false);
    pSheet->setIsScreenObject(true);
    GUIUtils::setGUIMidCenter(pSheet, Vector2D(0, 0));
    GameObjectManager::getInstance()->addObject(pSheet);

    SpriteRenderer* pRenderer = (SpriteRenderer*)pSheet->findComponentByName("SpriteRenderer");
    pRenderer->setNineSlice(true, 42);
    pRenderer->setColor({ 0, 0, 0, 150 });
    pSheet->setEnabled(false);
    this->pDim = pSheet;

    // the list is in draw order, the sheet moves from the end to just before the board's picture
    std::vector<AGameObject*>& vecObjects = GameObjectManager::getInstance()->getAllObjects();
    AGameObject* pBoardPicture = GameObjectManager::getInstance()->findObjectByName("Level_Container");
    auto itBoard = std::find(vecObjects.begin(), vecObjects.end(), pBoardPicture);
    auto itSheet = std::find(vecObjects.begin(), vecObjects.end(), this->pDim);
    if (itBoard != vecObjects.end() && itSheet != vecObjects.end() && itBoard < itSheet)
        std::rotate(itBoard, itSheet, itSheet + 1);
}

void PowerupsGUI::createSlot(int nIndex, const std::string& strID, GemType EPower, const std::string& strTextureKey, float fIconScale)
{
    const Vector2D vecPos(80.0f + (nIndex * 130.0f), -70.0f);
    const Vector2D iconOffset(-6, -2);
    const Vector2D badgeOffset(40, 35);

    Sprite* pBase = new Sprite("Booster_" + std::to_string(nIndex), "UI_Booster", Vector2D(0, 0), Vector2D(0.7f), 0.0f, false);
    GUIUtils::setGUIBotLeft(pBase, vecPos);
    GameObjectManager::getInstance()->addObject(pBase);

    ButtonInput* pInput = new ButtonInput((SpriteRenderer*)pBase->findComponentByName("SpriteRenderer"));
    pBase->attachComponent(pInput);
    pInput->setSwipeDistance(BOOSTER_DRAG_DISTANCE);

    Sprite* pIcon = new Sprite(strID, strTextureKey, Vector2D(0, 0), Vector2D(fIconScale), 0.0f, false);
    GUIUtils::setGUIBotLeft(pIcon, vecPos + iconOffset);
    GameObjectManager::getInstance()->addObject(pIcon);

    // the count badge, over the red circle of the slot; the store finds it by this name
    Text* pCount = new Text(strID + "_Count", "CurseCasual.ttf", 25);
    pCount->setMessage(std::to_string(InventoryManager::getInstance()->getItemCount(strID)));
    pCount->setColor(colorWhite);
    pCount->setIsScreenObject(true);
    GUIUtils::setGUIBotLeft(pCount, vecPos + badgeOffset);
    GameObjectManager::getInstance()->addObject(pCount);

    this->vecSlots.push_back({ strID, EPower, pBase, pIcon, pCount, pInput });
}

// selects one booster, -1 for none
void PowerupsGUI::select(int nIndex)
{
    if (this->nSelected == nIndex) return;

    if (this->nSelected >= 0) this->applyScale(this->nSelected, 1.0f / SELECTED_SCALE);
    this->nSelected = nIndex;
    this->pDim->setEnabled(nIndex >= 0);

    if (nIndex >= 0)
    {
        this->applyScale(nIndex, SELECTED_SCALE);
        // a gem that was tapped first is forgotten
        GemManager::getInstance()->clearSelection();
    }
}

// scales a slot about its centre, so the icon and the badge move out with it
void PowerupsGUI::applyScale(int nIndex, float fScale)
{
    Slot& slot = this->vecSlots[nIndex];
    const Vector2D vecCentre = slot.pBase->getPos();

    AGameObject* arrParts[3] = { slot.pBase, slot.pIcon, slot.pCount };
    for (AGameObject* pPart : arrParts)
    {
        pPart->setPos(vecCentre + (pPart->getPos() - vecCentre) * fScale);
        pPart->setScale(pPart->getScale() * fScale);
    }
}
