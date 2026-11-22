#pragma once

#include "GameObjectManager.h"
#include "TextureManager.h"
#include "EnumSceneTag.h"
#include "AGameObject.h"
#include <SDL3/SDL.h>
#include "EventBroadcaster.h"
//#include "FontManager.h"
//#include "SFXManager.h"

class AScene
{
private:
    SceneTag ETag;

public:
    AScene(SceneTag ETag);
    virtual ~AScene() = default;

public:
    virtual void onLoadResources() = 0;
    virtual void onLoadObjects() = 0;
    virtual void onUnloadResources() = 0;
    virtual void onUnloadObjects();

    // Loading in the background (SceneManager calls these instead of onLoadResources()).
    // A scene that declares its resources in ResourceGroups overrides all three:
    //   onPrepareResources():  group.loadAsync()
    //   areResourcesReady():   !group.isLoading()   (also true when an item failed, as the
    //                          synchronous load goes on after a failure too)
    //   getLoadProgress():     the group's fraction, for the loading bar
    // The defaults load synchronously inside onPrepareResources(), so a scene that has
    // not been converted works as before.
    virtual void onPrepareResources();
    virtual bool areResourcesReady() const;
    virtual float getLoadProgress() const;

protected:
    void registerObject(AGameObject* pGameObject);

public:
    SceneTag getTag() const;
};
