#pragma once
#include <SDL3/SDL.h>

// ---------------------------------------------------------------------------
// ThreadGuard: knows which thread is "the main thread" (the one that runs Runner)
// so code that must only run there can say so, and a worker thread that calls it
// by mistake is caught. The checks are debug-only: with NDEBUG defined,
// ASSERT_MAIN_THREAD() compiles to nothing.
//
//   void SomeManager::load(...)
//   {
//       ASSERT_MAIN_THREAD();
//       ...
//   }
//
// Runner calls setMainThread() once at startup. Until then every thread counts as
// the main thread, so tools and tests that never call it are not disturbed. On
// Android the main thread is the one SDL runs SDL_main on (not the Java UI thread),
// which is also the thread that creates the Runner.
// ---------------------------------------------------------------------------
class ThreadGuard
{
public:
    // remembers the calling thread as the main thread
    static void setMainThread();

    // true on the main thread (and always before setMainThread())
    static bool isMainThread();

    // id of the main thread, 0 before setMainThread()
    static SDL_ThreadID getMainThreadId();

    // logs the violation and triggers an SDL assert; pWhere is the function name
    static void assertMainThread(const char* pWhere);
};

#ifndef NDEBUG
#define ASSERT_MAIN_THREAD() ThreadGuard::assertMainThread(__func__)
#else
#define ASSERT_MAIN_THREAD() ((void)0)
#endif
