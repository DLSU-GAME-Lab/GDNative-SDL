#include "ResourceDebugPanel.h"
#include "AResourceManager.h"
#include "ResourceLoader.h"
#include "ResourceStats.h"
#include "FontManager.h"
#include "imgui.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

static bool bPanelVisible = false;

void ResourceDebugPanel::toggle()
{
    bPanelVisible = !bPanelVisible;
}

void ResourceDebugPanel::setVisible(bool bVisible)
{
    bPanelVisible = bVisible;
}

bool ResourceDebugPanel::isVisible()
{
    return bPanelVisible;
}

void ResourceDebugPanel::draw()
{
    if (!bPanelVisible) return;

    static ImGuiTextFilter filter;

    ImGui::SetNextWindowSize(ImVec2(640, 380), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Resources", &bPanelVisible))
    {
        ImGui::End();
        return;
    }

    filter.Draw("filter (key or path)");

    // the background loader and the memory, one block above the managers
    {
        const double dMb = 1024.0 * 1024.0;
        if (ResourceLoader::hasInstance())
        {
            ResourceLoader::Stats stats = ResourceLoader::getInstance()->getStats();
            ImGui::Text("loader: %zu workers%s | queued %zu, running %zu, waiting %zu | in flight %.1f MB (peak %.1f MB)",
                stats.nWorkerCount, stats.bPaused ? " (paused)" : "",
                stats.nQueued, stats.nRunning, stats.nWaiting,
                (double)stats.nInFlightBytes / dMb, (double)stats.nPeakInFlightBytes / dMb);
            ImGui::Text("jobs: %zu loaded, %zu failed, %zu cancelled", stats.nLoaded, stats.nFailed, stats.nCancelled);
        }
        else
        {
            ImGui::TextUnformatted("loader: not running");
        }

        FontManager* pFonts = FontManager::getInstance();
        const TextCache* pTextCache = pFonts ? pFonts->getTextCache() : nullptr;
        if (pTextCache)
        {
            TextCache::Stats cache = pTextCache->getStats();
            ImGui::Text("text cache: %zu textures (%zu in use), %.1f KB | %zu hits, %zu misses, %zu evicted",
                cache.nEntries, cache.nInUse, (double)cache.nBytes / 1024.0, cache.nHits, cache.nMisses, cache.nEvicted);
        }

        ImGui::Text("resources: %.1f MB", (double)ResourceStats::getResourceBytes() / dMb);
        if (ResourceStats::getProcessBytes() > 0)
        {
            ImGui::Text("process: %.1f MB (peak %.1f MB)",
                (double)ResourceStats::getProcessBytes() / dMb, (double)ResourceStats::getProcessPeakBytes() / dMb);
        }
        ImGui::Separator();
    }

    const std::vector<AResourceManager*>& vecManager = AResourceManager::getManagers();
    if (vecManager.empty())
    {
        ImGui::TextUnformatted("No resource managers yet.");
    }

    for (AResourceManager* pManager : vecManager)
    {
        char label[128];
        std::snprintf(label, sizeof(label), "%s: %zu resources, %.2f MB###%s",
            pManager->getName(), pManager->getCount(),
            (double)pManager->getMemoryBytes() / (1024.0 * 1024.0), pManager->getName());

        if (!ImGui::CollapsingHeader(label, ImGuiTreeNodeFlags_DefaultOpen)) continue;

        std::vector<AResource*> vecResource = pManager->getAll();
        std::sort(vecResource.begin(), vecResource.end(),
            [](const AResource* a, const AResource* b) { return a->getKey() < b->getKey(); });

        if (ImGui::BeginTable(pManager->getName(), 5,
            ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY,
            ImVec2(0, 160)))
        {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("key");
            ImGui::TableSetupColumn("state", ImGuiTableColumnFlags_WidthFixed, 60.0f);
            ImGui::TableSetupColumn("refs", ImGuiTableColumnFlags_WidthFixed, 40.0f);
            ImGui::TableSetupColumn("KB", ImGuiTableColumnFlags_WidthFixed, 70.0f);
            ImGui::TableSetupColumn("path");
            ImGui::TableHeadersRow();

            for (AResource* pResource : vecResource)
            {
                if (!filter.PassFilter(pResource->getKey().c_str()) && !filter.PassFilter(pResource->getPath().c_str())) continue;

                ImGui::TableNextRow();
                ImGui::TableNextColumn(); ImGui::TextUnformatted(pResource->getKey().c_str());
                ImGui::TableNextColumn(); ImGui::TextUnformatted(AResource::getStateName(pResource->getState()));
                ImGui::TableNextColumn(); ImGui::Text("%d", pResource->getRefCount());
                // a resource that is still loading may be in use by a worker thread: only a loaded one is asked its size
                size_t nBytes = pResource->getState() == ResourceState::LOADED ? pResource->getMemoryBytes() : 0;
                ImGui::TableNextColumn(); ImGui::Text("%.1f", (double)nBytes / 1024.0);
                ImGui::TableNextColumn(); ImGui::TextUnformatted(pResource->getPath().c_str());
            }
            ImGui::EndTable();
        }
    }

    ImGui::End();
}
