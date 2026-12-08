// ---------------------------------------------------------------------------
// Test for the render device reset (TextureManager::reloadAfterDeviceReset): real textures on SDL's
// software renderer with the dummy video driver, so it needs no screen. Compiled only with
// DEVICE_RESET_TEST defined:
//   g++ -std=c++20 -DDEVICE_RESET_TEST DeviceResetTest.cpp TextureManager.cpp TextureResource.cpp AResourceManager.cpp AResource.cpp AssetPath.cpp ThreadGuard.cpp ResourceLoader.cpp -lSDL3 -lSDL3_image
// It writes a few small BMP files to Assets/_resettest/ (BMP, so it needs no PNG decoder) and removes
// them at the end. Run it from the folder that contains Assets/. Exit code 0 = every check passed.
// ---------------------------------------------------------------------------
#ifdef DEVICE_RESET_TEST

#include "TextureManager.h"
#include "TextureResource.h"
#include "ResourceLoader.h"
#include "ThreadGuard.h"
#include <SDL3/SDL.h>
#include <cstdio>
#include <string>
#include <vector>

static int g_n = 0, g_bad = 0;
#define CHECK(c) do { g_n++; if (!(c)) { g_bad++; std::printf("  FAILED line %d: %s\n", __LINE__, #c); } } while (0)

static SDL_Renderer* g_pRenderer = nullptr;

static void makeBmp(const char* path, Uint8 r, Uint8 g, Uint8 b)
{
    SDL_Surface* s = SDL_CreateSurface(16, 16, SDL_PIXELFORMAT_RGBA32);
    SDL_FillSurfaceRect(s, nullptr, SDL_MapSurfaceRGBA(s, r, g, b, 255));
    SDL_SaveBMP(s, path);
    SDL_DestroySurface(s);
}

// the colour a texture really shows: it is drawn and the pixel is read back
static bool colorOf(SDL_Texture* pTexture, Uint8& r, Uint8& g, Uint8& b)
{
    SDL_SetRenderDrawColor(g_pRenderer, 0, 0, 0, 255);
    SDL_RenderClear(g_pRenderer);
    SDL_FRect dst = { 0, 0, 16, 16 };
    SDL_RenderTexture(g_pRenderer, pTexture, nullptr, &dst);
    SDL_Surface* s = SDL_RenderReadPixels(g_pRenderer, nullptr);
    if (!s) return false;
    SDL_ReadSurfacePixel(s, 4, 4, &r, &g, &b, nullptr);
    SDL_DestroySurface(s);
    return true;
}

// what SpriteRenderer::refreshTexture does, with the same calls
struct Holder
{
    SDL_Texture* p;
    std::string key;
    int epoch;
    void perform()
    {
        if (epoch == TextureManager::getEpoch()) return;
        epoch = TextureManager::getEpoch();
        TextureManager* pTextures = TextureManager::getInstance();
        SDL_Texture* pNew = pTextures->remap(p);
        if (pNew == p && !key.empty())
        {
            SDL_Texture* pByKey = pTextures->get(key);
            if (pByKey) pNew = pByKey;
        }
        p = pNew;
    }
};

class CountListener : public IResourceListener
{
public:
    int nLoaded = 0, nUnloading = 0;
    void onResourceLoaded(AResourceManager*, AResource*) override { nLoaded++; }
    void onResourceUnloading(AResourceManager*, AResource*) override { nUnloading++; }
};

int main()
{
    ThreadGuard::setMainThread();
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* pWindow = SDL_CreateWindow("test", 64, 64, 0);
    g_pRenderer = SDL_CreateRenderer(pWindow, "software");
    CHECK(g_pRenderer != nullptr);

    SDL_CreateDirectory("Assets");
    SDL_CreateDirectory("Assets/_resettest");
    makeBmp("Assets/_resettest/a.bmp", 200, 10, 10);
    makeBmp("Assets/_resettest/f0.bmp", 10, 200, 10);
    makeBmp("Assets/_resettest/f1.bmp", 10, 10, 200);
    makeBmp("Assets/_resettest/f2.bmp", 200, 200, 10);
    makeBmp("Assets/_resettest/gone.bmp", 10, 200, 200);
    makeBmp("Assets/_resettest/p.bmp", 100, 100, 100);

    TextureManager::initialize(g_pRenderer);
    TextureManager* tex = TextureManager::getInstance();
    ResourceLoader::initialize(1, 0);
    CountListener listener;
    tex->addListener(&listener);

    CHECK(tex->load("_resettest/a.bmp", "A"));
    CHECK(tex->acquireFrames("Anim", { "_resettest/f0.bmp", "_resettest/f1.bmp", "_resettest/f2.bmp" }));
    CHECK(tex->load("_resettest/gone.bmp", "Gone"));
    CHECK(tex->getFrameCount("Anim") == 3);
    const int nLoadedBefore = listener.nLoaded;

    SDL_Texture* oldA = tex->get("A");
    SDL_Texture* oldF0 = tex->getFrame("Anim", 0);
    SDL_Texture* oldF1 = tex->getFrame("Anim", 1);
    SDL_Texture* oldF2 = tex->getFrame("Anim", 2);
    SDL_Texture* oldGone = tex->get("Gone");
    CHECK(oldA && oldF0 && oldF1 && oldF2 && oldGone);

    Holder hKeyed = { oldA, "A", 0 };       // a sprite with a key
    Holder hRaw = { oldF1, "", 0 };         // a frame given by pointer, no key
    Holder hAnim = { oldF2, "Anim", 0 };    // pointer and key
    CHECK(TextureManager::getEpoch() == 0);

    std::printf("a device reset rebuilds every texture\n");
    std::remove("Assets/_resettest/gone.bmp");          // this one can't come back
    bool bAll = tex->reloadAfterDeviceReset();
    CHECK(!bAll);                            // one frame failed
    CHECK(TextureManager::getEpoch() == 1);
    CHECK(tex->get("A") != oldA);
    CHECK(tex->getFrame("Anim", 0) != oldF0 && tex->getFrame("Anim", 1) != oldF1 && tex->getFrame("Anim", 2) != oldF2);
    CHECK(tex->getFrameCount("Anim") == 3);
    CHECK(tex->get("Gone") == oldGone);      // kept, the file is gone
    CHECK(listener.nUnloading == 3 && listener.nLoaded == nLoadedBefore + 3);   // every loaded texture was announced

    Uint8 r, g, b;
    CHECK(colorOf(tex->get("A"), r, g, b) && r == 200 && g == 10 && b == 10);
    CHECK(colorOf(tex->getFrame("Anim", 1), r, g, b) && r == 10 && g == 10 && b == 200);   // the same picture
    CHECK(colorOf(tex->getFrame("Anim", 2), r, g, b) && r == 200 && g == 200 && b == 10);

    std::printf("holders take the new textures\n");
    hKeyed.perform(); hRaw.perform(); hAnim.perform();
    CHECK(hKeyed.p == tex->get("A"));
    CHECK(hRaw.p == tex->getFrame("Anim", 1));       // found through the remap, no key needed
    CHECK(hAnim.p == tex->getFrame("Anim", 2));
    CHECK(tex->remap(oldA) == tex->get("A"));

    std::printf("the old textures are still valid objects during the window\n");
    float fw = 0, fh = 0;
    CHECK(SDL_GetTextureSize(oldA, &fw, &fh) && fw == 16);
    for (int i = 0; i < TextureManager::RETIRE_FRAMES - 1; i++) tex->collectRetired();
    CHECK(SDL_GetTextureSize(oldA, &fw, &fh));       // one frame before the end
    CHECK(tex->remap(oldA) == tex->get("A"));

    std::printf("a second reset inside the window: a holder that missed the first one still finds its texture\n");
    Holder hMissed = { oldF0, "", 0 };               // a pointer of the first epoch, never refreshed
    CHECK(tex->reloadAfterDeviceReset() == false);
    CHECK(TextureManager::getEpoch() == 2);
    hMissed.perform();
    CHECK(hMissed.p == tex->getFrame("Anim", 0));    // old -> first -> second, collapsed
    CHECK(colorOf(hMissed.p, r, g, b) && r == 10 && g == 200 && b == 10);

    std::printf("the window ends: old textures destroyed, remap cleared\n");
    for (int i = 0; i < TextureManager::RETIRE_FRAMES + 2; i++) tex->collectRetired();
    CHECK(tex->remap(oldA) == oldA);                 // forgotten
    SDL_Texture* current = tex->get("A");
    CHECK(SDL_GetTextureSize(current, &fw, &fh));
    tex->collectRetired();                           // nothing left to do

    std::printf("a texture that is still loading is left alone\n");
    std::remove("Assets/_resettest/gone.bmp");
    CHECK(tex->loadFromFolderAsync("_resettest/nothing", "NoSuch", 0, nullptr) == false);
    int nDone = 0; JobResult result = JobResult::FAILED;
    CHECK(static_cast<AResourceManager*>(tex)->loadAsync("_resettest/p.bmp", "P", 0, [&](const std::string&, JobResult r2) { nDone++; result = r2; }));
    tex->reloadAfterDeviceReset();                   // while "P" is pending
    Uint64 t0 = SDL_GetTicks();
    while (nDone == 0 && SDL_GetTicks() - t0 < 5000) { ResourceLoader::getInstance()->update(4.0f); SDL_Delay(1); }
    CHECK(nDone == 1 && result == JobResult::LOADED);
    CHECK(colorOf(tex->get("P"), r, g, b) && r == 100 && g == 100 && b == 100);

    std::printf("destroying the manager with textures still waiting to be destroyed\n");
    tex->reloadAfterDeviceReset();
    ResourceLoader::destroy();
    TextureManager::destroy();
    SDL_DestroyRenderer(g_pRenderer);
    SDL_DestroyWindow(pWindow);
    for (const char* strName : { "a", "f0", "f1", "f2", "gone", "p" })
    {
        std::string strPath = std::string("Assets/_resettest/") + strName + ".bmp";
        SDL_RemovePath(strPath.c_str());
    }
    SDL_RemovePath("Assets/_resettest");
    SDL_Quit();
    std::printf("\n%d checks, %d failed\n", g_n, g_bad);
    return g_bad == 0 ? 0 : 1;
}

#endif // DEVICE_RESET_TEST
