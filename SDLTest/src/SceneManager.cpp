// ---------------------------------------------------------------------------
// Responsibilities: register scenes, schedule and perform loads/unloads.
// ---------------------------------------------------------------------------

#include "SceneManager.h"
#include <cstdio>
#include "MetricsManager.h"
#include "AssetTimer.h"
#include "ResourceGroup.h"
#include "FontManager.h"
#include "ResourceStats.h"

void SceneManager::registerScene(AScene* pScene)
{
    // O(1): Inserts into unordered map.
    this->mapScene[pScene->getTag()] = pScene;
}

void SceneManager::loadScene(SceneTag ETag)
{
    // a scene that was never registered can not be loaded: say so, instead of failing in checkLoadScene
    if (this->mapScene.find(ETag) == this->mapScene.end())
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[SceneManager] scene %d is not registered, not loading it", (int)ETag);
        return;
    }

    // O(1): Marks a scene to load, defers actual loading.
    // asking for another scene while one is still loading replaces it (see checkLoadScene)
    if (this->ESceneToLoad != ETag)
    {
        if (!this->bLoading) this->nLoadStartTicks = SDL_GetTicks();
        this->bLoading = true;
        this->ESceneToLoad = ETag;
    }

    // start load timer now (actual load finishes in checkLoadScene) 
    MetricsManager::getInstance()->startLoadTimer();
}

// unloadScene: calls scene callbacks which may perform object/resource teardown
// Complexity: O(1) control-wise, but scene callbacks may be O(G) or worse
// depending on how scenes manage their contents.
void SceneManager::unloadScene()
{
    // O(1): Unloads current scene's objects/resources.
    if (this->pActiveScene != NULL)
    {
        this->pActiveScene->onUnloadObjects();
        this->pActiveScene->onUnloadResources();

        // fonts a Text loaded on first use (and no group holds) go with the scene
        if (FontManager::getInstance()) FontManager::getInstance()->unloadLazyFonts();
    }
}

// checkLoadScene: called once per frame. When bLoading is true it steps the scene load:
//   1. unload the old scene (objects, then resources) and ask the new scene to prepare its
//      resources, which load in the background; the old scene is freed first so the two
//      never sit in memory together;
//   2. each following frame, wait until the scene says its resources are ready;
//   3. free the shared groups nobody uses, create the objects and finish.
// A scene that is not converted loads synchronously in step 1 and is ready at once, so it
// goes through all three steps in one call, as before. If another scene is asked for while
// one is preparing, the one that is preparing is abandoned (its resource requests are given
// back, which cancels the jobs nobody else wants) and the new one starts. Complexity: O(1)
// per frame while waiting; the work of the steps is whatever the scene callbacks do.
void SceneManager::checkLoadScene()
{
    if (!this->bLoading) return;

    // another scene was asked for while the previous one was still preparing: abandon it.
    // Its objects were never created, and the scene before it was unloaded already.
    if (this->bPreparing && this->pActiveScene->getTag() != this->ESceneToLoad)
    {
        SDL_Log("[SceneManager] scene %d replaced by scene %d while it was loading",
            (int)this->pActiveScene->getTag(), (int)this->ESceneToLoad);

        this->pActiveScene->onUnloadResources();
        this->pActiveScene = NULL;
        this->bPreparing = false;
    }

    if (!this->bPreparing)
    {
        ASSET_TIMER_SCENE_BEGIN();
        this->dLoadStartMs = ASSET_TIMER_NOW();

        this->unloadScene();
        this->dUnloadedMs = ASSET_TIMER_NOW();

        this->pActiveScene = this->mapScene[this->ESceneToLoad];
        this->pActiveScene->onPrepareResources();
        this->bPreparing = true;
        this->nWaitFrames = 0;
    }

    if (!this->pActiveScene->areResourcesReady())
    {
        this->nWaitFrames++;
        return;
    }

    // shared groups the new scene did not use are freed now (the ones it did use are still loaded)
    ResourceGroup::releaseIdle();
    double dResources = ASSET_TIMER_NOW();
    this->pActiveScene->onLoadObjects();
    double dObjects = ASSET_TIMER_NOW();

    ASSET_TIMER_SCENE_END((int)this->ESceneToLoad, this->dUnloadedMs - this->dLoadStartMs, dResources - this->dUnloadedMs, dObjects - dResources);
    SDL_Log("[SceneManager] scene %d ready after %d frames of waiting", (int)this->ESceneToLoad, this->nWaitFrames);

    // one line with the memory of every manager and of the process, for the device test matrix (8.1)
    char strLabel[32];
    std::snprintf(strLabel, sizeof(strLabel), "scene %d ready", (int)this->ESceneToLoad);
    ResourceStats::logSnapshot(strLabel);

    this->bLoading = false;
    this->bPreparing = false;

    // end load timer now (scene is fully loaded and ready)
    MetricsManager::getInstance()->endLoadTimer();
}

float SceneManager::getLoadProgress() const
{
    if (!this->bLoading) return 1.0f;
    if (!this->bPreparing || !this->pActiveScene) return 0.0f;
    return this->pActiveScene->getLoadProgress();
}

Uint64 SceneManager::getLoadElapsedMs() const
{
    return this->bLoading ? SDL_GetTicks() - this->nLoadStartTicks : 0;
}

bool SceneManager::isLoaded(SceneTag ETag)
{
    // a scene that is still preparing is not loaded yet
    return this->pActiveScene != NULL && !this->bLoading && this->pActiveScene->getTag() == ETag; // O(1)
}

SceneTag SceneManager::getLoadedSceneTag() const
{
    return this->ESceneToLoad; // O(1)
}

int SceneManager::getRegisteredSceneAmount() const
{
    return this->mapScene.size(); // O(1) for map::size()
}

/* * * * * * * * * * * * * * * * * * * * *
 *       SINGLETON-RELATED CONTENT       *
 * * * * * * * * * * * * * * * * * * * * */
SceneManager* SceneManager::P_SHARED_INSTANCE = NULL;

void SceneManager::initialize()
{
    P_SHARED_INSTANCE = new SceneManager();
}

void SceneManager::destroy()
{
    delete P_SHARED_INSTANCE;
}

SceneManager* SceneManager::getInstance()
{
    return P_SHARED_INSTANCE;
}
/* * * * * * * * * * * * * * * * * * * * */