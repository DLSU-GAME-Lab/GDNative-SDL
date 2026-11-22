#pragma once
#include <SDL3/SDL.h>

// ---------------------------------------------------------------------------
// AppLifecycle: what the resource system does when Android (or iOS) changes the
// state of the app.
//   - WILL_ENTER_BACKGROUND / DID_ENTER_FOREGROUND: the ResourceLoader is paused
//     and resumed (no worker starts a job and no GPU object is created while the app
//     is in the background);
//   - LOW_MEMORY: the shared resource groups nobody uses are freed
//     (ResourceGroup::releaseIdle), and the memory is logged before and after;
//   - RENDER_DEVICE_RESET: every texture is rebuilt from its file
//     (TextureManager::reloadAfterDeviceReset); sprites and text pick the new textures up
//     through TextureManager's epoch. The old textures are destroyed a few seconds later
//     (TextureManager::collectRetired, called from update()).
//   - RENDER_DEVICE_LOST: logged, nothing can be recovered.
// These events are delivered from the OS callback (the Java UI thread on Android),
// which may be a different thread than the main loop and may happen while the main
// loop is blocked, so they are handled in an SDL event watch: the watch only pauses
// or resumes the loader (thread safe) and sets a flag; the freeing runs on the main
// thread in update(), once per frame, called by Runner.
// SDL_PushEvent() reaches the watch too, which is how the debug keys of Runner
// (F4, F5) test all this on a desktop.
// ---------------------------------------------------------------------------
class AppLifecycle
{
public:
    // adds the event watch; call after ResourceLoader::initialize()
    static void initialize();

    // removes the watch; call before ResourceLoader::destroy()
    static void destroy();

    // applies what the events asked for. Main thread, once per frame.
    static void update();

    static bool isInBackground();
};
