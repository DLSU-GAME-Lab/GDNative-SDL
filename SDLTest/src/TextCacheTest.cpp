// ---------------------------------------------------------------------------
// Test for TextCache: real textures on SDL's software renderer with the dummy video driver (no screen,
// no SDL_ttf: the factory makes a plain texture whose width follows the text). Compiled only with
// TEXT_CACHE_TEST defined:
//   g++ -std=c++20 -DTEXT_CACHE_TEST TextCacheTest.cpp TextCache.cpp ThreadGuard.cpp -lSDL3
// Exit code 0 = every check passed.
// ---------------------------------------------------------------------------
#ifdef TEXT_CACHE_TEST

#include "TextCache.h"
#include "ThreadGuard.h"
#include <SDL3/SDL.h>
#include <cstdio>
#include <random>
#include <vector>

static int g_n = 0, g_bad = 0;
#define CHECK(c) do { g_n++; if (!(c)) { g_bad++; std::printf("  FAILED line %d: %s\n", __LINE__, #c); } } while (0)

static SDL_Renderer* g_pRenderer = nullptr;
static int g_nFactoryCalls = 0;
static bool g_bFactoryFails = false;
static int g_nEpoch = 0;

// width 8 per character, height 10: a text of 10 characters is 8 x 10 x 4 x 10 = 3200 bytes
static SDL_Texture* makeText(const std::string&, int, int, const std::string& strText)
{
    g_nFactoryCalls++;
    if (g_bFactoryFails) return nullptr;
    return SDL_CreateTexture(g_pRenderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, (int)strText.size() * 8, 10);
}

int main()
{
    ThreadGuard::setMainThread();
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* pWindow = SDL_CreateWindow("test", 64, 64, 0);
    g_pRenderer = SDL_CreateRenderer(pWindow, "software");
    CHECK(g_pRenderer != nullptr);

    std::printf("hit, miss and sharing\n");
    {
        TextCache cache(makeText, [] { return g_nEpoch; });
        SDL_Texture* p1 = nullptr; SDL_Texture* p2 = nullptr; SDL_Texture* p3 = nullptr;
        TextCache::Handle h1 = cache.acquire("Roboto", 40, "Score 10", 0, &p1);
        CHECK(h1 != 0 && p1 != nullptr); CHECK(g_nFactoryCalls == 1);
        TextCache::Handle h2 = cache.acquire("Roboto", 40, "Score 10", 0, &p2);     // the same text: shared
        CHECK(h2 == h1 && p2 == p1); CHECK(g_nFactoryCalls == 1);
        CHECK(cache.get(h1) == p1);
        CHECK(cache.getStats().nInUse == 1 && cache.getStats().nHits == 1 && cache.getStats().nMisses == 1);

        TextCache::Handle h3 = cache.acquire("Roboto", 41, "Score 10", 0, &p3);     // another size, font, wrap or text: another entry
        CHECK(h3 != h1 && p3 != p1);
        CHECK(cache.acquire("Other", 40, "Score 10", 0, nullptr) != h1);
        CHECK(cache.acquire("Roboto", 40, "Score 10", 200, nullptr) != h1);
        CHECK(cache.acquire("Roboto", 40, "Score 11", 0, nullptr) != h1);
        CHECK(cache.getStats().nEntries == 5);

        cache.release(h1);
        CHECK(cache.getStats().nInUse == 5);                                        // one reference is left
        cache.release(h1);
        CHECK(cache.getStats().nInUse == 4 && cache.getStats().nEntries == 5);      // kept, nobody holds it

        std::printf("a text that comes back is a hit\n");
        int nCalls = g_nFactoryCalls;
        SDL_Texture* pBack = nullptr;
        TextCache::Handle hBack = cache.acquire("Roboto", 40, "Score 10", 0, &pBack);
        CHECK(hBack == h1 && pBack == p1 && g_nFactoryCalls == nCalls);
        cache.release(hBack);
        cache.release(0);                                                           // 0 and unknown handles are ignored
        cache.release(987654);
    }

    std::printf("the budget for entries nobody holds\n");
    {
        TextCache cache(makeText, nullptr, 3, 1024 * 1024);                         // at most 3 unused entries
        std::vector<TextCache::Handle> vecHandle;
        for (int i = 0; i < 6; i++)
        {
            TextCache::Handle h = cache.acquire("F", 10, std::string(4 + i, 'a'), 0, nullptr);
            vecHandle.push_back(h);
        }
        TextCache::Handle hHeld = cache.acquire("F", 10, std::string(4, 'a'), 0, nullptr);   // the same text as vecHandle[0]: 2 refs
        CHECK(hHeld == vecHandle[0]);
        for (size_t i = 0; i < vecHandle.size(); i++) cache.release(vecHandle[i]);
        // vecHandle[0] is still held once; of the 5 unused ones the 3 released last stay
        CHECK(cache.getStats().nInUse == 1);
        CHECK(cache.getStats().nEntries == 1 + 3);
        CHECK(cache.get(vecHandle[0]) != nullptr);                                  // held: never evicted
        CHECK(cache.get(vecHandle[1]) == nullptr && cache.get(vecHandle[2]) == nullptr);   // the oldest went
        CHECK(cache.get(vecHandle[3]) != nullptr && cache.get(vecHandle[5]) != nullptr);
        CHECK(cache.getStats().nEvicted == 2);
        cache.release(hHeld);
    }
    {
        TextCache cache(makeText, nullptr, 1000, 1000);                             // at most 1000 bytes of unused entries
        TextCache::Handle a = cache.acquire("F", 10, std::string(10, 'a'), 0, nullptr);   // 3200 bytes
        TextCache::Handle b = cache.acquire("F", 10, std::string(2, 'b'), 0, nullptr);    // 640 bytes
        cache.release(b);
        CHECK(cache.get(b) != nullptr);                                             // 640 fits
        cache.release(a);                                                           // 3200 does not: it is the newest, but oldest-first eviction removes b first, then a
        CHECK(cache.getStats().nBytes <= 1000);
        CHECK(cache.getStats().nEntries <= 1);
    }

    std::printf("trimUnused (low memory) and held entries\n");
    {
        TextCache cache(makeText);
        TextCache::Handle a = cache.acquire("F", 10, "aaa", 0, nullptr);
        TextCache::Handle b = cache.acquire("F", 10, "bbb", 0, nullptr);
        cache.release(b);
        cache.trimUnused();
        CHECK(cache.get(a) != nullptr && cache.get(b) == nullptr);
        CHECK(cache.getStats().nEntries == 1);
        cache.release(a);
    }

    std::printf("a render device reset empties the cache; old handles are harmless\n");
    {
        g_nEpoch = 0;
        TextCache cache(makeText, [] { return g_nEpoch; });
        SDL_Texture* pOld = nullptr;
        TextCache::Handle hOld = cache.acquire("F", 10, "text", 0, &pOld);
        TextCache::Handle hOther = cache.acquire("F", 10, "other", 0, nullptr);
        cache.release(hOther);
        int nCalls = g_nFactoryCalls;

        g_nEpoch = 1;                                                               // the device was reset
        SDL_Texture* pNew = nullptr;
        TextCache::Handle hNew = cache.acquire("F", 10, "text", 0, &pNew);          // flushes, then makes it again
        CHECK(g_nFactoryCalls == nCalls + 1);
        CHECK(hNew != hOld);                                                        // a handle is never used twice
        CHECK(cache.get(hOld) == nullptr && cache.get(hOther) == nullptr);
        CHECK(cache.getStats().nEntries == 1);

        cache.release(hOld);                                                        // the stale holder gives its reference back
        CHECK(cache.getStats().nInUse == 1);                                        // the new entry did not lose its reference
        cache.trimUnused();
        CHECK(cache.get(hNew) == pNew && pNew != nullptr);
        cache.release(hNew);
    }

    std::printf("a text that can not be made\n");
    {
        TextCache cache(makeText);
        g_bFactoryFails = true;
        int nCalls = g_nFactoryCalls;
        SDL_Texture* p = reinterpret_cast<SDL_Texture*>(1);
        CHECK(cache.acquire("F", 10, "x", 0, &p) == 0 && p == nullptr);
        CHECK(cache.acquire("F", 10, "x", 0, &p) == 0);
        CHECK(g_nFactoryCalls == nCalls + 2);                                       // nothing is cached for a failure
        CHECK(cache.getStats().nEntries == 0);
        g_bFactoryFails = false;
        CHECK(cache.acquire("F", 10, "x", 0, &p) != 0 && p != nullptr);
    }

    std::printf("random use: the numbers add up\n");
    {
        TextCache cache(makeText, nullptr, 8, 20000);
        std::mt19937 rng(5);
        std::vector<TextCache::Handle> vecHeld;
        for (int i = 0; i < 4000; i++)
        {
            if (vecHeld.empty() || rng() % 2 == 0)
            {
                TextCache::Handle h = cache.acquire("F", 10 + (int)(rng() % 2), std::string(1 + rng() % 12, (char)('a' + rng() % 3)), 0, nullptr);
                CHECK(h != 0);
                vecHeld.push_back(h);
            }
            else
            {
                size_t k = rng() % vecHeld.size();
                cache.release(vecHeld[k]);
                vecHeld.erase(vecHeld.begin() + k);
            }
            TextCache::Stats s = cache.getStats();
            if (s.nEntries - s.nInUse > 8) { CHECK(false); break; }                 // the unused entries stay in budget
        }
        for (TextCache::Handle h : vecHeld) cache.release(h);
        TextCache::Stats s = cache.getStats();
        CHECK(s.nInUse == 0 && s.nEntries <= 8 && s.nBytes <= 20000);
        CHECK(s.nHits > 0 && s.nMisses > 0);
    }

    SDL_DestroyRenderer(g_pRenderer);
    SDL_DestroyWindow(pWindow);
    SDL_Quit();
    std::printf("\n%d checks, %d failed\n", g_n, g_bad);
    return g_bad == 0 ? 0 : 1;
}

#endif // TEXT_CACHE_TEST
