#pragma once
#include <SDL3/SDL.h>

// ---------------------------------------------------------------------------
// LoadingOverlay: the progress bar drawn over an empty screen while SceneManager loads
// a scene in the background. Nothing is drawn for a load that is quick: the bar only
// appears once the load has taken SHOW_AFTER_MS, so a fast switch does not flash it.
// The game calls draw() from its drawOverlay(), which Runner draws last.
// ---------------------------------------------------------------------------
class LoadingOverlay
{
public:
    // a load shorter than this shows nothing
    static constexpr Uint64 SHOW_AFTER_MS = 200;

    static void draw(SDL_Renderer* pRenderer);
};
