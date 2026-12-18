#include "GemManager.h"
#include "MatchFinder.h"
#include "BubblePop.h"
#include "BoardFiller.h"
#include "BoardEffects.h"
#include "EmptyObject.h"
#include "GameObjectManager.h"
#include "TextureManager.h"
#include <ctime>
#include <cstdlib>
#include <algorithm>

#include "EventBroadcaster.h"
#include "AudioManager.h"
#include "ResourceGroup.h"
#include "ResourceStats.h"
#include "AppLifecycle.h"
#include "Settings.h"
#include "StoreManager.h"
#include "Sprite.h"
#include "Text.h"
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

// how long the match animation holds the board before the gems fall (milliseconds)
static const Uint64 MATCH_DELAY_MS = 450;

// the match animation uses 5 bubbles per removed gem (one big, four small), the pool covers up to 48 gems in one go
static const int BUBBLES_PER_GEM = 5;
static const int BUBBLE_POOL_SIZE = BUBBLES_PER_GEM * 48;

void GemManager::perform()
{
    // the removed gems are showing bubbles; when the animation is over the gems above fall and the gaps fill
    if (this->EState == BoardState::MATCHING)
    {
        if (SDL_GetTicks() - this->nMatchStarted >= MATCH_DELAY_MS)
            this->refillBoard();
        return;
    }

    if (this->setAnimating.empty()) return;

    // safety net: a tween that never reports back would leave the board locked for good
    if (SDL_GetTicks() - this->nTweenStarted > 5000)
    {
        std::cout << "[GemManager] Animations did not finish, moving on.\n";
        this->setAnimating.clear();
        this->onAllAnimationsFinished();
    }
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
    if (this->EState != BoardState::IDLE || !this->setAnimating.empty() || (int)pGem->getType() > (int)GemType::BOMB) return;

    if (this->pSelected[0] == NULL)
    {
        // first selection
        this->pSelected[0] = this->board.getDataFromGem(pGem);
        this->pSelector->setEnabled(true);
        this->pSelector->setLocalPos(pGem->getPos());
        return;
    }

    // second selection: avoid double-selecting same gem
    if (this->pSelected[1] == NULL && this->pSelected[0]->gem != pGem)
    {
        this->pSelected[1] = this->board.getDataFromGem(pGem);
        if (this->pSelected == NULL) return;

        std::cout << "selected 0: " << this->pSelected[0]->gem->getName() <<
            " selected 1: " << this->pSelected[1]->gem->getName() << "\n";

        // ensure they are adjacent (distance check)
        Vector2D pos0 = getGemDataPosition(*this->pSelected[0]);
        Vector2D pos1 = getGemDataPosition(*this->pSelected[1]);
        if ((pos0 - pos1).SqrMagnitude() <= this->board.getCellSize() * this->board.getCellSize())
        {
            // perform swap (swap obj pointers and update positions)
            this->moveGems();
            this->printGridData();
            this->EState = BoardState::SWAPPING;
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

    this->setAnimating.insert(gemData.gem);
    this->nTweenStarted = SDL_GetTicks();
    pTween->play();
}

// marks the gems of every run of 3 or more for removal and tells the trackers
bool GemManager::checkMatches()
{
    MatchResult match = MatchFinder::findMatches(this->board);

    for (Gem* pGem : match.gems)
        this->markForRemoval(pGem);

    // one event per colour with the number of different gems matched, so a run of 5 counts as 5
    std::unordered_map<std::string, void*> mapParameter;
    for (auto& entry : match.mapCount)
    {
        GemType EType = entry.first;
        int nRemoved = entry.second;
        mapParameter["GemType"] = static_cast<void*>(&EType);
        mapParameter["RemovedNumber"] = static_cast<void*>(&nRemoved);
        EventBroadcaster::getInstance()->broadcast(EventKey::COLOR_MATCH, mapParameter);
    }

    std::cout << "Checked for matches." << "\n";
    return !match.gems.empty();
}

bool GemManager::checkBombs()
{
    for (int i = 0; i < 2; i++)
    {
        if (pSelected[i]->gem->getType() == GemType::BOMB)
        {
            // the bomb and the gems next to it
            for (auto pGem : BoardEffects::getBlast(this->board, pSelected[i]->r, pSelected[i]->c))
                this->markForRemoval(pGem);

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

void GemManager::printGridData()
{
    std::cout << "\n  ";
    for (Uint8 c = 0; c < this->board.getWidth(); c++) std::cout << "--- ";
    std::cout << "\n";
    for (Uint8 r = 0; r < this->board.getHeight(); r++)
    {
        std::cout << " |";
        for (Uint8 c = 0; c < this->board.getWidth(); c++)
        {
            if (this->board.isBlocked(r, c))
            {
                std::cout << " * |";
                continue;
            }
            else if (this->board.getGem(r, c) == NULL)
            {
                std::cout << "   |";
                continue;
            }

            switch (this->board.getGem(r, c)->getType())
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
        for (Uint8 c = 0; c < this->board.getWidth(); c++) std::cout << "--- ";
        std::cout << "\n";
    }
}

// a new gem on the board, vecStartPos is where it appears
Gem* GemManager::createGem(GemType EType, Uint8 r, Uint8 c, Vector2D vecStartPos)
{
    Gem* pGem = new Gem("gem_" + std::to_string(this->nGemNum), EType);
    this->nGemNum++;
    pGem->setIsScreenObject(true);
    this->board.setGem(r, c, pGem);

    pGem->setPos(vecStartPos);
    pGem->setScale(Vector2D(this->fGemScale));
    pGem->setGridPosition(r, c);
    GameObjectManager::getInstance()->addObject(pGem);

    return pGem;
}

// used by the levels for the gems that are there from the start, it drops in from above the top row
void GemManager::placeGem(GemType EType, Uint8 r, Uint8 c)
{
    this->createGem(EType, r, c, this->getGemDataPosition(*this->board.getData(0, c)));
    this->setTween(*this->board.getData(r, c), Vector2D(0.0f, -this->board.getCellSize()), true);
}

// how long the parts of a gem's path take, in milliseconds
static const int FALL_MS = 500;            // a gem that only falls
static const int SLIDE_MS_PER_CELL = 80;   // the parts before the last one of a longer path
static const int LAST_FALL_MS = 350;       // the last part of a longer path

// moves a gem along the cells of its path, a straight part is one motion and the last part bounces
void GemManager::setPathTween(Gem* pGem, const std::vector<FillStep>& path)
{
    // only the cells where the direction changes matter
    std::vector<FillStep> corners;
    for (size_t i = 0; i < path.size(); i++)
    {
        bool bCorner = (i == 0 || i + 1 == path.size());
        if (!bCorner)
        {
            bCorner = (path[i].r - path[i - 1].r != path[i + 1].r - path[i].r) ||
                (path[i].c - path[i - 1].c != path[i + 1].c - path[i].c);
        }

        if (bCorner)
            corners.push_back(path[i]);
    }

    Vector2D vecStart = pGem->getPos();
    Tween2D tweenPos = Tween2D::from(vecStart.x, vecStart.y);
    for (size_t i = 1; i < corners.size(); i++)
    {
        Vector2D vecPoint = this->board.getCellPosition(corners[i].r, corners[i].c, this->pOwner->getPos());
        bool bLast = (i + 1 == corners.size());

        int nMs = FALL_MS;
        if (corners.size() > 2)
        {
            int nCells = std::max(std::abs(corners[i].r - corners[i - 1].r), std::abs(corners[i].c - corners[i - 1].c));
            nMs = bLast ? LAST_FALL_MS : std::max(120, SLIDE_MS_PER_CELL * nCells);
        }

        tweenPos.to(vecPoint.x, vecPoint.y).during(nMs);
        if (bLast) tweenPos.via(tweeny::easing::bounceOut);
    }

    TweenAnimator* pTween = pGem->getTweenAnimator();
    pTween->setTweenPos(tweenPos);

    this->setAnimating.insert(pGem);
    this->nTweenStarted = SDL_GetTicks();
    pTween->play();
}

// a gem type for a new gem, rerolled until it does not make three in a row with the gems left of it and above it
GemType GemManager::pickSpawnType(int r, int c)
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
            this->board.getGem(r, c - 1) != NULL &&
            this->board.getGem(r, c - 2) != NULL)
        {
            GemType t1 = this->board.getGem(r, c - 1)->getType();
            GemType t2 = this->board.getGem(r, c - 2)->getType();
            if (t1 == gemType && t2 == gemType) valid = false;
        }

        // check vertical above neighbors
        if (r >= 2 &&
            this->board.getGem(r - 1, c) != NULL &&
            this->board.getGem(r - 2, c) != NULL)
        {
            auto t1 = this->board.getGem(r - 1, c)->getType();
            auto t2 = this->board.getGem(r - 2, c)->getType();
            if (t1 == gemType && t2 == gemType)
                valid = false;
        }
    }

    return gemType;
}

// fills every gap: the gems above fall or slide in, new gems appear only where nothing can come from above
void GemManager::spawnGems()
{
    FillPlan plan = BoardFiller::planFill(this->board);

    // the gems that move leave their cells first, so a gem can take the cell another one is leaving
    for (const FillMove& move : plan.moves)
    {
        if (move.gem != NULL)
            this->board.setGem(move.path.front().r, move.path.front().c, NULL);
    }

    for (const FillMove& move : plan.moves)
    {
        if (move.gem == NULL) continue;

        this->board.setGem(move.path.back().r, move.path.back().c, move.gem);
        move.gem->setGridPosition(move.path.back().r, move.path.back().c);
        this->setPathTween(move.gem, move.path);
    }

    // the new gems come last, bottom row first, once the layout is known
    std::vector<const FillMove*> vecSpawns;
    for (const FillMove& move : plan.moves)
    {
        if (move.gem == NULL)
            vecSpawns.push_back(&move);
    }

    std::sort(vecSpawns.begin(), vecSpawns.end(), [](const FillMove* pA, const FillMove* pB)
        {
            if (pA->path.back().r != pB->path.back().r) return pA->path.back().r > pB->path.back().r;
            return pA->path.back().c < pB->path.back().c;
        });

    for (const FillMove* pSpawn : vecSpawns)
    {
        int nRow = pSpawn->path.back().r;
        int nCol = pSpawn->path.back().c;
        Vector2D vecStart = this->board.getCellPosition(pSpawn->path.front().r, pSpawn->path.front().c, this->pOwner->getPos());

        Gem* pGem = this->createGem(this->pickSpawnType(nRow, nCol), nRow, nCol, vecStart);
        this->setPathTween(pGem, pSpawn->path);
    }
}

// a gem's tween ended; once the last one has, nothing is moving and the board can move on
void GemManager::onGemAnimationFinished(Gem* pGem)
{
    this->setAnimating.erase(pGem);
    if (this->setAnimating.empty())
        this->onAllAnimationsFinished();
}

// nothing is moving any more, so the board can look at the result and decide what happens next
void GemManager::onAllAnimationsFinished()
{
    switch (this->EState)
    {
    case BoardState::SWAPPING:
        this->resolveSwap();
        break;

    case BoardState::SWAPPING_BACK:
        this->EState = BoardState::IDLE;
        break;

    case BoardState::FILLING:
        // the gems have landed; only now are the matches they made looked for
        if (this->checkMatches()) this->clearMatches();
        else this->finishMove();
        break;

    default:
        break;
    }
}

// the swap has finished: a move that makes a match or sets off a bomb is kept, any other is undone
void GemManager::resolveSwap()
{
    this->bBombMove = this->checkBombs();
    const bool hasMatches = this->checkMatches();

    if (this->bBombMove || hasMatches)
    {
        EventBroadcaster::getInstance()->broadcast(EventKey::COUNTER_SUBTRACT);

        // clear selection regardless
        this->pSelected[0] = NULL;
        this->pSelected[1] = NULL;
        this->clearMatches();
    }
    else
    {
        this->moveGems();
        this->EState = BoardState::SWAPPING_BACK;

        this->pSelected[0] = NULL;
        this->pSelected[1] = NULL;
    }
}

// removes the marked gems (damaging the crates next to them) and shows the match animation where they were
void GemManager::clearMatches()
{
    RemovalResult result = BoardEffects::removeGems(this->board, this->toRemove);
    toRemove.clear();

    for (int i = 0; i < result.nCrateBreaks; i++)
        AudioManager::getInstance()->play(new AudioPlayer("Break_SFX", AudioGroupTag::SFX));

    for (const RemovedGem& removed : result.removed)
    {
        // bubbles take the place of a gem that was matched or blasted
        if (removed.bMarked && removed.r >= 0)
            this->showMatchBubbles(this->board.getCellPosition(removed.r, removed.c, this->pOwner->getPos()), this->getGemSize(removed.gem));

        this->setAnimating.erase(removed.gem);
        GameObjectManager::getInstance()->deleteObject(removed.gem);
    }

    if (this->bBombMove)
    {
        AudioManager::getInstance()->play(new AudioPlayer("Bomb_SFX", AudioGroupTag::SFX));
    }
    else
    {
        std::string sfxName = "Match_";
        sfxName += std::to_string((rand() % 3) + 1);
        AudioManager::getInstance()->play(new AudioPlayer(sfxName, AudioGroupTag::SFX));
    }

    // bubbles take the place of the removed gems, the gaps fill when their animation is over
    this->nMatchStarted = SDL_GetTicks();
    this->EState = BoardState::MATCHING;
}

// the match animation is over: gems above fall or slide into the gaps and new ones fill what is left
void GemManager::refillBoard()
{
    this->spawnGems();
    this->keepEndScreenOnTop();

    // the board waits here until every falling and new gem has landed
    this->EState = BoardState::FILLING;
    if (this->setAnimating.empty())
        this->onAllAnimationsFinished();
}

// the bubbles are made once, so nothing is created or deleted while the game runs
void GemManager::createBubblePool()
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
void GemManager::showMatchBubbles(Vector2D vecPos, float fGemSize)
{
    // the first bubble is the big one; offsets, diameters and rises are fractions of the gem size, delays are seconds
    static const float arrOffsetX[BUBBLES_PER_GEM] = { 0.00f, -0.50f, 0.52f, 0.38f, -0.40f };
    static const float arrOffsetY[BUBBLES_PER_GEM] = { 0.00f, -0.30f, -0.18f, 0.46f, 0.44f };
    static const float arrDiameter[BUBBLES_PER_GEM] = { 1.00f, 0.28f, 0.22f, 0.18f, 0.24f };
    static const float arrRise[BUBBLES_PER_GEM] = { 0.12f, 0.35f, 0.40f, 0.30f, 0.38f };
    static const float arrDelay[BUBBLES_PER_GEM] = { 0.00f, 0.04f, 0.07f, 0.10f, 0.06f };

    int nShown = 0;
    for (BubblePop* pPop : this->vecBubbles)
    {
        if (pPop->isPlaying()) continue;

        Vector2D vecBubblePos = vecPos + Vector2D(arrOffsetX[nShown] * fGemSize, arrOffsetY[nShown] * fGemSize);
        pPop->play(vecBubblePos, arrDiameter[nShown] * fGemSize, arrDelay[nShown], arrRise[nShown] * fGemSize);

        if (++nShown == BUBBLES_PER_GEM) break;
    }
}

// how big a gem looks on screen, in pixels (a cell if its texture is not there)
float GemManager::getGemSize(Gem* pGem)
{
    SpriteRenderer* pRenderer = (SpriteRenderer*)pGem->findComponentByName("SpriteRenderer");
    float fTexWidth = 0.0f;
    float fTexHeight = 0.0f;
    if (pRenderer != NULL && pRenderer->getTexture() != NULL && SDL_GetTextureSize(pRenderer->getTexture(), &fTexWidth, &fTexHeight))
        return fTexWidth * pGem->getScale().x;

    return this->board.getCellSize();
}

// no more matches, the move is over
void GemManager::finishMove()
{
    this->keepEndScreenOnTop();
    this->EState = BoardState::IDLE;
}

// new gems are added after the end screen, so it goes back to the end of the list to stay on top
void GemManager::keepEndScreenOnTop()
{
    AGameObject* pHolder = GameObjectManager::getInstance()->findObjectByName("EndScreen");
    if (pHolder != NULL)
        GameObjectManager::getInstance()->sortObjectToEnd(pHolder);
}

void GemManager::setBlocked(Uint8 r, Uint8 c, bool bBlocked)
{
    this->board.setBlocked(r, c, bBlocked);
}

void GemManager::setBlocked(Uint8 r, const std::vector<Uint8>& cols, bool bBlocked)
{
    this->board.setBlocked(r, cols, bBlocked);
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
    return this->board.getCellPosition(gemData.r, gemData.c, pOwner->getPos());
}

GemManager* GemManager::P_SHARED_INSTANCE = NULL;

GemManager::GemManager(Uint8 w, Uint8 h, float fGemSize, float fGemScale) : AComponent("GemManager", ComponentType::SCRIPT), board(w, h, fGemSize)
{
    this->pSelected[0] = NULL;
    this->pSelected[1] = NULL;
    this->fGemScale = fGemScale;
    this->EState = BoardState::IDLE;
    this->nTweenStarted = 0;
    this->bBombMove = false;
    this->nGemNum = 0;
    this->bSpawnCratesAuto = false;
    this->bSpawnBombsAuto = false;
    this->pSelector = new Sprite("Selector", "Selector", Vector2D(0.0f), Vector2D(0.12f));
    this->pSelector->setIsScreenObject(true);
    this->pSelector->setEnabled(false);
    GameObjectManager::getInstance()->addObject(this->pSelector);
    this->nMatchStarted = 0;
    this->createBubblePool();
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