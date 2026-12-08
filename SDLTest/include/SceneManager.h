#pragma once

#include "unordered_map"
#include "string"

#include "EnumSceneTag.h"
#include "AScene.h"

class SceneManager
{
private:
    std::unordered_map<SceneTag, AScene*> mapScene;
    AScene* pActiveScene = NULL;
    bool bLoading = false;
    SceneTag ESceneToLoad = SceneTag::NONE;
    SDL_Renderer* pRenderer;

    // a scene load is a few steps over several frames: unload the old scene, ask the new one
    // for its resources (they load in the background), wait until they are ready, create
    // its objects. bLoading covers all of it, bPreparing is the part after the unload.
    bool bPreparing = false;
    double dLoadStartMs = 0.0;
    double dUnloadedMs = 0.0;
    Uint64 nLoadStartTicks = 0;
    int nWaitFrames = 0;

public:
    void registerScene(AScene* pScene);
    void loadScene(SceneTag ETag);
    void unloadScene();
    void checkLoadScene();

public:
    bool isLoaded(SceneTag ETag);
    SceneTag getLoadedSceneTag() const;
    int getRegisteredSceneAmount() const;

    // true from loadScene() until the scene's objects are created
    bool isLoading() const { return bLoading; }
    // 0..1 of the scene that is loading (0 before it is asked for its resources, 1 when none loads)
    float getLoadProgress() const;
    // milliseconds since loadScene() was called, 0 when no scene is loading
    Uint64 getLoadElapsedMs() const;


    /* * * * * * * * * * * * * * * * * * * * *
     *       SINGLETON-RELATED CONTENT       *
     * * * * * * * * * * * * * * * * * * * * */
private:
    static SceneManager* P_SHARED_INSTANCE;

private:
    SceneManager() {};
    SceneManager(const SceneManager&) {};
    SceneManager& operator=(const SceneManager&) {};

public:
    static void initialize();
    static void destroy();

    static SceneManager* getInstance();
    /* * * * * * * * * * * * * * * * * * * * */
};
