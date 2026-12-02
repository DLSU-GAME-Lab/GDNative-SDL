#include "Title_Scene.h"
#include "Background.h"
#include "GUIButton.h"
#include "GameObjectManager.h"
#include "TextureManager.h"
#include "BubbleManager.h"
#include "EnumSceneTag.h"
#include "Sprite.h"
#include "AnimatedSprite.h"
#include "SceneSwitcher.h"
#include "AudioManager.h"
#include "Text.h"
#include "Settings.h"
#include "ResourceGroup.h"
#include "GemManager.h"
#include "Rig.h"
#include "RigAnimator.h"
#include "CameraManager.h"
#include "ShaderManager.h"
#include "RigRenderer.h"
#include <cmath>
#include <memory>
Title_Scene::Title_Scene()
    : AScene(SceneTag::TITLE_SCENE)
{}

// the resources of this scene, declared once: onLoadResources loads them and
// onUnloadResources releases them, so the two lists can never drift apart
static ResourceGroup& getResources()
{
    static ResourceGroup resources("Title_Scene");
    if (resources.getItemCount() == 0)
    {
        // naming convention (AssetPath adds the "Assets/" prefix).
        // The gems are "Title_Gem_*": the level scenes use "Yellow", "Blue", ... for other files,
        // and the level group can still be loaded while this scene loads.
        resources.addTexture("title_screen_pngs/Sprite_bg.png", "Title_Background");
        resources.addTexture("title_screen_pngs/mermaid.png", "Mermaid");
        resources.addTexture("title_screen_pngs/Sprite_GemHunterMatch_Logo.png", "Title_Logo");
        resources.addTexture("gems/SP_Gem_Yellow.png", "Title_Gem_Yellow");
        resources.addTexture("gems/SP_Gem_Blue.png", "Title_Gem_Blue");
        resources.addTexture("gems/SP_Gem_Purple.png", "Title_Gem_Purple");
        resources.addTexture("gems/SP_Gem_Red.png", "Title_Gem_Red");
        resources.addTexture("gems/SP_Gem_White.png", "Title_Gem_White");
        resources.addTexture("gems/SP_Gem_Green.png", "Title_Gem_Green");
        resources.addTexture("title_screen_pngs/Sprite_Window.png", "Button_Container");
        resources.addTexture("title_screen_pngs/Sprite_LevelEntry_Bg.png", "Level_Button");
        resources.addTexture("title_screen_pngs/Background_Objects.png", "Design_BG");
        resources.addTexture("Sprite_Bubble_Small.png", "Bubble");
        resources.addAudio("sounds/Music/Music_Loop.wav", "Music");
        resources.addFont("CurseCasual.ttf", 75);   // the text on the level buttons
        resources.addRig("rigs/mermaid/mermaid.rig.json", "Mermaid", true);   // TEMPORARY (Rig steps 4, 5): true = with the normal maps and masks
    }
    return resources;
}

void Title_Scene::onLoadResources()
{
    getResources().loadAll();
}

// the same list, loaded in the background; SceneManager waits for it before onLoadObjects()
void Title_Scene::onPrepareResources()
{
    getResources().loadAsync();

    // TEMPORARY (Rig step 5): the shimmer shader is read in the background, so the first lit rig does not wait for it
    if (ShaderManager::getInstance()) ShaderManager::getInstance()->prefetchShimmer(0);

    // every level needs the shared gem group: warm it in the background while the title is showing,
    // so the first level does not wait for it. It is freed again if the player never starts a level.
    GemManager::prefetchResources();
}

bool Title_Scene::areResourcesReady() const
{
    return !getResources().isLoading();
}

float Title_Scene::getLoadProgress() const
{
    return getResources().getProgress().fFraction;
}

void Title_Scene::onLoadObjects()
{
    Background* pBackground = new Background("Title_Background", "Title_Background", Vector2D(70.f, 1.17f));
    GameObjectManager::getInstance()->addObject((AGameObject*)pBackground);

    BubbleManager::initialize(100);

    Sprite* pObjectBG = new Sprite("Design_BG", "Design_BG", Vector2D(304, 870), Vector2D(2, 2), 0.0f, false);
    pObjectBG->setIsScreenObject(true);
    GameObjectManager::getInstance()->addObject((AGameObject*)pObjectBG);

    Sprite* pMermaid = new Sprite("Mermaid", "Mermaid", Vector2D(304, 220), Vector2D(0.7f), 0.0f, false);
    pMermaid->setIsScreenObject(true);
    GameObjectManager::getInstance()->addObject((AGameObject*)pMermaid);

    Sprite* pLogo = new Sprite("Title_Logo", "Title_Logo", Vector2D(304, 390), Vector2D(0.3f), 0.0f, false);
    pLogo->setIsScreenObject(true);
    GameObjectManager::getInstance()->addObject((AGameObject*)pLogo);

    Sprite* pYellow = new Sprite("Yellow", "Title_Gem_Yellow", Vector2D(34, 240), Vector2D(0.25f), -45, false);
    pYellow->setIsScreenObject(true);
    GameObjectManager::getInstance()->addObject((AGameObject*)pYellow);

    Sprite* pFish = new Sprite("Blue", "Title_Gem_Blue", Vector2D(54, 390), Vector2D(0.25f), 25.0f, false);
    pFish->setIsScreenObject(true);
    GameObjectManager::getInstance()->addObject((AGameObject*)pFish);

    Sprite* pPurple = new Sprite("Purple", "Title_Gem_Purple", Vector2D(524, 80), Vector2D(0.25f), 45.0f, false);
    pPurple->setIsScreenObject(true);
    GameObjectManager::getInstance()->addObject((AGameObject*)pPurple);

    Sprite* pRed = new Sprite("Red", "Title_Gem_Red", Vector2D(554, 390), Vector2D(0.25f), 0.0f, false);
    pRed->setIsScreenObject(true);
    GameObjectManager::getInstance()->addObject((AGameObject*)pRed);

    Sprite* pWhite = new Sprite("White", "Title_Gem_White", Vector2D(84, 90), Vector2D(0.25f), 0.0f, false);
    pWhite->setIsScreenObject(true);
    GameObjectManager::getInstance()->addObject((AGameObject*)pWhite);

    Sprite* pGreen = new Sprite("Green", "Title_Gem_Green", Vector2D(554, 270), Vector2D(0.25f), 0.0f, false);
    pGreen->setIsScreenObject(true);
    GameObjectManager::getInstance()->addObject((AGameObject*)pGreen);

    Sprite* pLevelSelect = new Sprite("Level_Select", "Button_Container", Vector2D(304, 830), Vector2D(2.5f), 0.0f, false);
    pLevelSelect->setIsScreenObject(true);
    GameObjectManager::getInstance()->addObject((AGameObject*)pLevelSelect);


    GUIButton* pLevelOne = new GUIButton("Level_1_Button", "Level_Button");
    pLevelOne->setIsScreenObject(true);
    pLevelOne->setPos(Vector2D(184, 760));
    pLevelOne->setScale(Vector2D(0.7f));
    GameObjectManager::getInstance()->addObject((AGameObject*)pLevelOne);
    SceneSwitcher* pLevelOneSwitcher = new SceneSwitcher(SceneTag::LEVEL_1_SCENE);
    pLevelOne->attachComponent(pLevelOneSwitcher);

    Text* pLevelOneText = new Text("Level_1_Text", "CurseCasual.ttf", 75);
    pLevelOneText->setMessage("1");
    pLevelOneText->setColor(colorWhite);
    pLevelOneText->setIsScreenObject(true);
    pLevelOne->attachChild(pLevelOneText);
    pLevelOneText->setLocalPos(Vector2D(0, -10));

    GUIButton* pLevelTwo = new GUIButton("Level_2_Button", "Level_Button");
    pLevelTwo->setIsScreenObject(true);
    pLevelTwo->setPos(Vector2D(304, 760));
    pLevelTwo->setScale(Vector2D(0.7f));
    GameObjectManager::getInstance()->addObject((AGameObject*)pLevelTwo);
    SceneSwitcher* pLevelTwoSwitcher = new SceneSwitcher(SceneTag::LEVEL_2_SCENE);
    pLevelTwo->attachComponent(pLevelTwoSwitcher);

    Text* pLevelTwoText = new Text("Level_2_Text", "CurseCasual.ttf", 75);
    pLevelTwoText->setMessage("2");
    pLevelTwoText->setColor(colorWhite);
    pLevelTwoText->setIsScreenObject(true);
    pLevelTwo->attachChild(pLevelTwoText);
    pLevelTwoText->setLocalPos(Vector2D(0, -10));

    GUIButton* pLevelThree = new GUIButton("Level_3_Button", "Level_Button");
    pLevelThree->setIsScreenObject(true);
    pLevelThree->setPos(Vector2D(424, 760));
    pLevelThree->setScale(Vector2D(0.7f));
    GameObjectManager::getInstance()->addObject((AGameObject*)pLevelThree);
    SceneSwitcher* pLevelThreeSwitcher = new SceneSwitcher(SceneTag::LEVEL_3_SCENE);
    pLevelThree->attachComponent(pLevelThreeSwitcher);

    Text* pLevelThreeText = new Text("Level_3_Text", "CurseCasual.ttf", 75);
    pLevelThreeText->setMessage("3");
    pLevelThreeText->setColor(colorWhite);
    pLevelThreeText->setIsScreenObject(true);
    pLevelThree->attachChild(pLevelThreeText);
    pLevelThreeText->setLocalPos(Vector2D(0, -10));

    // TEMPORARY (Rig step 4): the mermaid as a screen object and as a world object; remove after the test.
    // The screen copy plays "idle" (from the Unity clip) with procedural code on top: the pupils wander, the head turns a
    // little and the eyes blink every 3.5 seconds. The world copy plays "wave".
    Rig* pRigScreen = new Rig("Mermaid_Screen", "Mermaid", Vector2D(304, 520), Vector2D(0.5f), 0.0f);
    pRigScreen->setIsScreenObject(true);
    GameObjectManager::getInstance()->addObject((AGameObject*)pRigScreen);
    pRigScreen->getRigAnimator()->play("idle", AnimationType::LOOP);

    // the shader system, like the gems: lit by the normal maps and a highlight that sweeps over the parts one after the other
    pRigScreen->getRigRenderer()->setShimmer(true);
    pRigScreen->getRigRenderer()->setShimmerTiming(0.45f, 2.5f, 0.0f);
    pRigScreen->getRigRenderer()->setShimmerStagger(0.05f);

    struct LookState { float fTime = 0.0f; int nPupilL = -2; int nPupilR = -2; int nHead = -2; int nEyeL = -2; int nEyeR = -2; };
    std::shared_ptr<LookState> pLook = std::make_shared<LookState>();
    pRigScreen->getRigAnimator()->setProcedural([pLook](RigPose& pose, float fDeltaTime)
    {
        if (pLook->nHead == -2)
        {
            const RigData* pData = pose.getData();
            pLook->nPupilL = pData->findBone("pupil_l");
            pLook->nPupilR = pData->findBone("pupil_r");
            pLook->nHead = pData->findBone("head");
            pLook->nEyeL = pData->findBone("eye_l");
            pLook->nEyeR = pData->findBone("eye_r");
        }

        pLook->fTime += fDeltaTime;
        const float fT = pLook->fTime;

        // the pupils move on a small ellipse (a few pixels: they have to stay inside the eyeball)
        const float fX = 3.0f * std::cos(fT * 1.3f);
        const float fY = 2.0f * std::sin(fT * 1.7f);
        if (pLook->nPupilL >= 0) { pose.getLocal(pLook->nPupilL).pos.x += fX; pose.getLocal(pLook->nPupilL).pos.y += fY; }
        if (pLook->nPupilR >= 0) { pose.getLocal(pLook->nPupilR).pos.x += fX; pose.getLocal(pLook->nPupilR).pos.y += fY; }

        // the head turns a few degrees
        if (pLook->nHead >= 0) pose.getLocal(pLook->nHead).fRotation += 3.0f * std::sin(fT * 0.8f);

        // a blink: the eyes squash to a thin line and back in 0.2 s
        const float fPhase = std::fmod(fT, 3.5f);
        if (fPhase < 0.2f)
        {
            const float fK = fPhase / 0.2f;
            const float fAmount = fK < 0.5f ? fK * 2.0f : (1.0f - fK) * 2.0f;
            if (pLook->nEyeL >= 0) pose.getLocal(pLook->nEyeL).scale.y *= 1.0f - 0.92f * fAmount;
            if (pLook->nEyeR >= 0) pose.getLocal(pLook->nEyeR).scale.y *= 1.0f - 0.92f * fAmount;
        }
    });

    // the world copy is placed through the camera: the world point that the camera shows at screen (110, 760)
    Camera* pCamera = CameraManager::getInstance()->getCurrentCamera();
    Vector2D worldPos = pCamera->screenToWorldPoint(Vector2D(110, 760));
    Vector2D backOnScreen = pCamera->worldToScreenPoint(worldPos);
    SDL_Log("[Rig test] world copy at world (%.1f, %.1f), the camera maps it back to screen (%.1f, %.1f), expected (110, 760)",
        worldPos.x, worldPos.y, backOnScreen.x, backOnScreen.y);

    Rig* pRigWorld = new Rig("Mermaid_World", "Mermaid", worldPos, Vector2D(0.25f), 0.0f);
    GameObjectManager::getInstance()->addObject((AGameObject*)pRigWorld);
    pRigWorld->getRigAnimator()->play("wave", AnimationType::LOOP);
    pRigWorld->getRigRenderer()->setLit(true);   // lit only, no sweep

    if (!AudioManager::getInstance()->isPlaying("BGM"))
        AudioManager::getInstance()->play(new AudioPlayer("Music", "BGM", AudioGroupTag::MUSIC, OnAudioFinished::LOOP));
}

void Title_Scene::onUnloadResources()
{
    getResources().releaseAll();
    GemManager::cancelPrefetch();
}

void Title_Scene::onUnloadObjects()
{
    // base implementation to remove all objects
    AScene::onUnloadObjects();
}