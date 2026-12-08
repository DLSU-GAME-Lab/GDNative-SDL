#include "PlatformerLevel1Scene.h"
#include "ObjectiveButton_Controller.h"
#include "TextureManager.h"
#include "GameObjectManager.h"
#include "CameraManager.h"
#include "DataAssetManager.h"
#include "PhysicsSystem.h"
#include "Player.h"
#include "TileMap.h"
#include "TileMapRenderer.h"
#include "AnimatedSprite.h"
#include "SpriteAnimator.h"
#include "Background.h"
#include "Platform.h"
#include "Sprite.h"
#include "Gem.h"
#include "GUIButton.h"
#include "ObjectiveManager.h"
#include "Gate.h"
#include "StoryWindow.h"
#include "AudioManager.h"
#include "InventoryGUI.h"
#include "FontManager.h"
#include "GemInputScreen.h"
#include "Statue.h"
#include "LevelEndGUI.h"
#include "CollectableGemDataAsset.h"
#include "GemInputManager.h"
#include "JumpButtonController.h"
#include "VirtualJoystick.h"
#include "PlayerManager.h"
#include "InteractButtonController.h"
#include "ResourceGroup.h"
#include "FrameList.h"

PlatformerLevel1Scene::PlatformerLevel1Scene() : AScene(SceneTag::PLATFORMER_LEVEL_1_SCENE)
{

}

PlatformerLevel1Scene::~PlatformerLevel1Scene()
{

}

// the resources of this scene, declared once: onLoadResources loads them and
// onUnloadResources releases them, so the two lists can never drift apart
static ResourceGroup& getResources()
{
	static ResourceGroup resources("PlatformerLevel1Scene");
	if (resources.getItemCount() == 0)
	{
		resources.addTextureFrames("player_idle", frameList("animations/player_idle/frame", 1, 16, ".PNG", 2));
		resources.addTextureFrames("player_run", frameList("animations/player_run/frame", 1, 12, ".PNG", 2));
		resources.addTextureFrames("player_jump", frameList("animations/player_jump/frame", 0, 2, ".PNG"));
		resources.addTextureFrames("player_fall", frameList("animations/player_falling/frame", 1, 3, ".PNG"));
		resources.addTextureFrames("Pause", frameList("animations/pause_animation/frame", 1, 13, ".PNG", 2));
		resources.addTextureFrames("Pickup", frameList("animations/player_grab_gem/frame", 1, 4, ".PNG"));
		resources.addTextureFrames("Inventory", frameList("animations/inventory_animation/frame", 1, 3, ".PNG"));
		resources.addTextureFrames("End_Level", {
		    "animations/high_order_success/Set01.PNG", "animations/high_order_success/Set02.PNG", "animations/high_order_success/Set03.PNG", "animations/high_order_success/Set04.PNG",
		    "animations/high_order_success/Set05.PNG", "animations/high_order_success/Set06.PNG", "animations/high_order_success/Set07.PNG", "animations/high_order_success/Set08.PNG",
		    "animations/high_order_success/Set09.PNG", "animations/high_order_success/Set10.PNG", "animations/high_order_success/Set11.PNG", "animations/high_order_success/Set12.PNG",
		    "animations/high_order_success/Set13.PNG", "animations/high_order_success/Set14.PNG", "animations/high_order_success/Set15.PNG", "animations/high_order_success/Set16.PNG",
		    "animations/high_order_success/Set17.PNG", "animations/high_order_success/Set18.PNG", "animations/high_order_success/Set19.PNG", "animations/high_order_success/Set19_1.PNG",
		    "animations/high_order_success/Set19_2.PNG", "animations/high_order_success/Set20.PNG", "animations/high_order_success/Set21.PNG", "animations/high_order_success/Set22.PNG",
		    "animations/high_order_success/Set23.PNG", "animations/high_order_success/Set24.PNG", "animations/high_order_success/Set25.PNG", "animations/high_order_success/Set26.PNG"
		});

		resources.addTexture("platformer/trees.png", "Trees_BG");
		resources.addTexture("platformer/gate.png", "Gate");
		resources.addTexture("left_room/statue_carabao.png", "Statue_Carabao");
		resources.addTexture("tilemaps/bottom.png", "Grass_Tile_BC");
		resources.addTexture("tilemaps/bottomleft.png", "Grass_Tile_BL");
		resources.addTexture("tilemaps/bottomright.png", "Grass_Tile_BR");
		resources.addTexture("tilemaps/dirt.png", "Grass_Tile_MC");
		resources.addTexture("tilemaps/left.png", "Grass_Tile_ML");
		resources.addTexture("tilemaps/right.png", "Grass_Tile_MR");
		resources.addTexture("tilemaps/top.png", "Grass_Tile_TC");
		resources.addTexture("tilemaps/topleft.png", "Grass_Tile_TL");
		resources.addTexture("tilemaps/topright.png", "Grass_Tile_TR");
		resources.addTexture("tilemaps/cornergrass1.png", "Grass_Tile_C1");
		resources.addTexture("tilemaps/cornergrass2.png", "Grass_Tile_C2");
		resources.addTexture("tilemaps/cornergrass3.png", "Grass_Tile_C3");
		resources.addTexture("tilemaps/cornergrass4.png", "Grass_Tile_C4");
		resources.addTexture("tilemaps/grass_platform.png", "Grass_Platform");
		resources.addTexture("gems/gem_cyan.png", "Gem_Cyan");
		resources.addTexture("gems/gem_green.png", "Gem_Green");
		resources.addTexture("gems/gem_orange.png", "Gem_Orange");
		resources.addTexture("gems/gem_purple.png", "Gem_Purple");
		resources.addTexture("gems/gem_red.png", "Gem_Red");
		resources.addTexture("gems/blue_grab_gem.png", "Gem_Cyan_Grab");
		resources.addTexture("gems/green_grab_gem.png", "Gem_Green_grab");
		resources.addTexture("gems/orange_grab_gem.png", "Gem_Orange_Grab");
		resources.addTexture("gems/purple_grab_gem.png", "Gem_Purple_grab");
		resources.addTexture("gems/red_grab_gem.png", "Gem_Red_Grab");
		resources.addTexture("gems/blue_inventory_gem.png", "Gem_Cyan_Inventory");
		resources.addTexture("gems/green_inventory_gem.png", "Gem_Green_Inventory");
		resources.addTexture("gems/orange_inventory_gem.png", "Gem_Orange_Inventory");
		resources.addTexture("gems/purple_inventory_gem.png", "Gem_Purple_Inventory");
		resources.addTexture("gems/red_inventory_gem.png", "Gem_Red_Inventory");
		resources.addTexture("gems/colorless_inventory_gem.png", "Gem_Colorless_Inventory");
		resources.addTexture("GUI/pause.png", "Pause_Button");
		resources.addTexture("GUI/story.png", "Story_Button");
		resources.addTexture("GUI/inventory.png", "Items_Button");
		resources.addTexture("GUI/button6.png", "Close_Button");
		resources.addTexture("Square.png", "Square");
		resources.addTexture("GUI/arrow.png", "Arrow");
		resources.addTexture("GUI/question_mark.png", "Q_Mark");
		resources.addTexture("GUI/back.png", "Return");
		resources.addTexture("GUI/ArrowVector.png", "Arrow_Vector");
		resources.addTexture("GUI/tablet.png", "Tablet");
		resources.addTexture("GUI/typing_screen.png", "typing_screen");
		resources.addTexture("GUI/typing_screen_top.png", "typing_top");
		resources.addTexture("GUI/typing_screen_tablet.png", "typing_tablet");
		resources.addTexture("GUI/scrollview.png", "scrollview");
		resources.addTexture("GUI/tablet_bottom.png", "tablet_bottom");
		resources.addTexture("GUI/Circle.png", "Circle");
		resources.addTexture("GUI/title_button.png", "Exit");
		resources.addTexture("GUI/interact button.png", "interact_button");
		resources.addTexture("GUI/jump button.png", "jump_button");
		resources.addTexture("GUI/joystick_outer.png", "joystick_base");
		resources.addTexture("GUI/joystick_inner.png", "joystick");

		resources.addAudio("sounds/Music/Jungle.wav", "Jungle");
		resources.addAudio("sounds/SFX/arcade-game-jump.wav", "Jump");
		resources.addAudio("sounds/SFX/feet-landing-jump.wav", "Land");
		resources.addAudio("sounds/SFX/Pickup_Gem.wav", "Pickup");

		resources.addFont("JainiPurva-Regular.ttf", 35);   // the objective label

		// the gems the player picks up, shared by the level and the inventory; its starting state is set in onLoadObjects()
		resources.addDataAsset("CollectableGemDataAsset", []() -> ADataAsset* { return new CollectableGemDataAsset(); });
	}
	return resources;
}

void PlatformerLevel1Scene::onLoadResources()
{
	getResources().loadAll();
}

// the same list, loaded in the background; SceneManager waits for it before onLoadObjects()
void PlatformerLevel1Scene::onPrepareResources()
{
	getResources().loadAsync();
}

bool PlatformerLevel1Scene::areResourcesReady() const
{
	return !getResources().isLoading();
}

float PlatformerLevel1Scene::getLoadProgress() const
{
	return getResources().getProgress().fFraction;
}

void PlatformerLevel1Scene::onLoadObjects()
{
	CollectableGemDataAsset* pDataAsset = (CollectableGemDataAsset*)DataAssetManager::getInstance()->getDataAsset("CollectableGemDataAsset");
	//uncomment to test ending
	pDataAsset->setGemPickedUp("Gem_Cyan", true);
	pDataAsset->setGemPickedUp("Gem_Green", true);
	pDataAsset->setGemPickedUp("Gem_Red", true);
	pDataAsset->setGemPickedUp("Gem_Purple", true);
	pDataAsset->setGemPickedUp("Gem_Orange", true);

	CameraManager::getInstance()->getCurrentCamera()->setPos(Vector2D(1350, 700));

	PhysicsSystem::initialize();
    PlayerManager::initialize();
	GemInputManager::initialize();


	for (int i = 0; i < 3; i++)
	{
		std::string name = "Trees_BG_" + std::to_string(i);
		Sprite* pBG = new Sprite(name, "Trees_BG", Vector2D((i * 4000.0f) + 2450.0f, 1520.0f), 1.0f);
		GameObjectManager::getInstance()->addObject(pBG);
	}

	Gate* pGate = new Gate("Exit_Gate");
	pGate->setPos(Vector2D(10000.0f, 1130.0f));
	GameObjectManager::getInstance()->addObject(pGate);
	GemInputManager::getInstance()->addGate(pGate);

	TileMap* tileMap = new TileMap("Platforms");
	GameObjectManager::getInstance()->addObject(tileMap);
	TileMapRenderer* pTMR = (TileMapRenderer*)tileMap->findComponentByName("TileMapRenderer");



	Statue* pStatue = new Statue("Statue_Carabao");
	pStatue->setPos(Vector2D(10380.f, 1100.0f));
	pStatue->setScale(Vector2D(0.3f));
	GameObjectManager::getInstance()->addObject(pStatue);

	Gem* pGem1 = new Gem("Gem_Cyan");
	pGem1->setPos(Vector2D(1280, 1170));
	GameObjectManager::getInstance()->addObject(pGem1);

	Gem* pGem2 = new Gem("Gem_Green");
	pGem2->setPos(Vector2D(4860, 1170));
	GameObjectManager::getInstance()->addObject(pGem2);

	Gem* pGem3 = new Gem("Gem_Orange");
	pGem3->setPos(Vector2D(4860, 410));
	GameObjectManager::getInstance()->addObject(pGem3);

	Gem* pGem4 = new Gem("Gem_Purple");
	pGem4->setPos(Vector2D(6200, 410));
	GameObjectManager::getInstance()->addObject(pGem4);

	Gem* pGem5 = new Gem("Gem_Red");
	pGem5->setPos(Vector2D(9060, 600));
	GameObjectManager::getInstance()->addObject(pGem5);

	Player* pPlayer = new Player(Vector2D(1050, 450), Vector2D(0.6f, 0.6f), 0.f);
	GameObjectManager::getInstance()->addObject(pPlayer);
    PlayerManager::getInstance()->setPlayer(pPlayer);

	std::vector<SDL_Texture*> tile;
	tile.push_back(TextureManager::getInstance()->get("Grass_Tile_TL"));	//0
	tile.push_back(TextureManager::getInstance()->get("Grass_Tile_TC"));	//1
	tile.push_back(TextureManager::getInstance()->get("Grass_Tile_TR"));	//2
	tile.push_back(TextureManager::getInstance()->get("Grass_Tile_ML"));	//3
	tile.push_back(TextureManager::getInstance()->get("Grass_Tile_MC"));	//4
	tile.push_back(TextureManager::getInstance()->get("Grass_Tile_MR"));	//5
	tile.push_back(TextureManager::getInstance()->get("Grass_Tile_BL"));	//6
	tile.push_back(TextureManager::getInstance()->get("Grass_Tile_BC"));	//7
	tile.push_back(TextureManager::getInstance()->get("Grass_Tile_BR"));	//8
	tile.push_back(TextureManager::getInstance()->get("Grass_Tile_C1"));	//9
	tile.push_back(TextureManager::getInstance()->get("Grass_Tile_C2"));	//10
	tile.push_back(TextureManager::getInstance()->get("Grass_Tile_C3"));	//11
	tile.push_back(TextureManager::getInstance()->get("Grass_Tile_C4"));	//12
	tile.push_back(TextureManager::getInstance()->get("Grass_Platform"));	//13

	pTMR->setTileSize(512, 512);
	tileMap->setScale(Vector2D(0.2f));

	//left wall
	pTMR->addTile(0, 0, tile[6]);
	pTMR->addTile(1, 0, tile[7]);
	pTMR->addTile(2, 0, tile[7]);
	pTMR->addTile(3, 0, tile[7]);
	pTMR->addTile(4, 0, tile[7]);
	pTMR->addTile(5, 0, tile[8]);

	for (Uint64 i = 1; i < 25; i++)
	{
		pTMR->addTile(0, i, tile[3]);
		pTMR->addTile(1, i, tile[4]);
		pTMR->addTile(2, i, tile[4]);
		pTMR->addTile(3, i, tile[4]);
		pTMR->addTile(4, i, tile[4]);
		pTMR->addTile(5, i, tile[5]);
	}

	pTMR->addTile(0, 25, tile[0]);
	pTMR->addTile(1, 25, tile[1]);
	pTMR->addTile(2, 25, tile[1]);
	pTMR->addTile(3, 25, tile[1]);
	pTMR->addTile(4, 25, tile[1]);
	pTMR->addTile(5, 25, tile[2]);

	//left wall ledge
	pTMR->addTile(5, 10, tile[11]);
	pTMR->addTile(5, 11, tile[4]);
	pTMR->addTile(5, 12, tile[4]);
	pTMR->addTile(5, 13, tile[4]);
	pTMR->addTile(5, 14, tile[10]);

	for (Uint64 i = 6; i <= 9; i++)
	{
		pTMR->addTile(i, 10, tile[7]);
		pTMR->addTile(i, 11, tile[4]);
		pTMR->addTile(i, 12, tile[4]);
		pTMR->addTile(i, 13, tile[4]);
		pTMR->addTile(i, 14, tile[1]);
	}

	pTMR->addTile(10, 10, tile[8]);
	pTMR->addTile(10, 11, tile[5]);
	pTMR->addTile(10, 12, tile[5]);
	pTMR->addTile(10, 13, tile[5]);
	pTMR->addTile(10, 14, tile[2]);

	//floor
	pTMR->addTile(6, 0, tile[6]);
	pTMR->addTile(6, 1, tile[3]);
	pTMR->addTile(6, 2, tile[0]);

	for (Uint64 i = 7; i < 90; i++)
	{
		pTMR->addTile(i, 0, tile[7]);
		pTMR->addTile(i, 1, tile[4]);
		pTMR->addTile(i, 2, tile[1]);
	}

	for (Uint64 i = 90; i < 104; i++)
	{
		pTMR->addTile(i, 0, tile[7]);
		pTMR->addTile(i, 1, tile[4]);
		pTMR->addTile(i, 2, tile[4]);
	}

	pTMR->addTile(90, 2, tile[9]);
	pTMR->addTile(90, 3, tile[3]);
	pTMR->addTile(90, 4, tile[3]);
	pTMR->addTile(90, 5, tile[0]);
	pTMR->addTile(91, 3, tile[4]);
	pTMR->addTile(91, 4, tile[4]);
	pTMR->addTile(91, 5, tile[1]);

	for (Uint64 i = 92; i < 95; i++)
	{
		for (Uint64 j = 3; j < 8; j++)
		{
			pTMR->addTile(i, j, tile[4]);
		}
	}

	pTMR->addTile(92, 5, tile[9]);
	pTMR->addTile(92, 6, tile[3]);
	pTMR->addTile(92, 7, tile[0]);
	pTMR->addTile(93, 5, tile[4]);
	pTMR->addTile(93, 6, tile[4]);
	pTMR->addTile(93, 7, tile[1]);
	pTMR->addTile(94, 7, tile[9]);
	pTMR->addTile(94, 8, tile[0]);

	//right wall
	for (Uint64 i = 95; i < 105; i++)
	{
		pTMR->addTile(i, 3, tile[4]);
		pTMR->addTile(i, 4, tile[4]);
		pTMR->addTile(i, 5, tile[4]);
		pTMR->addTile(i, 6, tile[4]);
		pTMR->addTile(i, 7, tile[4]);
		pTMR->addTile(i, 8, tile[1]);
	}
	pTMR->addTile(104, 8, tile[9]);

	// First bottom corner of floor
	pTMR->addTile(104, 0, tile[8]);
	pTMR->addTile(104, 1, tile[5]);

	pTMR->addTile(104, 2, tile[11]);
	pTMR->addTile(105, 2, tile[7]);
	pTMR->addTile(106, 2, tile[7]);
	pTMR->addTile(107, 2, tile[7]);
	pTMR->addTile(108, 2, tile[7]);
	pTMR->addTile(109, 2, tile[8]);

	for (Uint64 i = 3; i < 25; i++)
	{
		if (i > 8)
			pTMR->addTile(104, i, tile[3]);

		pTMR->addTile(105, i, tile[4]);
		pTMR->addTile(106, i, tile[4]);
		pTMR->addTile(107, i, tile[4]);
		pTMR->addTile(108, i, tile[4]);
		pTMR->addTile(109, i, tile[5]);
	}

	pTMR->addTile(104, 25, tile[0]);
	pTMR->addTile(105, 25, tile[1]);
	pTMR->addTile(106, 25, tile[1]);
	pTMR->addTile(107, 25, tile[1]);
	pTMR->addTile(108, 25, tile[1]);
	pTMR->addTile(109, 25, tile[2]);

	//sky platform 1
	//X = 49-51, Y = 10-14
	pTMR->addTile(49, 10, tile[6]);
	pTMR->addTile(50, 10, tile[7]);
	pTMR->addTile(51, 10, tile[8]);

	for (Uint64 i = 11; i < 14; i++)
	{
		pTMR->addTile(49, i, tile[3]);
		pTMR->addTile(50, i, tile[4]);
		pTMR->addTile(51, i, tile[5]);
	}

	pTMR->addTile(49, 14, tile[0]);
	pTMR->addTile(50, 14, tile[1]);
	pTMR->addTile(51, 14, tile[2]);

	//sky platform 2
	//X = 60-82, Y = 6-13
	pTMR->addTile(60, 6, tile[6]);
	for (Uint64 i = 7; i < 13; i++)
		pTMR->addTile(60, i, tile[3]);
	pTMR->addTile(60, 13, tile[0]);

	for (Uint64 i = 61; i < 82; i++)
	{
		pTMR->addTile(i, 6, tile[7]);
		for (Uint64 j = 7; j < 13; j++)
			pTMR->addTile(i, j, tile[4]);
		pTMR->addTile(i, 13, tile[1]);
	}

	pTMR->addTile(82, 6, tile[8]);
	for (Uint64 i = 7; i < 13; i++)
		pTMR->addTile(82, i, tile[5]);
	pTMR->addTile(82, 13, tile[2]);

	//sky platform 3
	//X = 96-98, Y = 13-25
	pTMR->addTile(96, 13, tile[6]);
	pTMR->addTile(97, 13, tile[7]);
	pTMR->addTile(98, 13, tile[8]);

	for (Uint64 i = 14; i < 25; i++)
	{
		pTMR->addTile(96, i, tile[3]);
		pTMR->addTile(97, i, tile[4]);
		pTMR->addTile(98, i, tile[5]);
	}

	pTMR->addTile(96, 25, tile[0]);
	pTMR->addTile(97, 25, tile[1]);
	pTMR->addTile(98, 25, tile[2]);

	//platforms
	unsigned int indices[] = {
		12, 9,
		17, 9,
		22, 9,
		23, 9,

		36, 9,
		37, 9,
		42, 9,
		47, 9,

		20, 3,
		23, 4,
		26, 5,
		29, 7,
		30, 7,
		33, 5,
		36, 4,
		39, 3,

		88, 4,
	};

	for (int i = 0; i < 17; i++)
	{
		int index = i * 2;
		Uint64 c = indices[index];
		Uint64 r = indices[index + 1];
		pTMR->addTile(c, r, tile[13]);
		std::string name = "Platform_";
		Platform* pPlatform = new Platform(name + std::to_string(i), pTMR->getTilePosition(c, r, true), Vector2D(300, 100), 0.f);
		GameObjectManager::getInstance()->addObject(pPlatform);
	}

	Platform* pFloor = new Platform("Floor", Vector2D(5610, 150), Vector2D(10000, 310), 0.f);
	GameObjectManager::getInstance()->addObject(pFloor);

	Platform* pFloor1 = new Platform("Floor_1", Vector2D(9318, 460), Vector2D(205, 310), 0.f);
	GameObjectManager::getInstance()->addObject(pFloor1);

	Platform* pFloor2 = new Platform("Floor_2", Vector2D(9525, 716), Vector2D(205, 205), 0.f);
	GameObjectManager::getInstance()->addObject(pFloor2);

	Platform* pFloor3 = new Platform("Floor_3", Vector2D(10140, 870), Vector2D(1020, 100), 0.f);
	GameObjectManager::getInstance()->addObject(pFloor3);

	Platform* pLeftWall = new Platform("Left_Wall", Vector2D(305,1050), Vector2D(610, 2000), 0.f);
	GameObjectManager::getInstance()->addObject(pLeftWall);

	Platform* pLeftWallLedge = new Platform("Left_Wall_Ledge", pTMR->getTilePosition(8, 12), Vector2D(520, 520), 0.f);
	GameObjectManager::getInstance()->addObject(pLeftWallLedge);

	Platform* pRightWall = new Platform("Right_Wall", Vector2D(10955,1660), Vector2D(610, 2000), 0.f);
	GameObjectManager::getInstance()->addObject(pRightWall);

	Platform* pSkyPlat1 = new Platform("Sky_Platform_1", pTMR->getTilePosition(50, 12), Vector2D(305, 510), 0.f);
	GameObjectManager::getInstance()->addObject(pSkyPlat1);

	Vector2D skyPlat2Pos = pTMR->getTilePosition(71, 9);
	skyPlat2Pos.y += 50.0f;
	Platform* pSkyPlat2 = new Platform("Sky_Platform_2", skyPlat2Pos, Vector2D(2353, 820), 0.f);
	GameObjectManager::getInstance()->addObject(pSkyPlat2);

	Platform* pSkyPlat3 = new Platform("Sky_Platform_3", pTMR->getTilePosition(97, 19), Vector2D(305, 1330), 0.f);
	GameObjectManager::getInstance()->addObject(pSkyPlat3);

	GUIButton* pPauseButton = new GUIButton("Pause_Button", "Pause_Button");
	pPauseButton->setIsScreenObject(true);
	pPauseButton->setPos(Vector2D(100.0f, 100.0f));
	pPauseButton->setScale(Vector2D(0.08f));
	GUIToggle* pPauseToggle = new GUIToggle(EventKey::PAUSE_SCREEN);
	pPauseButton->attachComponent(pPauseToggle);

	GUIButton* pStoryButton = new GUIButton("Story_Button", "Story_Button");
	pStoryButton->setIsScreenObject(true);
	pStoryButton->setPos(Vector2D(1640.0f, 100.0f));
	pStoryButton->setScale(Vector2D(0.08f));
	GUIToggle* pStoryToggle = new GUIToggle(EventKey::STORY_SCREEN);
	pStoryButton->attachComponent(pStoryToggle);

	GUIButton* pItemsButton = new GUIButton("Items_Button", "Items_Button");
	pItemsButton->setIsScreenObject(true);
	pItemsButton->setPos(Vector2D(1820.0f, 100.0f));
	pItemsButton->setScale(Vector2D(0.08f));
	GUIToggle* pItemsToggle = new GUIToggle(EventKey::INVENTORY_SCREEN);
	pItemsButton->attachComponent(pItemsToggle);

	GameObjectManager::getInstance()->addObject(pPauseButton);
	GameObjectManager::getInstance()->addObject(pStoryButton);
	GameObjectManager::getInstance()->addObject(pItemsButton);

	PauseScreen* pPauseScreen = new PauseScreen("PauseScreen");
	GameObjectManager::getInstance()->addObject(pPauseScreen);

	// ---------- OBJECTIVE MANAGER ----------
	// ---------- OBJECTIVE BUTTON creation ----------
	GUIButton* pObjectiveButton = new GUIButton("Objective_Button", "Square");
	pObjectiveButton->setIsScreenObject(true);
	pObjectiveButton->setPos(Vector2D(54.0f, 365.0f));
	pObjectiveButton->setScale(Vector2D(0.8f, 0.08f)); // width & height

	// attach GUIToggle (events) to the GUIButton itself
	GUIToggle* pObjectiveToggle = new GUIToggle(EventKey::OBJECTIVE_BUTTON);
	pObjectiveButton->attachComponent(pObjectiveToggle);

	// register it so it draws and receives input
	GameObjectManager::getInstance()->addObject(pObjectiveButton);

	// Button appearance settings
	SpriteRenderer* pObjSR = (SpriteRenderer*)pObjectiveButton->findComponentByName("SpriteRenderer");
	if (pObjSR) {
		pObjSR->setColor({ 238, 202, 161, 255 });
		std::cout << "[Scene] Objective_Button SpriteRenderer found on GUIButton; color set\n";
	}
	else {
		std::cout << "[Scene] WARNING: Objective_Button SpriteRenderer NOT found on GUIButton\n";
	}

	// add ButtonInput so controller can detect clicks
	ButtonInput* pBtnInput = new ButtonInput(pObjSR);
	pObjectiveButton->attachComponent(pBtnInput);

	// ---------- ArrowVector / Arrow in button child (always visible) ----------
	Sprite* pArrowChild = new Sprite("ObjectiveArrow", "Arrow_Vector", Vector2D(22.0f, 0.0f), 1.0f);
	pArrowChild->setIsScreenObject(true);
	pArrowChild->setScale(Vector2D(0.1f, 0.8f));
	pArrowChild->setEnabled(true);
	pObjectiveButton->attachChild(pArrowChild);

	// ---------- Label child for button (text background) ----------
	Sprite* pLabelBG = new Sprite("ObjectiveLabelBG", "Square", Vector2D(90.0f, 0.0f), 1.0f);
	pLabelBG->setIsScreenObject(true);
	pLabelBG->setScale(Vector2D(2.0f, 2.0f));
	pLabelBG->setPos(Vector2D(250.0f, 0.0f));
	pObjectiveButton->attachChild(pLabelBG);
	pLabelBG->setEnabled(false);

	// attach TextRenderer to label and load text
	Text* pObjLabel = new Text("ObjectiveLabelText", "JainiPurva-Regular.ttf", 35, 0.f, false);

	// Attach label as child of the GUI button so it moves with it
	pObjectiveButton->attachChild(pObjLabel);
	pObjLabel->setMessage("Objective: Find gems");
	pObjLabel->setIsScreenObject(true);

	// Local position relative to the button (tweak x so it sits to the right)
	pObjLabel->setLocalPos(Vector2D(70.0f, 0.0f)); // move right of the collapsed arrow

	// keep it screen-space and visible initially
	pObjLabel->setScale(Vector2D(1.0f, 1.f));

	// Hide label initially (will be enabled by controller on expand)
	pLabelBG->setEnabled(false);

	// ---------- attach ObjectiveButton controller script ----------
	// controller->initialize() will be called when components are initialized.
	ObjectiveButton_Controller* ctrl = new ObjectiveButton_Controller();
	pObjectiveButton->attachComponent(ctrl);

	// register it so it draws and receives input
	GameObjectManager::getInstance()->addObject(pObjectiveButton);

	// ---------- ARROW creation ----------
	Sprite* pArrow = new Sprite("Arrow", "Arrow", Vector2D(1077.777f, 463.686f), 1.0f);
	pArrow->setScale(Vector2D(.8f));
	pArrow->setIsScreenObject(false);                   // optional: treat as UI so it doesn't move with camera
	pArrow->setEnabled(false);                          // start hidden
	GameObjectManager::getInstance()->addObject(pArrow);

	// create objectivemanager object
	Sprite* pObjectiveManagerObj = new Sprite("ObjectiveManager_Object", "Arrow", Vector2D(0, 0), 1.0f);
	pObjectiveManagerObj->setEnabled(true);
	ObjectiveManager* pObjectiveManager = new ObjectiveManager();
	pObjectiveManagerObj->attachComponent(pObjectiveManager);
	GameObjectManager::getInstance()->addObject(pObjectiveManagerObj);
	pObjectiveManager->initialize();	// start pathfinding

	std::string strMessage = "One night, the whole family had gone to bed early�except for my mother and me. \n\n I don�t know why, but the two of us stayed up, sitting quietly together.\n\nThe candles were already put out using a curved tin blower. The room was dim, lit only by a coconut oil lamp.\n\nThat night, my mother was teaching me how to read a book called El Amigo de los Ni�os.\nShe grew impatient because I was reading poorly. She also scolded me for drawing silly pictures in the book.\n\nThen she said, �Just listen, � and began to read aloud herself. \n\nI got tired of listening to words I didn�t understand.I turned my eyes to the little flame instead.\nIt danced cheerfully.Some small moths were flying around it in circles. \n\nI happened to yawn. My mother saw that I was losing interest, so she stopped reading. \n\n�I�ll read you a very nice story now, � she said. \n\n�You must listen.� \n\nI opened my eyes wide.This sounded new and exciting. She began reading a fable about an old moth and a young moth,\n translating it into Tagalog as she read.\n\nFrom the very first sentence, I was interested. \nI stared at the lamp and watched the moths flying around it.\n\nThe story was like this: \n\nA mother moth once warned her daughter not to go near a flame.The light may look beautiful and inviting,\nbut it was dangerous. It could burn anyone who got too close.\n\nThe mother moth said she herself had once flown too near the flame and barely escaped.She had half - burned her wings. \n\n\nThe young moth promised to obey. But soon, she began to wonder,\n\n �Why is my mother trying to scare me ? Why should I close my eyes to such pretty light ? �\n\n�Old people are always afraid of everything!What harm can it do\n me if I go near�just carefully ? I�ll have such a good story to tell if I look closer.�\n\nSo she flew around the flame.At first, it felt pleasantly warm.That gave her more courage, so she flew closer and closer.\n\nBut then she got too near.Dazzled by the light, she fell into the flame and died.\n\nAs my mother tucked me into bed, she said :\n\n�Don�t be like the young moth.Don�t disobey, or you may get hurt the same way.�\n\nI don�t remember if I answered her.But the story opened my eyes.\n\nI never saw moths the same way again.They were no longer just small insects.Now I believed they could talk.\nThey could warn and give advice�just like my mother.\n\nThe flame also looked different to me.It seemed more beautiful.It glowed brighter and felt more magical.\nI finally understood why moths flew around the light.";

	StoryWindow* pStoryWindow = new StoryWindow("Platformer1StoryWindow");
	pStoryWindow->setPos(Vector2D(0, 0));
	GameObjectManager::getInstance()->addObject(pStoryWindow);
	pStoryWindow->getTitleText()->setMessage("Story of the Moth");
	pStoryWindow->getStoryText()->setMessage(strMessage);
	pStoryWindow->setEnabled(false);
	pStoryWindow->setPos(Vector2D(0, 0));

	LevelEndGUI* pLevelEnd = new LevelEndGUI("LevelEndScreen");
	GameObjectManager::getInstance()->addObject(pLevelEnd);

	PlatformerPickupGUI* pPickupGUI = new PlatformerPickupGUI("Platformer1PickupGUI");
	GameObjectManager::getInstance()->addObject(pPickupGUI);

	InventoryGUI* pInventoryGUI = new InventoryGUI("Platformer1InventoryGUI");
	GameObjectManager::getInstance()->addObject(pInventoryGUI);

	GemInputScreen* pGemInputScreen = new GemInputScreen();
	GameObjectManager::getInstance()->addObject(pGemInputScreen);

	AudioManager::getInstance()->play(new AudioPlayer("Jungle", "BGM", AudioGroupTag::MUSIC, OnAudioFinished::LOOP));

    // -- Jump Button --
    GUIButton* pJumpBtn = new GUIButton("JumpBtn", "jump_button");
    pJumpBtn->setIsScreenObject(true);
    pJumpBtn->setPos(Vector2D(1750, 900));
    pJumpBtn->setScale(Vector2D(.15f));
    GameObjectManager::getInstance()->addObject(pJumpBtn);

    // now fetch the actual SpriteRenderer and ButtonInput created by initialize()
    SpriteRenderer* pJumpSR = (SpriteRenderer*)pJumpBtn->findComponentByName("SpriteRenderer");

    // try to find existing ButtonInput (created in initialize)
    ButtonInput* pJumpInput = (ButtonInput*)pJumpBtn->findComponentByName("ButtonInput");
    if (!pJumpInput) {
        // fallback: create a proper ButtonInput using the renderer we just got
        pJumpInput = new ButtonInput(pJumpSR);
        pJumpBtn->attachComponent(pJumpInput);
    }

    // attach controller AFTER we know real ButtonInput is present
    pJumpBtn->attachComponent(new JumpButtonController());

    // -- Interact Button --
    GUIButton* pInteractBtn = new GUIButton("InteractBtn", "interact_button");
    pInteractBtn->setIsScreenObject(true);
    pInteractBtn->setPos(Vector2D(1550, 900));
    pInteractBtn->setScale(Vector2D(.15f));
    GameObjectManager::getInstance()->addObject(pInteractBtn);
	pInteractBtn->attachComponent(new InteractButtonController());
	pInteractBtn->setEnabled(false);	// start disabled, enabled when player can interact
    // -- Virtual Joystick --
    Sprite* pJoyBase = new Sprite("VirtualJoystickBase", "joystick_base", Vector2D(200.0f, 900.0f), Vector2D(0.25f));
    pJoyBase->setIsScreenObject(true);

    // create the thumb child before addObject so the VJ can find it immediately if needed
    Sprite* pJoyThumb = new Sprite("VirtualJoystickThumb", "joystick", Vector2D(0.0f, 0.0f), Vector2D(0.5f));
    pJoyThumb->setIsScreenObject(true);
    pJoyBase->attachChild(pJoyThumb);

    // now add object (initialize will run, owner assigned to components, child exists)
    GameObjectManager::getInstance()->addObject(pJoyBase);

	// create joystick component BEFORE adding object so it's present during initialize
	VirtualJoystick* pVJ = new VirtualJoystick(150.0f);
	pJoyBase->attachComponent(pVJ);

}

void PlatformerLevel1Scene::onUnloadResources()
{
	getResources().releaseAll();
}

void PlatformerLevel1Scene::onUnloadObjects()
{
	EventBroadcaster::getInstance()->unregisterAllListeners();
	AudioManager::getInstance()->stopAll();

	AScene::onUnloadObjects();

}
