// ---------------------------------------------------------------------------
// Responsibilities: exercise RigManager, ResourceGroup::addRig and the rig textures that come with
// a rig, on the main thread, once at startup.
// ---------------------------------------------------------------------------

#include "RigLoadTest.h"
#include "RigManager.h"
#include "RigData.h"
#include "ResourceGroup.h"
#include "TextureManager.h"
#include "ShaderManager.h"
#include <SDL3/SDL.h>

namespace
{
    int nChecks = 0;
    int nFailed = 0;

    const char* RIG_PATH = "rigs/test/test.rig.json";
    const char* RIG_KEY = "TestRig";

    void check(bool bCondition, const char* strWhat)
    {
        nChecks++;
        if (!bCondition)
        {
            nFailed++;
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[RigLoadTest] FAILED: %s", strWhat);
        }
    }

    // the loaded rig has what the sample file has, and its textures are loaded
    void checkSampleLoaded(const char* strWhen)
    {
        std::string strMessage;

        const RigData* pData = RigManager::getInstance()->getData(RIG_KEY);
        strMessage = std::string(strWhen) + ": the rig is registered";
        check(pData != nullptr, strMessage.c_str());
        if (!pData) return;

        strMessage = std::string(strWhen) + ": 5 bones, 4 slots, 2 animations, 3 textures";
        check(pData->vecBone.size() == 5 && pData->vecSlot.size() == 4 &&
            pData->vecAnimation.size() == 2 && pData->vecTexture.size() == 3, strMessage.c_str());

        for (const RigTextureRef& texture : pData->vecTexture)
        {
            strMessage = std::string(strWhen) + ": texture '" + texture.strKey + "' is loaded";
            check(TextureManager::getInstance()->get(texture.strKey) != nullptr, strMessage.c_str());
        }
    }

    void checkSampleGone(const char* strWhen)
    {
        std::string strMessage = std::string(strWhen) + ": the rig is gone";
        check(RigManager::getInstance()->getData(RIG_KEY) == nullptr, strMessage.c_str());

        strMessage = std::string(strWhen) + ": the rig's textures are gone";
        check(TextureManager::getInstance()->get("TestRig/body") == nullptr &&
            TextureManager::getInstance()->get("TestRig/head") == nullptr &&
            TextureManager::getInstance()->get("TestRig/arm") == nullptr, strMessage.c_str());
    }
}

bool RigLoadTest::run()
{
    nChecks = 0;
    nFailed = 0;

    // ---- in the background ----
    {
        ResourceGroup group("RigLoadTest async");
        group.addRig(RIG_PATH, RIG_KEY);

        group.loadAsync();
        check(group.waitUntilReady(), "async: the group finished loading");
        check(group.isReady(), "async: the group is ready");
        check(group.getItemCount() == 4, "async: the rig and its 3 textures are items of the group");
        checkSampleLoaded("async");

        group.releaseAll();
        check(group.getItemCount() == 1, "async: after releaseAll only the declared item is left");
        checkSampleGone("async");
    }

    // ---- the same group loads again after a release ----
    {
        ResourceGroup group("RigLoadTest reload");
        group.addRig(RIG_PATH, RIG_KEY);

        for (int i = 0; i < 2; i++)
        {
            group.loadAsync();
            check(group.waitUntilReady(), "reload: loaded");
            check(group.getItemCount() == 4, "reload: no duplicate items after the second load");
            group.releaseAll();
        }
        checkSampleGone("reload");
    }

    // ---- synchronously ----
    {
        ResourceGroup group("RigLoadTest sync");
        group.addRig(RIG_PATH, RIG_KEY);

        check(group.loadAll(), "sync: the group loaded");
        check(group.getItemCount() == 4, "sync: the rig and its 3 textures are items of the group");
        checkSampleLoaded("sync");

        group.releaseAll();
        checkSampleGone("sync");
    }

    // ---- two groups share one rig: it stays until the last one lets go ----
    {
        ResourceGroup first("RigLoadTest first");
        ResourceGroup second("RigLoadTest second");
        first.addRig(RIG_PATH, RIG_KEY);
        second.addRig(RIG_PATH, RIG_KEY);

        first.loadAsync();
        second.loadAsync();
        check(first.waitUntilReady() && second.waitUntilReady(), "shared: both groups loaded");
        checkSampleLoaded("shared");

        first.releaseAll();
        checkSampleLoaded("shared, one group left");

        second.releaseAll();
        checkSampleGone("shared, both released");
    }

    // ---- a load that is abandoned half way ----
    {
        ResourceGroup group("RigLoadTest abandoned");
        group.addRig(RIG_PATH, RIG_KEY);
        group.loadAsync();
        group.releaseAll();   // before the worker has finished

        // let the loader finish whatever was already running, then nothing may be left
        for (int i = 0; i < 20; i++)
        {
            ResourceLoader::getInstance()->update(50.0f);
            SDL_Delay(2);
        }
        checkSampleGone("abandoned");
        check(RigManager::getInstance()->getCount() == 0, "abandoned: no rig key is left in the manager");
    }

    // ---- the mermaid made from the PSD: 20 bones, 30 slots, 30 textures, loaded in the background and given back ----
    {
        ResourceGroup group("RigLoadTest mermaid");
        group.addRig("rigs/mermaid/mermaid.rig.json", "Mermaid");

        group.loadAsync();
        check(group.waitUntilReady(), "mermaid: the group finished loading");

        const RigData* pData = RigManager::getInstance()->getData("Mermaid");
        check(pData != nullptr && pData->vecBone.size() == 20 && pData->vecSlot.size() == 30 &&
            pData->vecTexture.size() == 30 && pData->vecAnimation.size() == 4, "mermaid: 20 bones, 30 slots, 30 textures, 4 animations");

        bool bAllLoaded = pData != nullptr;
        if (pData)
        {
            for (const RigTextureRef& texture : pData->vecTexture)
            {
                bAllLoaded = bAllLoaded && TextureManager::getInstance()->get(texture.strKey) != nullptr;
            }
        }
        check(bAllLoaded, "mermaid: every texture of the rig is loaded");
        check(group.getItemCount() == 31, "mermaid: the rig and its 30 textures are items of the group");

        group.releaseAll();
        check(RigManager::getInstance()->getData("Mermaid") == nullptr &&
            TextureManager::getInstance()->get("Mermaid/head_front") == nullptr, "mermaid: released");
    }

    // ---- the same with the normal maps and masks (what the lit / shimmer shader reads), when the shader is supported ----
    {
        ShaderManager* pShaders = ShaderManager::getInstance();
        const bool bShaders = pShaders && pShaders->isSupported();

        ResourceGroup group("RigLoadTest mermaid maps");
        group.addRig("rigs/mermaid/mermaid.rig.json", "Mermaid", true);

        group.loadAsync();
        check(group.waitUntilReady(), "maps: the group finished loading");
        check(group.getItemCount() == (bShaders ? 91u : 31u), "maps: the rig, 30 textures and (with the shader) their 60 maps are items of the group");

        const RigData* pData = RigManager::getInstance()->getData("Mermaid");
        bool bMapsLoaded = pData != nullptr;
        bool bMapsAbsent = pData != nullptr;
        if (pData)
        {
            for (const RigTextureRef& texture : pData->vecTexture)
            {
                const bool bNormal = TextureManager::getInstance()->get(texture.strKey + ShaderManager::normalSuffix()) != nullptr;
                const bool bMask = TextureManager::getInstance()->get(texture.strKey + ShaderManager::maskSuffix()) != nullptr;
                bMapsLoaded = bMapsLoaded && bNormal && bMask;
                bMapsAbsent = bMapsAbsent && !bNormal && !bMask;
            }
        }
        check(bShaders ? bMapsLoaded : bMapsAbsent, bShaders ? "maps: every normal map and mask is loaded" : "maps: no map is loaded without shader support");

        group.releaseAll();
        check(group.getItemCount() == 1 && TextureManager::getInstance()->get("Mermaid/head_front") == nullptr &&
            TextureManager::getInstance()->get(std::string("Mermaid/head_front") + ShaderManager::normalSuffix()) == nullptr,
            "maps: everything is given back");
    }

    // ---- files that are missing or broken fail cleanly ----
    {
        const char* astrFile[] = { "rigs/test/missing.rig.json", "rigs/test/broken.rig.json", "rigs/test/broken_syntax.rig.json" };
        for (const char* strFile : astrFile)
        {
            ResourceGroup group("RigLoadTest failing");
            group.addRig(strFile, "FailingRig");

            group.loadAsync();
            check(!group.waitUntilReady(), "failing: the group does not report ready");
            check(group.getFailedCount() == 1, "failing: one item failed");
            check(RigManager::getInstance()->getData("FailingRig") == nullptr, "failing: no rig is registered");
            check(RigManager::getInstance()->getCount() == 0, "failing: the failed key was removed");
            group.releaseAll();
        }
    }

    check(RigManager::getInstance()->getCount() == 0, "at the end the manager holds nothing");

    if (nFailed == 0)
    {
        SDL_Log("[RigLoadTest] all %d checks passed", nChecks);
    }
    else
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[RigLoadTest] %d of %d checks FAILED", nFailed, nChecks);
    }
    return nFailed == 0;
}
