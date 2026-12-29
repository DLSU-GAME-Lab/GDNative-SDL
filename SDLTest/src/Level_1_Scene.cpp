#include "Level_1_Scene.h"
#include "FontManager.h"
#include "GemManager.h"
#include "BubbleManager.h"
#include "TrackerManager.h"
#include "StoreManager.h"
#include "GUIButton.h"
#include "SceneSwitcher.h"
#include "Tracker.h"
#include "TurnCounter.h"
#include "EndScreen.h"
#include "GUIUtils.h"
#include "StoreGUI.h"
#include "ResourceGroup.h"
Level_1_Scene::Level_1_Scene() :AScene(SceneTag::LEVEL_1_SCENE)
{}

// the resources of this level only; what the three levels have in common is in
// GemManager's shared group
static ResourceGroup& getResources()
{
	static ResourceGroup resources("Level_1_Scene");
	if (resources.getItemCount() == 0)
	{
		resources.addTexture("levels/Level_1.png", "Level_Container");
	}
	return resources;
}

void Level_1_Scene::onLoadResources()
{
	getResources().loadAll();
	GemManager::loadResources();
}

// the same two groups, loaded in the background; SceneManager waits for both before onLoadObjects()
void Level_1_Scene::onPrepareResources()
{
	getResources().loadAsync();
	GemManager::loadResourcesAsync();
}

bool Level_1_Scene::areResourcesReady() const
{
	return !getResources().isLoading() && !GemManager::isLoadingResources();
}

// the level picture and the shared gem group as one bar: items that have ended out of items to load
float Level_1_Scene::getLoadProgress() const
{
	ResourceGroup::Progress own = getResources().getProgress();
	size_t nSharedItems = 0;
	size_t nSharedFinished = 0;
	GemManager::getResourcesProgress(nSharedItems, nSharedFinished);

	size_t nTotal = own.nItems + nSharedItems;
	return nTotal > 0 ? (float)(own.nFinished + nSharedFinished) / (float)nTotal : 1.0f;
}

void Level_1_Scene::onLoadObjects()
{
	this->loadEmptyObjects();
	StoreManager::initialize();

	Background* pBackground = new Background("Level_Background", "Level_Background", Vector2D(125.f, 1.17f));
	GameObjectManager::getInstance()->addObject((AGameObject*)pBackground);
	BubbleManager::initialize(100);

	Sprite* pObjectBG = new Sprite("Design_BG", "Design_BG", Vector2D(304, 870), Vector2D(2, 2), 0.0f, false);
	pObjectBG->setIsScreenObject(true);
	GameObjectManager::getInstance()->addObject((AGameObject*)pObjectBG);

	Sprite* pLevelContainer = new Sprite("Level_Container", "Level_Container", Vector2D(0, 0), Vector2D(2, 2), 0.0f, false);
	pLevelContainer->setIsScreenObject(true);
	GUIUtils::setGUIMidCenter(pLevelContainer, Vector2D(0, 40));
	GameObjectManager::getInstance()->addObject((AGameObject*)pLevelContainer);


	GemManager::initialize(9, 10, 60.0f, 0.1f, Vector2D(334.0f, 614.0f));
	std::vector<Uint8> r0Cols = { 0, 8 };
	std::vector<Uint8> r9Cols = { 3, 4, 5 };

	GemManager::getInstance()->setBlocked(0, r0Cols, true);
	GemManager::getInstance()->setBlocked(9, r9Cols, true);

	GemManager::getInstance()->placeGem(GemType::CRATE_2, 4, 1);
	GemManager::getInstance()->placeGem(GemType::CRATE_2, 3, 4);
	GemManager::getInstance()->placeGem(GemType::CRATE_2, 4, 7);

	// temporary: a 5 in a row for Step 6
	GemManager::getInstance()->placeGem(GemType::YELLOW, 9, 0);
	GemManager::getInstance()->placeGem(GemType::GREEN, 9, 1);
	GemManager::getInstance()->placeGem(GemType::YELLOW, 9, 2);
	GemManager::getInstance()->placeGem(GemType::RED, 8, 0);
	GemManager::getInstance()->placeGem(GemType::RED, 8, 1);
	GemManager::getInstance()->placeGem(GemType::BLUE, 8, 2);
	GemManager::getInstance()->placeGem(GemType::RED, 8, 3);
	GemManager::getInstance()->placeGem(GemType::RED, 8, 4);
	GemManager::getInstance()->placeGem(GemType::RED, 7, 2);

	GemManager::getInstance()->spawnGems();

	this->loadGUI();

	StoreGUI* pStoreGUI = new StoreGUI("StoreGUI");
	pStoreGUI->setIsScreenObject(true);
	pStoreGUI->setEnabled(false);
	GameObjectManager::getInstance()->addObject(pStoreGUI);
}

void Level_1_Scene::onUnloadResources()
{
	getResources().releaseAll();
	GemManager::unloadResources();
}

void Level_1_Scene::onUnloadObjects()
{
	TrackerManager::destroy();
	StoreManager::getInstance()->unloadStoreItems();
	StoreManager::destroy();
	AScene::onUnloadObjects();

}
void Level_1_Scene::loadEmptyObjects()
{
	EmptyObject* pTrackerManagerHolder = new EmptyObject("TrackerManagerHolder");
	TrackerManager::initialize("TrackerManager", pTrackerManagerHolder);
	GameObjectManager::getInstance()->addObject(pTrackerManagerHolder);
}

void Level_1_Scene::loadGUI()
{
	GemManager::loadGUI();
	Tracker* pRedTracker = new Tracker("Red_Tracker", "SP_Gem_Red", GemType::RED, 8);
	GameObjectManager::getInstance()->addObject(pRedTracker);
	GUIUtils::setGUITopLeft(pRedTracker, Vector2D(110, 25));
	pRedTracker->setScale(Vector2D(.15, .15));
	TrackerManager::getInstance()->registerTracker(pRedTracker);

	Tracker* pBlueTracker = new Tracker("Blue_Tracker", "SP_Gem_Blue", GemType::BLUE, 8);
	GameObjectManager::getInstance()->addObject(pBlueTracker);
	GUIUtils::setGUITopLeft(pBlueTracker, Vector2D(20, 25));
	pBlueTracker->setScale(Vector2D(.15, .15));
	TrackerManager::getInstance()->registerTracker(pBlueTracker);

	Tracker* pPurpleTracker = new Tracker("Purple_Tracker", "SP_Gem_Purple", GemType::PURPLE, 8);
	GameObjectManager::getInstance()->addObject(pPurpleTracker);
	GUIUtils::setGUITopLeft(pPurpleTracker, Vector2D(110, 75));
	pPurpleTracker->setScale(Vector2D(.15, .15));
	TrackerManager::getInstance()->registerTracker(pPurpleTracker);

	Tracker* pWhiteTracker = new Tracker("White_Tracker", "SP_Gem_White", GemType::WHITE, 8);
	GameObjectManager::getInstance()->addObject(pWhiteTracker);
	GUIUtils::setGUITopLeft(pWhiteTracker, Vector2D(20, 75));
	pWhiteTracker->setScale(Vector2D(.15, .15));
	TrackerManager::getInstance()->registerTracker(pWhiteTracker);

	EndScreen* pEndScreen = new EndScreen("EndScreen");
	pEndScreen->setIsScreenObject(true);
	pEndScreen->setEnabled(false);
	GameObjectManager::getInstance()->addObject(pEndScreen);



}