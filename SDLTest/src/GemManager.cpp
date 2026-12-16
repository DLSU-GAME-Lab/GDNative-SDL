#include "GemManager.h"
#include "EmptyObject.h"
#include "GameObjectManager.h"
#include "TextureManager.h"
#include <ctime>
#include <cstdlib>
#include <algorithm>
#include <unordered_set>

#include "EventBroadcaster.h"
#include "AudioManager.h"
#include "ResourceGroup.h"
#include "ResourceStats.h"
#include "AppLifecycle.h"
#include "Settings.h"
#include "StoreManager.h"
#include "Sprite.h"
#include "Rig.h"
#include "RigAnimator.h"
#include "RigRenderer.h"
#include "RigLighting.h"

#include "GUIUtils.h"
#include "GUIButton.h"
#include "SceneSwitcher.h"
#include "TurnCounter.h"
#include "Background.h"

#include "GUIToggle.h"
#include "Text.h"

void GemManager::onAttach()
{
    for (Uint8 r = 0; r < this->nHeight; r++)
    {
        std::vector<GemData> col;
        for (Uint8 c = 0; c < this->nWidth; c++)
        {
            col.push_back({ r, c, NULL, false });
        }

        this->data.push_back(col);
    }
}

void GemManager::perform()
{

}

// What the three level scenes have in common, declared once. It is a shared group:
// while one level follows another it stays loaded (see ResourceGroup::use), and it is
// freed when a scene that does not use it is loaded.
static ResourceGroup& getResources()
{
    static ResourceGroup resources("Level_Resources");
    if (resources.getItemCount() == 0)
    {
        resources.addTexture("title_screen_pngs/Sprite_bg.png", "Level_Background");
        resources.addTexture("title_screen_pngs/Sprite_Window.png", "UI_Container");
        resources.addRig("rigs/mermaid/mermaid.rig.json", "Mermaid", true);   // true = with the normal maps and masks
        resources.addTexture("Menu/Sprite_UI_TopBar_BG_2.png", "Top_UI_Container");
        resources.addTexture("Menu/Sprite_Close.png", "Close_Button");
        resources.addTexture("Menu/Sprite_UI_setupicon.png", "Settings");
        resources.addTexture("Menu/Sprite_UI_TopBar_BG_round.png", "Level_Container_Extra");
        resources.addTexture("Menu/Sprite_UI_booster.png", "UI_Booster");
        resources.addTexture("Menu/Sprite_UI_Avatar_frame.png", "Avatar_Frame");
        resources.addTexture("Menu/Circle.png", "Circle_Mask");
        resources.addTexture("Menu/UI_Panel.png", "UI_Panel");
        resources.addTexture("Menu/Sprite_coin_icon.png", "Coin");
        resources.addTexture("Menu/Sprite_ribbon_victory.png", "Victory_Ribbon");
        resources.addTexture("Menu/Sprite_ribbon_defeat.png", "Defeat_Ribbon");
        resources.addTexture("Menu/Sprite_Button_green.png", "Green_Button");
        resources.addTexture("Menu/Sprite_Button_Blue.png", "Blue_Button");
        resources.addTexture("Menu/Sprite_Button_Gray.png", "Gray_Button");
        resources.addTexture("title_screen_pngs/Background_Objects.png", "Design_BG");
        resources.addTexture("Sprite_Bubble_Small.png", "Bubble");
        resources.addTexture("Color_Target.png", "Color_Target");
        resources.addTexture("Eliminate_Hori.png", "Eliminate_Hori");
        resources.addTexture("Eliminate_Vert.png", "Eliminate_Vert");
        resources.addTextureWithMaps("gems/mine.png", "BombS");
        resources.addTexture("Small_Bomb.png", "Small_Bomb");
        resources.addTexture("Sprite_Heart.png", "Heart");

        resources.addTexture("Square.png", "Selector");
        resources.addTextureWithMaps("gems/Sprite_YellowItem.png", "Yellow");
        resources.addTextureWithMaps("gems/Sprite_BlueItem.png", "Blue");
        resources.addTextureWithMaps("gems/Sprite_GreenItem.png", "Green");
        resources.addTextureWithMaps("gems/Sprite_PurpleItem.png", "Purple");
        resources.addTextureWithMaps("gems/Sprite_RedItem.png", "Red");
        resources.addTextureWithMaps("gems/Sprite_WhiteItem.png", "White");
        resources.addTexture("Box.png", "Crate");
        resources.addTextureWithMaps("gems/State_1.png", "State_1");
        resources.addTextureWithMaps("gems/State_2.png", "State_2");
        resources.addTextureWithMaps("gems/State_3.png", "State_3");

        resources.addAudio("sounds/SFX/Swap_SFX.wav", "Swap");
        resources.addAudio("sounds/SFX/Match_SFX_1.wav", "Match_1");
        resources.addAudio("sounds/SFX/Match_SFX_2.wav", "Match_2");
        resources.addAudio("sounds/SFX/Match_SFX_3.wav", "Match_3");
        resources.addAudio("sounds/SFX/Bomb_SFX.wav", "Bomb_SFX");
        resources.addAudio("sounds/SFX/Box_Break.wav", "Break_SFX");

        resources.addAudio("sounds/SFX/Win_SFX.wav", "Win_SFX");
        resources.addAudio("sounds/SFX/Win_Laugh.wav", "Win_Laugh");
        resources.addAudio("sounds/SFX/Lose_SFX.wav", "Lose_SFX");
        resources.addAudio("sounds/SFX/Lose_Sigh.wav", "Lose_Sigh");

        // the trackers of the first level, and the font the level scenes load by this key
        resources.addTexture("gems/SP_Gem_Red.png", "SP_Gem_Red");
        resources.addTexture("gems/SP_Gem_Blue.png", "SP_Gem_Blue");
        resources.addTexture("gems/SP_Gem_Purple.png", "SP_Gem_Purple");
        resources.addTexture("gems/SP_Gem_White.png", "SP_Gem_White");
        resources.addFont("CurseCasual.ttf", "Curse45", 45);
    }
    return resources;
}

void GemManager::loadResources()
{
    getResources().use();
}

void GemManager::unloadResources()
{
    getResources().unuse();   // stays loaded for the next level, ResourceGroup::releaseIdle frees it otherwise
}

void GemManager::loadResourcesAsync()
{
    getResources().useAsync();
}

bool GemManager::isLoadingResources()
{
    return getResources().isLoading();
}

// prefetchResources: skipped when it is switched off in Settings.h, when the process already uses more
// memory than the limit there, or while the app is in the background
void GemManager::prefetchResources()
{
    if (!enablePrefetch) return;
    if (AppLifecycle::isInBackground()) return;

    if (prefetchMaxProcessMB > 0 && ResourceStats::getProcessBytes() > (size_t)prefetchMaxProcessMB * 1024 * 1024)
    {
        SDL_Log("[GemManager] prefetch skipped: the process uses %.0f MB, the limit is %d MB",
            (double)ResourceStats::getProcessBytes() / (1024.0 * 1024.0), prefetchMaxProcessMB);
        return;
    }

    getResources().prefetchAsync();
}

void GemManager::cancelPrefetch()
{
    getResources().cancelPrefetch();
}

void GemManager::getResourcesProgress(size_t& nItems, size_t& nFinished)
{
    ResourceGroup::Progress progress = getResources().getProgress();
    nItems = progress.nItems;
    nFinished = progress.nFinished;
}

void GemManager::loadGUI()
{
    Sprite* pLowerUIContainer = new Sprite("Lower_UI_Container", "UI_Container", Vector2D(0, 0), Vector2D(10, 2), 0.0f, false);
    GUIUtils::setGUIBotCenter(pLowerUIContainer, Vector2D(-20));
    GameObjectManager::getInstance()->addObject(pLowerUIContainer);

    std::vector<Vector2D> boosterPositions;

    for (int i = 0; i < 4; i++)
    {
        Sprite* pBooster = new Sprite("Booster_" + std::to_string(i), "UI_Booster", Vector2D(0, 0), Vector2D(0.7f), 0.0f, false);
        boosterPositions.push_back(Vector2D(80 + (i * 130), -70));
        GUIUtils::setGUIBotLeft(pBooster, boosterPositions[i]);
        GameObjectManager::getInstance()->addObject(pBooster);
    }

    const Vector2D posOffset(-6, -2);
    Sprite* pBombPowerup = new Sprite("Bomb_Powerup", "Small_Bomb", Vector2D(0, 0), Vector2D(0.4f), 0.0f, false);
    GUIUtils::setGUIBotLeft(pBombPowerup, boosterPositions[0] + posOffset);
    GameObjectManager::getInstance()->addObject(pBombPowerup);

    Sprite* pVertPowerup = new Sprite("Vert_Powerup", "Eliminate_Vert", Vector2D(0, 0), Vector2D(0.4f), 0.0f, false);
    GUIUtils::setGUIBotLeft(pVertPowerup, boosterPositions[1] + posOffset);
    GameObjectManager::getInstance()->addObject(pVertPowerup);

    Sprite* pHoriPowerup = new Sprite("Hori_Powerup", "Eliminate_Hori", Vector2D(0, 0), Vector2D(0.4f), 0.0f, false);
    GUIUtils::setGUIBotLeft(pHoriPowerup, boosterPositions[2] + posOffset);
    GameObjectManager::getInstance()->addObject(pHoriPowerup);

    Sprite* pColorPowerup = new Sprite("Color_Powerup", "Color_Target", Vector2D(0, 0), Vector2D(0.35f), 0.0f, false);
    GUIUtils::setGUIBotLeft(pColorPowerup, boosterPositions[3] + posOffset);
    GameObjectManager::getInstance()->addObject(pColorPowerup);

    // booster count badges, over the red circle of each slot
    const std::string powerups[]{ "Bomb_Powerup", "Vert_Powerup", "Hori_Powerup", "Color_Powerup" };
    const Vector2D badgeOffset(40, 35);
    for (int i = 0; i < 4; i++)
    {
        Text* pCount = new Text(powerups[i] + "_Count", "CurseCasual.ttf", 25);
        pCount->setMessage(std::to_string(StoreManager::getInstance()->getItemCount(powerups[i])));
        pCount->setColor(colorWhite);
        pCount->setIsScreenObject(true);
        GUIUtils::setGUIBotLeft(pCount, boosterPositions[i] + badgeOffset);
        GameObjectManager::getInstance()->addObject(pCount);
    }

    GUIButton* pSettings = new GUIButton("Settings", "Settings");
    GUIUtils::setGUIBotRight(pSettings, Vector2D(-40, -90));
    pSettings->setScale(Vector2D(.5f, .5f));
    GUIToggle* pShopToggle = new GUIToggle(EventKey::SHOP_TOGGLE);
    pSettings->attachComponent(pShopToggle);
    GameObjectManager::getInstance()->addObject(pSettings);
    //SceneSwitcher* pTitleSwitcher = new SceneSwitcher(SceneTag::TITLE_SCENE);
    //pSettings->attachComponent(pTitleSwitcher);

    Sprite* pUpperUIContainer = new Sprite("Upper_UI_Container", "Top_UI_Container", Vector2D(0, 0), Vector2D(100, 1.25f), 0.0f, false);
    GUIUtils::setGUITopCenter(pUpperUIContainer, Vector2D(0, 40));
    GameObjectManager::getInstance()->addObject(pUpperUIContainer);

    Sprite* pUIContainerExtra = new Sprite("Level_Container_Extra", "Level_Container_Extra", Vector2D(0, 0), Vector2D(0.8f, 1), 0.0f, false);
    GUIUtils::setGUITopCenter(pUIContainerExtra, Vector2D(0, 40));
    GameObjectManager::getInstance()->addObject(pUIContainerExtra);

    Sprite* pUIAvatarFrame = new Sprite("Avatar_Frame", "Avatar_Frame", Vector2D(0.0f), Vector2D(0.7f), 0.0f, false);
    GUIUtils::setGUITopCenter(pUIAvatarFrame, Vector2D(0, 120));
    GameObjectManager::getInstance()->addObject(pUIAvatarFrame);

    Rig* pUIMermaid = new Rig("UI_Mermaid", "Mermaid", Vector2D(0.0f), Vector2D(0.56f), 0.0f);
    GUIUtils::setGUITopCenter(pUIMermaid, Vector2D(0, 228));
    GameObjectManager::getInstance()->addObject(pUIMermaid);
    pUIMermaid->getRigAnimator()->play("idle", AnimationType::LOOP);
    pUIMermaid->getRigRenderer()->setSlotVisible("tail_front", false);   // only the head and the torso fit the circle

    // the circle of the avatar frame cuts the rig: its centre is at y 120 (the frame), the rig's origin at y 228; the opening is about 190 wide
    pUIMermaid->getRigRenderer()->setCircleMask("Circle_Mask", Vector2D(0.0f, -108.0f), 188.0f);

    // the same lights as the title screen
    RigLighting lighting;
    std::string strLightingError;
    if (!RigLighting::load("rigs/mermaid/mermaid.lighting.json", lighting, &strLightingError))
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[GemManager] %s", strLightingError.c_str());
    }
    pUIMermaid->getRigRenderer()->setLighting(lighting);

    Sprite* pUIGemsPanel = new Sprite("Gems_Panel", "UI_Panel", Vector2D(0.0f), Vector2D(1.2f), 0.0f, false);
    GUIUtils::setGUITopLeft(pUIGemsPanel, Vector2D(100, 80));
    GameObjectManager::getInstance()->addObject(pUIGemsPanel);

    Sprite* pUIMovesPanel = new Sprite("Moves_Panel", "UI_Panel", Vector2D(0.0f), Vector2D(1.2f), 0.0f, false);
    GUIUtils::setGUITopRight(pUIMovesPanel, Vector2D(-100, 80));
    GameObjectManager::getInstance()->addObject(pUIMovesPanel);

    TurnCounter* pTurnCount = new TurnCounter("TurnCounter", 20, Vector2D(514, 90), Vector2D(1, 1));
    pTurnCount->setIsScreenObject(true);
    GameObjectManager::getInstance()->addObject(pTurnCount);

}

// user selected a gem; handle selection, swapping, checking, and chain reactions
void GemManager::setSelected(Gem* pGem)
{
    // no gem input while the shop is open
    if (StoreManager::getInstance()->isShopOpen()) return;

    if (this->bAnimating || (int)pGem->getType() > (int)GemType::BOMB) return;

    if (this->pSelected[0] == NULL)
    {
        // first selection
        this->pSelected[0] = this->getDataFromGem(pGem);
        this->pSelector->setEnabled(true);
        this->pSelector->setLocalPos(pGem->getPos());
        return;
    }

    // second selection: avoid double-selecting same gem
    if (this->pSelected[1] == NULL && this->pSelected[0]->gem != pGem)
    {
        this->pSelected[1] = this->getDataFromGem(pGem);
        if (this->pSelected == NULL) return;

        std::cout << "selected 0: " << this->pSelected[0]->gem->getName() <<
            " selected 1: " << this->pSelected[1]->gem->getName() << "\n";

        // ensure they are adjacent (distance check)
        Vector2D pos0 = getGemDataPosition(*this->pSelected[0]);
        Vector2D pos1 = getGemDataPosition(*this->pSelected[1]);
        if ((pos0 - pos1).SqrMagnitude() <= this->fGemSize * this->fGemSize)
        {
            // perform swap (swap obj pointers and update positions)
            this->pSelected[0]->gem->setActive(true);
            this->moveGems();
            this->printGridData();
            this->bAnimating = true;
        }
        else
        {
            this->pSelected[0] = NULL;
            this->pSelected[1] = NULL;
        }
        this->pSelector->setEnabled(false);
    }
    else
    {
        // deselect if same gem clicked twice
        this->pSelected[0] = NULL;
        this->pSelector->setEnabled(false);
    }
}

// swap only the object pointers in the two selected cells and update render positions
// - do not swap entire CellData (r/c) so it remains consistent
void GemManager::moveGems()
{
    Gem* objA = this->pSelected[0]->gem;
    Gem* objB = this->pSelected[1]->gem;

    // swap object pointers in the cells
    this->pSelected[0]->gem = objB;
    this->pSelected[0]->gem->setGridPosition(this->pSelected[0]->r, this->pSelected[0]->c);
    this->pSelected[1]->gem = objA;
    this->pSelected[1]->gem->setGridPosition(this->pSelected[1]->r, this->pSelected[1]->c);

    this->setTween(*this->pSelected[0], Vector2D(0.0f));
    this->setTween(*this->pSelected[1], Vector2D(0.0f));
    AudioManager::getInstance()->play(new AudioPlayer("Swap", AudioGroupTag::SFX));
}

void GemManager::setTween(GemData gemData, Vector2D startOffset, bool bounce)
{
    Vector2D startPos = gemData.gem->getPos() + startOffset;
    Vector2D endPos = getGemDataPosition(gemData);
    TweenAnimator* pTween = gemData.gem->getTweenAnimator();
    Tween2D tweenPos = Tween2D::from(startPos.x, startPos.y)
        .to(endPos.x, endPos.y)
        .during(500);

    if (bounce) tweenPos = tweenPos.via(tweeny::easing::bounceOut);
    else tweenPos = tweenPos.via(tweeny::easing::quadraticInOut);
    pTween->setTweenPos(tweenPos);

    pTween->play();
}

// detect and remove matches horizontally and vertically
// - when a match is found this function nulls cell->obj and schedules deletion of game objects
bool GemManager::checkMatches()
{
    bool bMatched = false;
    std::unordered_map<std::string, void*> mapParameter;
    std::vector<Gem*> vecMatched;   // every gem of every run, a gem that is in two runs is listed twice

    auto matchGem = [&](Gem* pGem)
        {
            this->markForRemoval(pGem);
            vecMatched.push_back(pGem);
        };

    // horizontal scan
    for (int r = 0; r < (int)this->nHeight; ++r)
    {
        GemType runType = GemType::WHITE;
        int count = 0;

        for (int c = 0; c < (int)this->nWidth; ++c)
        {
            if (this->data[r][c].blocked || this->data[r][c].gem == NULL)
            {
                // gap or blocker; reset current run
                runType = GemType::WHITE;
                count = 0;
                continue;
            }

            GemType currentType = this->data[r][c].gem->getType();

            if (count == 0)
            {
                runType = currentType;
                count = 1;
            }
            else if (currentType == runType)
            {
                ++count;
                if (count == 3)
                {
                    // mark the three in the run (current and previous two)
                    matchGem(this->data[r][c].gem);
                    matchGem(this->data[r][c - 1].gem);
                    matchGem(this->data[r][c - 2].gem);

                    bMatched = true;
                }
                else if (count > 3)
                {
                    // longer run; add current one
                    matchGem(this->data[r][c].gem);
                }
            }
            else
            {
                // different gem type; start a new run
                runType = currentType;
                count = 1;
            }
        }
    }

    // vertical scan
    for (int c = 0; c < (int)this->nWidth; ++c)
    {
        GemType runType = GemType::WHITE;
        int count = 0;

        for (int r = 0; r < (int)this->nHeight; ++r)
        {
            if (this->data[r][c].blocked ||
                this->data[r][c].gem == NULL ||
                (int)this->data[r][c].gem->getType() > (int)GemType::PURPLE)
            {
                // reset on gap or blocked cell
                runType = GemType::WHITE;
                count = 0;
                continue;
            }

            GemType currentType = this->data[r][c].gem->getType();

            if (count == 0)
            {
                runType = currentType;
                count = 1;
            }
            else if (currentType == runType)
            {
                ++count;
                if (count == 3)
                {
                    // mark the three in the run (current and previous two)
                    matchGem(this->data[r][c].gem);
                    matchGem(this->data[r - 1][c].gem);
                    matchGem(this->data[r - 2][c].gem);

                    bMatched = true;
                }
                else if (count > 3)
                {
                    // longer run; add current one
                    matchGem(this->data[r][c].gem);
                }
            }
            else
            {
                runType = currentType;
                count = 1;
            }
        }
    }

    // one event per colour with the number of different gems matched, so a run of 5 counts as 5
    std::unordered_set<Gem*> setCounted;
    std::unordered_map<GemType, int> mapCount;
    for (Gem* pGem : vecMatched)
    {
        if ((int)pGem->getType() > (int)GemType::PURPLE) continue;
        if (setCounted.insert(pGem).second) ++mapCount[pGem->getType()];
    }

    for (auto& entry : mapCount)
    {
        GemType EType = entry.first;
        int nRemoved = entry.second;
        mapParameter["GemType"] = static_cast<void*>(&EType);
        mapParameter["RemovedNumber"] = static_cast<void*>(&nRemoved);
        EventBroadcaster::getInstance()->broadcast(EventKey::COLOR_MATCH, mapParameter);
    }

    std::cout << "Checked for matches." << "\n";
    return bMatched;
}

bool GemManager::checkBombs()
{
    std::vector<Gem*> adjGems;
    for (int i = 0; i < 2; i++)
    {
        if (pSelected[i]->gem->getType() == GemType::BOMB)
        {
            this->markForRemoval(pSelected[i]->gem);
            adjGems = this->getAdjacentGems(*pSelected[i]);
            for (auto pGem : adjGems)
            {
                if (pGem == NULL)
                    continue;

                this->markForRemoval(pGem);
            }
            return true;
        }
    }
    return false;
}

void GemManager::markForRemoval(Gem* pGem)
{
    if (std::find(this->toRemove.begin(), this->toRemove.end(), pGem) != this->toRemove.end())
        return;

    this->toRemove.push_back(pGem);
}

// gravity: drop gems down but never through blocked cells
void GemManager::cascadeDown()
{

    //// iterate top-to-bottom so gems fall into lowest available cells first
 //   for (int r = 0; r < this->data.size() - 1; r++)
 //   {
 //       for (int c = 0; c < this->data[r].size(); c++)
 //       {
 //           if (this->data[r][c].blocked ||
 //               this->data[r][c].gem == NULL ||
 //               (int)this->data[r][c].gem->getType() > (int)GemType::BOMB)
 //               continue;

 //           int indexBelow = r + 1;
 //           int cOffset = c;

 //           if (this->data[indexBelow][cOffset].blocked ||
 //               this->data[indexBelow][cOffset].gem != NULL)
 //           {
 //               bool leftBlocked = cOffset > 0 &&
 //                   (this->data[indexBelow][cOffset - 1].blocked ||
 //                   this->data[indexBelow][cOffset - 1].gem != NULL);

 //               bool rightBlocked = cOffset < this->data[r].size() - 1 &&
 //                   (this->data[indexBelow][cOffset + 1].blocked ||
 //                   this->data[indexBelow][cOffset + 1].gem != NULL);

 //               if (!leftBlocked && !rightBlocked)
 //               {
    //				cOffset += bool(rand() % 2) ? -1 : 1;
 //               }
 //               else if (!leftBlocked) cOffset -= 1;
 //               else if (!rightBlocked) cOffset += 1;
 //               else continue; // both sides blocked; cannot move
 //           }

    //		if (cOffset < 0 || cOffset >= this->data[r].size()) continue;
 //           // move object pointer up and update its world position
 //           this->data[indexBelow][cOffset].gem = this->data[r][c].gem;
 //           this->setTween(this->data[r][c], Vector2D(0.0f), true);
 //           this->data[r][c].gem = NULL;
 //       }
 //   }

    // iterate bottom-to-top so we move lower empty cells first
    for (int r = (int)this->data.size() - 1; r >= 0; --r)
    {
        for (int c = (int)this->data[r].size() - 1; c >= 0; --c)
        {
            if (this->data[r][c].blocked) continue;

            if (this->data[r][c].gem == NULL)
            {
                int indexAbove = r - 1;
                // search upwards for first available gem, stop if a blocked cell is encountered
                while (indexAbove >= 0)
                {
                    if (this->data[indexAbove][c].blocked)
                    {
                        indexAbove = -1;
                        break;
                    }
                    if (this->data[indexAbove][c].gem != NULL)
                    {
                        if ((int)this->data[indexAbove][c].gem->getType() >= (int)GemType::CRATE_0)
                            indexAbove = -1;

                        break;
                    }
                    --indexAbove;
                }

                if (indexAbove >= 0)
                {
                    // move object pointer down and update its world position
                    this->data[r][c].gem = this->data[indexAbove][c].gem;
                    this->data[r][c].gem->setGridPosition(r, c);
                    this->setTween(this->data[r][c], Vector2D(0.0f), true);
                    this->data[indexAbove][c].gem = NULL;
                }
            }
        }
    }
}

void GemManager::printGridData()
{
    std::cout << "\n  ";
    for (Uint8 c = 0; c < this->nWidth; c++) std::cout << "--- ";
    std::cout << "\n";
    for (Uint8 r = 0; r < this->data.size(); r++)
    {
        std::cout << " |";
        for (Uint8 c = 0; c < this->data[r].size(); c++)
        {
            if (this->data[r][c].blocked)
            {
                std::cout << " * |";
                continue;
            }
            else if (this->data[r][c].gem == NULL)
            {
                std::cout << "   |";
                continue;
            }

            switch (this->data[r][c].gem->getType())
            {
            case GemType::WHITE:
                std::cout << " W |";
                break;
            case GemType::RED:
                std::cout << " R |";
                break;
            case GemType::YELLOW:
                std::cout << " Y |";
                break;
            case GemType::GREEN:
                std::cout << " G |";
                break;
            case GemType::BLUE:
                std::cout << " B |";
                break;
            case GemType::PURPLE:
                std::cout << " P |";
                break;
            case GemType::BOMB:
                std::cout << " @ |";
                break;
            case GemType::CRATE_0:
                std::cout << " 0 |";
                break;
            case GemType::CRATE_1:
                std::cout << " 1 |";
                break;
            case GemType::CRATE_2:
                std::cout << " 2 |";
                break;
            }
        }
        std::cout << "\n  ";
        for (Uint8 c = 0; c < this->data[r].size(); c++) std::cout << "--- ";
        std::cout << "\n";
    }
}

std::vector<Gem*> GemManager::getAdjacentGems(const GemData gemData)
{
    std::vector<Gem*> adjGems;
    std::vector<Gem*> adjVert = this->getAdjacentVerticalGems(gemData);
    std::vector<Gem*> adjHori = this->getAdjacentHorizontalGems(gemData);

    adjGems = adjVert;
    adjGems.insert(adjGems.end(), adjHori.begin(), adjHori.end());

    return adjGems;
}

std::vector<Gem*> GemManager::getAdjacentVerticalGems(const GemData gemData)
{
    std::vector<Gem*> adjGems;
    const int r = gemData.r;
    const int c = gemData.c;

    if (c > 0)
        adjGems.push_back(data[r][c - 1].gem);

    if (c < data[r].size() - 1)
        adjGems.push_back(data[r][c + 1].gem);

    return adjGems;
}

std::vector<Gem*> GemManager::getAdjacentHorizontalGems(const GemData gemData)
{
    std::vector<Gem*> adjGems;
    const int r = gemData.r;
    const int c = gemData.c;

    if (r > 0)
        adjGems.push_back(data[r - 1][c].gem);

    if (r < data.size() - 1)
        adjGems.push_back(data[r + 1][c].gem);

    return adjGems;
}

void GemManager::placeGem(GemType EType, Uint8 r, Uint8 c)
{
    Gem* pGem = new Gem("gem_" + std::to_string(this->nGemNum), EType);
    this->nGemNum++;
    pGem->setIsScreenObject(true);
    this->data[r][c].gem = pGem;

    pGem->setPos(this->getGemDataPosition(this->data[0][c]));
    pGem->setScale(Vector2D(this->fGemScale));
    pGem->setGridPosition(r, c);
    GameObjectManager::getInstance()->addObject(pGem);

    this->setTween(this->data[r][c], Vector2D(0.0f, -this->fGemSize), true);
}

void GemManager::spawnGems()
{
    for (int r = (int)this->data.size() - 1; r >= 0; --r)
    {
        for (int c = 0; c < (int)this->data[r].size(); ++c)
        {
            if (!this->data[r][c].blocked && this->data[r][c].gem == NULL)
            {
                GemType gemType = GemType::WHITE;
                bool valid = false;

                // keep rerolling until no 3-match on spawn
                while (!valid)
                {
                    int randChance = rand() % 40;
                    if ((this->bSpawnCratesAuto ||
                        this->bSpawnBombsAuto) &&
                        randChance < 2)
                    {
                        if (this->bSpawnBombsAuto &&
                            randChance == 0)
                            gemType = GemType::BOMB;
                        else if (this->bSpawnCratesAuto &&
                            randChance == 1)
                            gemType = GemType::CRATE_2;
                    }
                    else
                        gemType = GemType(rand() % 6);

                    valid = true;

                    // check horizontal left neighbors
                    if (c >= 2 &&
                        this->data[r][c - 1].gem != NULL &&
                        this->data[r][c - 2].gem != NULL)
                    {
                        GemType t1 = this->data[r][c - 1].gem->getType();
                        GemType t2 = this->data[r][c - 2].gem->getType();
                        if (t1 == gemType && t2 == gemType) valid = false;
                    }

                    // check vertical above neighbors
                    if (r >= 2 &&
                        this->data[r - 1][c].gem != NULL &&
                        this->data[r - 2][c].gem != NULL)
                    {
                        auto t1 = this->data[r - 1][c].gem->getType();
                        auto t2 = this->data[r - 2][c].gem->getType();
                        if (t1 == gemType && t2 == gemType)
                            valid = false;
                    }
                }

                // safe to spawn gem now
                this->placeGem(gemType, r, c);
                //pause after each row
            }
        }
    }
}

void GemManager::updateBoard()
{
    const bool hasBombs = this->checkBombs();
    const bool hasMatches = this->checkMatches();
    if (hasBombs || hasMatches)
    {
        EventBroadcaster::getInstance()->broadcast(EventKey::COUNTER_SUBTRACT);
        do
        {
            for (auto pGem : toRemove)
            {
                if (pGem != NULL)
                {
                    GemData* gemData = getDataFromGem(pGem);
                    if (gemData != NULL)
                    {
                        // Checks for crates around the gems being removed
                        std::vector<Gem*> pAdjGems = this->getAdjacentGems(*gemData);
                        for (auto pAdjGem : pAdjGems)
                        {
                            if (pAdjGem != NULL)
                            {
                                int typeNum = (int)pAdjGem->getType();
                                if (typeNum > (int)GemType::CRATE_0)
                                {
                                    pAdjGem->setType(GemType(typeNum - 1));
                                    AudioManager::getInstance()->play(new AudioPlayer("Break_SFX", AudioGroupTag::SFX));
                                    std::cout << "Crate downgraded to type " << (typeNum - 1) << "\n";
                                }
                                else if (pAdjGem->getType() == GemType::CRATE_0)
                                {
                                    GemData* adjGemData = getDataFromGem(pAdjGem);
                                    adjGemData->gem = NULL;
                                    AudioManager::getInstance()->play(new AudioPlayer("Break_SFX", AudioGroupTag::SFX));
                                    GameObjectManager::getInstance()->deleteObject(pAdjGem);
                                }
                            }
                        }
                        gemData->gem = NULL;
                    }
                    GameObjectManager::getInstance()->deleteObject(pGem);
                }
            }
            toRemove.clear();

            if (hasBombs)
            {
                AudioManager::getInstance()->play(new AudioPlayer("Bomb_SFX", AudioGroupTag::SFX));
            }
            else
            {
                std::string sfxName = "Match_";
                sfxName += std::to_string((rand() % 3) + 1);
                AudioManager::getInstance()->play(new AudioPlayer(sfxName, AudioGroupTag::SFX));
            }

            this->cascadeDown();
            this->spawnGems();

        }
        while (this->checkMatches());
        AGameObject* pHolder = GameObjectManager::getInstance()->findObjectByName("EndScreen");
        GameObjectManager::getInstance()->sortObjectToEnd(pHolder);
    }
    else this->moveGems();

    // clear selection regardless
    this->pSelected[0] = NULL;
    this->pSelected[1] = NULL;
}

void GemManager::finishAnimation()
{
    this->bAnimating = false;

}

void GemManager::setBlocked(Uint8 r, Uint8 c, bool bBlocked)
{
    this->data[r][c].blocked = bBlocked;
}

void GemManager::setBlocked(Uint8 r, const std::vector<Uint8>& cols, bool bBlocked)
{
    if (r > this->data.size() || cols.empty()) return;
    for (Uint8 c : cols)
    {
        if (c <= this->data[r].size())
            this->data[r][c].blocked = bBlocked;
    }
}

void GemManager::setSpawnCratesAuto(bool bSpawnCratesAuto)
{
    this->bSpawnCratesAuto = bSpawnCratesAuto;
}

void GemManager::setSpawnBombsAuto(bool bSpawnBombsAuto)
{
    this->bSpawnBombsAuto = bSpawnBombsAuto;
}

Vector2D GemManager::getGemDataPosition(GemData gemData)
{
    Vector2D cellSize = Vector2D(this->fGemSize);
    Vector2D gridSize = Vector2D(this->nWidth, this->nHeight);
    Vector2D pos = cellSize * (Vector2D(gemData.c, gemData.r) - (gridSize * 0.5f));
    // screen space: y grows downward, so no flip
    pos += pOwner->getPos();
    return pos;
}

GemData* GemManager::getDataFromGem(Gem* pGem)
{
    if (pGem->getRow() < this->data.size() &&
        pGem->getCol() < this->data[pGem->getRow()].size())
        return &this->data[pGem->getRow()][pGem->getCol()];

    return NULL;
}

GemManager* GemManager::P_SHARED_INSTANCE = NULL;

GemManager::GemManager(Uint8 w, Uint8 h, float fGemSize, float fGemScale) : AComponent("GemManager", ComponentType::SCRIPT)
{
    this->nWidth = w;
    this->nHeight = h;
    this->fGemSize = fGemSize;
    this->pSelected[0] = NULL;
    this->pSelected[1] = NULL;
    this->fGemScale = fGemScale;
    this->bAnimating = false;
    this->nGemNum = 0;
    this->bSpawnCratesAuto = false;
    this->bSpawnBombsAuto = false;
    this->pSelector = new Sprite("Selector", "Selector", Vector2D(0.0f), Vector2D(0.12f));
    this->pSelector->setIsScreenObject(true);
    this->pSelector->setEnabled(false);
    GameObjectManager::getInstance()->addObject(this->pSelector);
}

void GemManager::initialize(Uint8 w, Uint8 h, float fGemSize, float fGemScale, Vector2D offset)
{
    srand((unsigned)time(nullptr)); // seed once
    EmptyObject* pManagerObject = new EmptyObject("GemManager");
    pManagerObject->setPos(offset);
    P_SHARED_INSTANCE = new GemManager(w, h, fGemSize, fGemScale);
    pManagerObject->attachComponent(P_SHARED_INSTANCE);
    GameObjectManager::getInstance()->addObject(pManagerObject);
}

void GemManager::destroy()
{
    delete P_SHARED_INSTANCE->pOwner;
}

GemManager* GemManager::getInstance()
{
    return P_SHARED_INSTANCE;
}