// ---------------------------------------------------------------------------
// Responsibilities: react to the app going to the background and coming back, and to
// the system running low on memory, as far as the resource system is concerned.
// ---------------------------------------------------------------------------

#include "AppLifecycle.h"
#include "ResourceLoader.h"
#include "ResourceGroup.h"
#include "ResourceStats.h"
#include "TextureManager.h"
#include "FontManager.h"
#include "ThreadGuard.h"
#include <atomic>

static std::atomic<bool> bInBackground(false);        // written by the watch (any thread)
static std::atomic<bool> bLowMemoryRequested(false);  // set by the watch, cleared by update()
static std::atomic<bool> bDeviceResetRequested(false);
static std::atomic<bool> bDeviceLostReported(false);
static bool bLoggedBackground = false;                // main thread only
static bool bWatching = false;

// Runs on whatever thread SDL delivers the event from. It must not touch anything that is
// main thread only: it pauses the loader (thread safe) and sets flags.
static bool SDLCALL lifecycleWatch(void* pUserData, SDL_Event* pEvent)
{
    (void)pUserData;

    switch (pEvent->type)
    {
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
    case SDL_EVENT_DID_ENTER_BACKGROUND:
        bInBackground = true;
        if (ResourceLoader::hasInstance()) ResourceLoader::getInstance()->pause();
        break;

    case SDL_EVENT_DID_ENTER_FOREGROUND:
        bInBackground = false;
        if (ResourceLoader::hasInstance()) ResourceLoader::getInstance()->resume();
        break;

    case SDL_EVENT_LOW_MEMORY:
        bLowMemoryRequested = true;
        break;

    case SDL_EVENT_RENDER_DEVICE_RESET:
        bDeviceResetRequested = true;
        break;

    case SDL_EVENT_RENDER_DEVICE_LOST:
        bDeviceLostReported = true;
        break;

    default:
        break;
    }

    return true;
}

void AppLifecycle::initialize()
{
    if (bWatching) return;

    bInBackground = false;
    bLowMemoryRequested = false;
    bDeviceResetRequested = false;
    bDeviceLostReported = false;
    bLoggedBackground = false;
    bWatching = SDL_AddEventWatch(lifecycleWatch, nullptr);
    if (!bWatching)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[AppLifecycle] could not add the event watch: %s", SDL_GetError());
    }
}

void AppLifecycle::destroy()
{
    if (!bWatching) return;

    SDL_RemoveEventWatch(lifecycleWatch, nullptr);
    bWatching = false;
}

bool AppLifecycle::isInBackground()
{
    return bInBackground.load();
}

// update: O(1) per frame. The low-memory handling is O(G) for the G shared groups.
void AppLifecycle::update()
{
    ASSERT_MAIN_THREAD();

    // only for the log: the watch has done the pausing itself
    bool bBackground = bInBackground.load();
    if (bBackground != bLoggedBackground)
    {
        bLoggedBackground = bBackground;
        SDL_Log(bBackground ? "[AppLifecycle] in the background: resource loading paused"
                            : "[AppLifecycle] back in the foreground: resource loading resumed");
    }

    // the textures of a reset device are rebuilt here, on the main thread
    if (bDeviceResetRequested.exchange(false))
    {
        TextureManager* pTextures = TextureManager::getInstance();
        if (pTextures) pTextures->reloadAfterDeviceReset();
    }

    if (bDeviceLostReported.exchange(false))
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[AppLifecycle] the render device was lost and cannot be recovered");
    }

    // the old textures of a reset are destroyed a few seconds after it -> O(1) when there are none
    if (TextureManager::getInstance()) TextureManager::getInstance()->collectRetired();

    if (bLowMemoryRequested.exchange(false))
    {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "[AppLifecycle] low memory: freeing the shared resource groups nobody uses");
        ResourceStats::logSnapshot("before");
        const size_t nBefore = ResourceStats::getResourceBytes();

        // a shared group the current scene uses has a user, so only idle ones go (the prefetched ones
        // included: memory comes first); the scenes' own groups are not shared groups and are never touched
        ResourceGroup::releaseIdle(true);
        if (FontManager::getInstance()) FontManager::getInstance()->trimTextCache();   // the cached texts nobody holds

        const size_t nAfter = ResourceStats::getResourceBytes();
        SDL_Log("[AppLifecycle] freed %.1f MB of resources", (double)(nBefore > nAfter ? nBefore - nAfter : 0) / (1024.0 * 1024.0));
        ResourceStats::logSnapshot("after");
    }
}
