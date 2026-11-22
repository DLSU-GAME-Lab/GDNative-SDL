// ---------------------------------------------------------------------------
// Responsibilities: remember the main thread and check calls against it.
// ---------------------------------------------------------------------------

#include "ThreadGuard.h"
#include <atomic>

// a function-local static avoids any static-initialisation order problem
static std::atomic<SDL_ThreadID>& mainThreadId()
{
    static std::atomic<SDL_ThreadID> nMainThread(0);
    return nMainThread;
}

void ThreadGuard::setMainThread()
{
    mainThreadId().store(SDL_GetCurrentThreadID());
}

bool ThreadGuard::isMainThread()
{
    SDL_ThreadID nMain = mainThreadId().load();
    return nMain == 0 || nMain == SDL_GetCurrentThreadID();
}

SDL_ThreadID ThreadGuard::getMainThreadId()
{
    return mainThreadId().load();
}

void ThreadGuard::assertMainThread(const char* pWhere)
{
    if (isMainThread()) return;

    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
        "[ThreadGuard] %s must run on the main thread (main thread %llu, this thread %llu)",
        pWhere, (unsigned long long)getMainThreadId(), (unsigned long long)SDL_GetCurrentThreadID());
    SDL_assert(false);
}
