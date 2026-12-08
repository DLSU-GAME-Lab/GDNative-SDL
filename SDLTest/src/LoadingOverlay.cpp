// ---------------------------------------------------------------------------
// Responsibilities: draw the loading bar of a scene load that takes a while.
// ---------------------------------------------------------------------------

#include "LoadingOverlay.h"
#include "SceneManager.h"
#include "Settings.h"
#include <algorithm>

// the bar, in logical (game) coordinates
static const float BAR_WIDTH_RATIO = 0.6f;    // of the game width
static const float BAR_HEIGHT = 14.0f;
static const float BAR_Y_RATIO = 0.88f;       // of the game height

// draw: O(1). Draws over whatever is on the screen, so the colors are opaque enough to read
// on the black the screen has while a scene loads. The renderer's draw state is restored.
void LoadingOverlay::draw(SDL_Renderer* pRenderer)
{
    SceneManager* pScenes = SceneManager::getInstance();
    if (!pScenes || !pScenes->isLoading()) return;
    if (pScenes->getLoadElapsedMs() < SHOW_AFTER_MS) return;

    const float fProgress = std::min(1.0f, std::max(0.0f, pScenes->getLoadProgress()));

    SDL_FRect track;
    track.w = (float)gameWidth * BAR_WIDTH_RATIO;
    track.h = BAR_HEIGHT;
    track.x = ((float)gameWidth - track.w) * 0.5f;
    track.y = (float)gameHeight * BAR_Y_RATIO;

    SDL_FRect fill = track;
    fill.w = track.w * fProgress;

    Uint8 nR, nG, nB, nA;
    SDL_BlendMode blend;
    SDL_GetRenderDrawColor(pRenderer, &nR, &nG, &nB, &nA);
    SDL_GetRenderDrawBlendMode(pRenderer, &blend);

    SDL_SetRenderDrawBlendMode(pRenderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(pRenderer, 255, 255, 255, 60);
    SDL_RenderFillRect(pRenderer, &track);
    SDL_SetRenderDrawColor(pRenderer, 255, 255, 255, 255);
    if (fill.w > 0.0f) SDL_RenderFillRect(pRenderer, &fill);

    SDL_SetRenderDrawBlendMode(pRenderer, blend);
    SDL_SetRenderDrawColor(pRenderer, nR, nG, nB, nA);
}
