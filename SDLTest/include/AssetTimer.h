#pragma once
// ---------------------------------------------------------------------------
// AssetTimer: Phase 0 of the asset refactor (see ASSET_REFACTOR_PLAN.md).
// Measures how long assets and scenes take to load, so the later phases can be
// compared against a baseline. It prints with std::cout, which Runner sends to
// logcat on Android, so the lines show up wherever the "SDL VERSION" banner does.
// Set ASSET_TIMER_ENABLED to 0 to compile all of it out.
// ---------------------------------------------------------------------------
#ifndef ASSET_TIMER_ENABLED
#define ASSET_TIMER_ENABLED 1
#endif

#include <SDL3/SDL.h>

#if ASSET_TIMER_ENABLED

#include <cstdio>
#include <iostream>
#include <map>
#include <mutex>
#include <string>

class AssetTimer
{
public:
    // anything slower than this is always logged on its own line
    static double slowMs() { return 10.0; }

    static double nowMs()
    {
        return (double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency();
    }

    struct Total
    {
        int nCount = 0;
        double dMs = 0.0;
    };

    static std::map<std::string, Total>& totals()
    {
        static std::map<std::string, Total> mapTotals;
        return mapTotals;
    }

    // the loader's worker threads time their loads too, so every use of totals() holds this
    static std::mutex& totalsMutex()
    {
        static std::mutex mutexTotals;
        return mutexTotals;
    }

    // Counts an event that has no duration (for example a file-name probe).
    static void count(const char* strKind)
    {
        std::lock_guard<std::mutex> lock(totalsMutex());
        totals()[strKind].nCount++;
    }

    // One timed asset. It goes into the per-kind totals unless bTotal is false
    // (used for outer timers that contain other timed loads, such as a whole
    // folder); an outer timer is always logged.
    class Scope
    {
    public:
        Scope(const char* strKind, const std::string& strName, bool bTotal = true)
            : strKind(strKind), strName(strName), bTotal(bTotal), dStart(nowMs())
        {}

        ~Scope()
        {
            double dMs = nowMs() - dStart;
            if (bTotal)
            {
                std::lock_guard<std::mutex> lock(totalsMutex());
                Total& total = totals()[strKind];
                total.nCount++;
                total.dMs += dMs;
            }
            if (!bTotal || dMs >= slowMs())
            {
                char buffer[64];
                std::snprintf(buffer, sizeof(buffer), "%.1f ms", dMs);
                std::cout << "[LoadTime] " << strKind << " '" << strName << "' " << buffer << std::endl;
            }
        }

    private:
        std::string strKind;
        std::string strName;
        bool bTotal;
        double dStart;
    };

    static void beginScene()
    {
        std::lock_guard<std::mutex> lock(totalsMutex());
        totals().clear();
    }

    static void endScene(int nScene, double dUnloadMs, double dResourcesMs, double dObjectsMs)
    {
        char buffer[200];
        std::snprintf(buffer, sizeof(buffer),
            "[LoadTime] scene %d: unload %.1f ms, resources %.1f ms, objects %.1f ms, total %.1f ms",
            nScene, dUnloadMs, dResourcesMs, dObjectsMs, dUnloadMs + dResourcesMs + dObjectsMs);
        std::cout << buffer << std::endl;

        std::lock_guard<std::mutex> lock(totalsMutex());
        for (const auto& pair : totals())
        {
            std::snprintf(buffer, sizeof(buffer), "[LoadTime]   %-16s %5d x %9.1f ms",
                pair.first.c_str(), pair.second.nCount, pair.second.dMs);
            std::cout << buffer << std::endl;
        }
    }
};

#define ASSET_TIMER(kind, name) AssetTimer::Scope assetTimerScope_(kind, name)
#define ASSET_TIMER_OUTER(kind, name) AssetTimer::Scope assetTimerOuter_(kind, name, false)
#define ASSET_COUNT(kind) AssetTimer::count(kind)
#define ASSET_TIMER_NOW() AssetTimer::nowMs()
#define ASSET_TIMER_SCENE_BEGIN() AssetTimer::beginScene()
#define ASSET_TIMER_SCENE_END(scene, unload, resources, objects) AssetTimer::endScene(scene, unload, resources, objects)

#else

#define ASSET_TIMER(kind, name)
#define ASSET_TIMER_OUTER(kind, name)
#define ASSET_COUNT(kind)
#define ASSET_TIMER_NOW() 0.0
#define ASSET_TIMER_SCENE_BEGIN()
#define ASSET_TIMER_SCENE_END(scene, unload, resources, objects)

#endif
