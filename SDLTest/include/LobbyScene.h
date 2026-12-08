#pragma once
#include "AScene.h"
#include "EnumSceneTag.h"
#include "ExitMenu.h"

class LobbyScene : public AScene
{
public:
    LobbyScene();
    ~LobbyScene();

// Helper Scenes
public:
    virtual void onLoadResources() override;
virtual void onPrepareResources() override;
virtual bool areResourcesReady() const override;
virtual float getLoadProgress() const override;
    virtual void onLoadObjects() override;
    virtual void onUnloadResources() override;
    virtual void onUnloadObjects() override;
private:
    void createScene();
    void createExitMenu();
    void createDiary();
    void createPageOne(AGameObject* pParent);
    void createPageTwo(AGameObject* pParent);
    void createPageThree(AGameObject* pParent);
    void createPageFour(AGameObject* pParent);
    void createPageFive(AGameObject* pParent);
    void createPageSix(AGameObject* pParent);
    void createPageSeven(AGameObject* pParent);

};

