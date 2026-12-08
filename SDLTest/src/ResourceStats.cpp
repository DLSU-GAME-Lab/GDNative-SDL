// ---------------------------------------------------------------------------
// Responsibilities: sum up what the resource managers hold and log it with the
// process memory, so a scene load or a low-memory event leaves one comparable line.
// ---------------------------------------------------------------------------

#include "ResourceStats.h"
#include "AResourceManager.h"
#include "ResourceLoader.h"
#include "ThreadGuard.h"
#include "AssetTimer.h"
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <ostream>
#include <string>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
#endif

static const double BYTES_PER_MB = 1024.0 * 1024.0;

// reads "VmRSS:" or "VmHWM:" (kB) from /proc/self/status
#if defined(__linux__) || defined(__ANDROID__)
static size_t readProcStatusKb(const char* strField)
{
    FILE* pFile = std::fopen("/proc/self/status", "r");
    if (!pFile) return 0;

    size_t nKb = 0;
    char line[256];
    const size_t nLength = std::char_traits<char>::length(strField);
    while (std::fgets(line, sizeof(line), pFile))
    {
        if (std::strncmp(line, strField, nLength) == 0)
        {
            nKb = (size_t)std::strtoull(line + nLength, nullptr, 10);
            break;
        }
    }
    std::fclose(pFile);
    return nKb;
}
#endif

size_t ResourceStats::getProcessBytes()
{
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS counters;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters))) return (size_t)counters.WorkingSetSize;
    return 0;
#elif defined(__linux__) || defined(__ANDROID__)
    return readProcStatusKb("VmRSS:") * 1024;
#else
    return 0;
#endif
}

size_t ResourceStats::getProcessPeakBytes()
{
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS counters;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters))) return (size_t)counters.PeakWorkingSetSize;
    return 0;
#elif defined(__linux__) || defined(__ANDROID__)
    // the kernel updates its high-water mark lazily, so it can briefly read below the resident
    // set; a peak never reports less than the current value
    return std::max(readProcStatusKb("VmHWM:"), readProcStatusKb("VmRSS:")) * 1024;
#else
    return 0;
#endif
}

// getResourceBytes: O(M + R) for M managers and their R resources (getMemoryBytes of a
// manager only visits loaded resources)
size_t ResourceStats::getResourceBytes()
{
    size_t nBytes = 0;
    for (AResourceManager* pManager : AResourceManager::getManagers())
    {
        nBytes += pManager->getMemoryBytes();
    }
    return nBytes;
}

// sample: the managers are told apart by name, as AResourceManager::getName() gives it
ResourceStats::Sample ResourceStats::sample()
{
    ASSERT_MAIN_THREAD();

    Sample result;
    for (AResourceManager* pManager : AResourceManager::getManagers())
    {
        const double dMb = (double)pManager->getMemoryBytes() / BYTES_PER_MB;
        const std::string strName = pManager->getName();

        if (strName == "TextureManager") result.textureMB += dMb;
        else if (strName == "AudioManager") result.audioMB += dMb;
        else if (strName == "FontManager") result.fontMB += dMb;
        else if (strName == "ShaderManager") result.shaderMB += dMb;
        else if (strName == "DataAssetManager") result.dataAssetMB += dMb;
        else result.otherMB += dMb;

        result.resourcesMB += dMb;
    }

    if (ResourceLoader::hasInstance())
    {
        ResourceLoader::Stats stats = ResourceLoader::getInstance()->getStats();
        result.inFlightMB = (double)stats.nInFlightBytes / BYTES_PER_MB;
        result.queued = (unsigned)stats.nQueued;
        result.running = (unsigned)stats.nRunning;
        result.waiting = (unsigned)stats.nWaiting;
    }
    return result;
}

const char* ResourceStats::csvColumns()
{
    return ",TextureMB,AudioMB,FontMB,ShaderMB,DataAssetMB,OtherMB,ResourcesMB,LoaderInFlightMB,LoaderQueued,LoaderRunning,LoaderWaiting";
}

void ResourceStats::writeCsv(std::ostream& out, const Sample& sample)
{
    out << "," << sample.textureMB << "," << sample.audioMB << "," << sample.fontMB << "," << sample.shaderMB
        << "," << sample.dataAssetMB << "," << sample.otherMB << "," << sample.resourcesMB << "," << sample.inFlightMB
        << "," << sample.queued << "," << sample.running << "," << sample.waiting;
}

void ResourceStats::logSnapshot(const char* strLabel)
{
#if ASSET_TIMER_ENABLED
    ASSERT_MAIN_THREAD();

    std::string strLine = std::string("[Resources] ") + strLabel + ":";
    char buffer[160];

    for (AResourceManager* pManager : AResourceManager::getManagers())
    {
        std::snprintf(buffer, sizeof(buffer), " %s %zu items %.1f MB |",
            pManager->getName(), pManager->getCount(), (double)pManager->getMemoryBytes() / BYTES_PER_MB);
        strLine += buffer;
    }

    std::snprintf(buffer, sizeof(buffer), " total %.1f MB", (double)getResourceBytes() / BYTES_PER_MB);
    strLine += buffer;

    if (ResourceLoader::hasInstance())
    {
        std::snprintf(buffer, sizeof(buffer), " | loader peak in flight %.1f MB",
            (double)ResourceLoader::getInstance()->getStats().nPeakInFlightBytes / BYTES_PER_MB);
        strLine += buffer;
    }

    size_t nProcess = getProcessBytes();
    if (nProcess > 0)
    {
        std::snprintf(buffer, sizeof(buffer), " | process %.1f MB (peak %.1f MB)",
            (double)nProcess / BYTES_PER_MB, (double)getProcessPeakBytes() / BYTES_PER_MB);
        strLine += buffer;
    }

    SDL_Log("%s", strLine.c_str());
#else
    (void)strLabel;
#endif
}
