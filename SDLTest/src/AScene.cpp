#include "AScene.h"

AScene::AScene(SceneTag ETag) : ETag(ETag) {}

void AScene::onUnloadObjects() 
{
    EventBroadcaster::getInstance()->unregisterAllListeners();
    GameObjectManager::getInstance()->deleteAllObjects();
}

// the default for a scene that is not converted: the synchronous load, finished when it returns
void AScene::onPrepareResources()
{
    this->onLoadResources();
}

bool AScene::areResourcesReady() const
{
    return true;
}

float AScene::getLoadProgress() const
{
    return this->areResourcesReady() ? 1.0f : 0.0f;
}

void AScene::registerObject(AGameObject* pGameObject) {
    GameObjectManager::getInstance()->addObject(pGameObject);
}

SceneTag AScene::getTag() const {
    return this->ETag;
}