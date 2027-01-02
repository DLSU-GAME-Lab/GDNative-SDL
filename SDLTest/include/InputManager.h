#pragma once

#include "SDL3/SDL.h"
#include "Vector2D.h"
#include <unordered_map>
#include <unordered_set>
#include <vector>

class InputManager
{
private:
    typedef std::unordered_map<Uint64, SDL_TouchFingerEvent> TouchMap;
    typedef std::unordered_set<SDL_Scancode> KeySet;


private:
    SDL_Event eEvent{};
    float logicalX = 0.0f;
    float logicalY = 0.0f;
	const bool debugTouches = false; // set to true to log touch events
    const bool debugKeyboard = true; // set to true to log keyboard events
    long frame = 0;
    static constexpr Uint64 MOUSE_POINTER_ID = SDL_MAX_UINT64; // the mouse acts as one extra finger

    TouchMap activeTouchMap; // track active touches by their ID
    KeySet activeKeySet;
    KeySet frameKeySet; // keys pressed this frame
    std::vector<SDL_TouchFingerEvent> framePresses; // presses that started this frame
    std::vector<SDL_TouchFingerEvent> frameReleases; // releases of this frame

    /* * * * * * * * * * * * * * * * * * * * *
     *       SINGLETON-RELATED CONTENT       *
     * * * * * * * * * * * * * * * * * * * * */
private:
    static InputManager* P_SHARED_INSTANCE;

private:
    InputManager() = default;
    InputManager(const InputManager&) = delete;
    InputManager& operator=(const InputManager&) = delete;

public:
    ~InputManager() = default;

    static void initialize();
    static void destroy();
    static InputManager* getInstance();
    /* * * * * * * * * * * * * * * * * * * * */

public:
    void setLogicalSize(float x, float y);

    // Polls all queued SDL events and updates internal input state.
    void processEvents(SDL_Event* eEvent);
    // Clears the presses of this frame, call once after the game has updated.
    void endFrame();
    // Releases everything that is held, for when the app loses focus.
    void reset();

    // Keyboard
    bool isKeyDown(const SDL_Scancode& key) const;
    bool isKeyPressed(const SDL_Scancode& key) const;

    // Mouse
    bool isMouseButtonDown(Uint8 button) const;
    bool getMousePosition(float& outX, float& outY) const;

    // Touch
    bool hasActiveTouches() const;
    int getActiveTouchCount() const;
    bool isFingerActive(Uint64 fingerId) const;
    bool getFingerPosition(Uint64 fingerId, float& outX, float& outY) const;
    bool getFingerRawPosition(Uint64 fingerId, float& outX, float& outY) const;
    bool isAnyFingerInRect(SDL_FRect fRect, Uint64& fingerId) const;
    bool isAnyPressInRect(SDL_FRect fRect, Uint64* pFingerId = nullptr) const;
    std::vector<SDL_TouchFingerEvent> getActiveTouches() const;
    bool getPressPosition(Uint64 fingerId, float& outX, float& outY) const;
    bool getReleasePosition(Uint64 fingerId, float& outX, float& outY) const;

private:
    Vector2D rawToScreenPosition(float x, float y) const;
    void setMousePointer(float windowX, float windowY);
    bool isTouchMouse(SDL_MouseID which) const;
    float toLogicalX(float normalizedX) const;
    float toLogicalY(float normalizedY) const;
};