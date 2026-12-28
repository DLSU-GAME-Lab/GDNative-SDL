#pragma once
#include "SDL3/SDL.h"
static bool showWidgets = false;
static float gameHeight = 1080;
static float gameWidth = 608;
static int gameFPS = 60;
static int frameDelay = 1000 / gameFPS;
static bool useGPURenderer = true;
// false turns MetricsManager into a no-op: no sampling, no CSV, nothing in the "Performance Metrics" window
static bool enableMetrics = true;
// warm the resources of the next scene in the background while one is showing (ResourceGroup::prefetchAsync)
static bool enablePrefetch = true;
// no prefetch while the process uses more than this many MB of memory (0 = no limit)
static int prefetchMaxProcessMB = 0;
// false = the inventory is not loaded or saved, so it starts empty every time the game is booted
static bool enableSaves = true;
// true writes to the log how a swipe on the gems is read and why one was ignored (SDL_Log), for finding input problems
static bool debugSwipe = true;
static SDL_Color colorBlack{ 0,0,0,255 };
static SDL_Color colorWhite{ 255,255,255,255 };
static SDL_Color colorRed{ 255,0,0,255 };
static SDL_Color colorYellow{ 255,255,0,255 };
static SDL_Color colorBlue{ 0,0,255,255 };
static SDL_Color colorCyan{ 0,255,255,255 };
static SDL_Color colorPurple{ 128,0,128,255 };