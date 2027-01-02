#include "InputManager.h"
#include "CameraManager.h"
#include "RendererContext.h"

InputManager* InputManager::P_SHARED_INSTANCE = nullptr;

void InputManager::initialize()
{
    if (!P_SHARED_INSTANCE)
    {
        P_SHARED_INSTANCE = new InputManager();
    }
}

void InputManager::destroy()
{
    delete P_SHARED_INSTANCE;
    P_SHARED_INSTANCE = nullptr;
}

InputManager* InputManager::getInstance()
{
    return P_SHARED_INSTANCE;
}

void InputManager::setLogicalSize(float x, float y)
{
    logicalX = x;
    logicalY = y;
}

void InputManager::processEvents(SDL_Event* e)
{
    switch (e->type)
    {

    case SDL_EVENT_KEY_DOWN:
    {
        if (e->tfinger.touchID == SDL_MOUSE_TOUCHID) break; // mouse is handled by the mouse cases
        if (!this->activeKeySet.contains(e->key.scancode) && !e->key.repeat)
        {
            this->activeKeySet.insert(e->key.scancode);
            this->frameKeySet.insert(e->key.scancode);
            this->frame++;
            if (debugKeyboard) SDL_Log("Key Down: %c, %ld", e->key.key, frame);
        }
        break;
    }

    case SDL_EVENT_KEY_UP:
    {
        if (this->activeKeySet.contains(e->key.scancode))
        {
            this->activeKeySet.erase(e->key.scancode);
            this->frame++;
            if (debugKeyboard) SDL_Log("Key Up: %c", e->key.key);
        }
        break;
    }

    case SDL_EVENT_FINGER_DOWN:
    {
        activeTouchMap[e->tfinger.fingerID] = e->tfinger;
        framePresses.push_back(e->tfinger);
        if (debugTouches) {
            SDL_Log("[InputManager] Finger down: ID=%" SDL_PRIu64 " at (%.2f, %.2f) with pressure %.2f",
                e->tfinger.fingerID, e->tfinger.x, e->tfinger.y, e->tfinger.pressure);
        }
        break;
    }

    case SDL_EVENT_FINGER_MOTION:
    {
        if (e->tfinger.touchID == SDL_MOUSE_TOUCHID) break;
        activeTouchMap[e->tfinger.fingerID] = e->tfinger;
        if (debugTouches) {
            SDL_Log("[InputManager] Finger motion: ID=%" SDL_PRIu64 " at (%.2f, %.2f) with pressure %.2f",
                e->tfinger.fingerID, e->tfinger.x, e->tfinger.y, e->tfinger.pressure);
        }
        break;
    }

    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
    {
        if (e->type == SDL_EVENT_FINGER_UP) frameReleases.push_back(e->tfinger);
        activeTouchMap.erase(e->tfinger.fingerID);
        if (debugTouches) {
            SDL_Log("[InputManager] Finger up/canceled: ID=%" SDL_PRIu64, e->tfinger.fingerID);
        }
        break;
    }

    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    {
        // skip mouse events that SDL creates from touches
        if (isTouchMouse(e->button.which) || e->button.button != SDL_BUTTON_LEFT) break;
        setMousePointer(e->button.x, e->button.y);
        if (isFingerActive(MOUSE_POINTER_ID)) framePresses.push_back(activeTouchMap[MOUSE_POINTER_ID]);
        break;
    }

    case SDL_EVENT_MOUSE_MOTION:
    {
        // only follow the mouse while the left button is held
        if (isTouchMouse(e->motion.which) || !isFingerActive(MOUSE_POINTER_ID)) break;
        setMousePointer(e->motion.x, e->motion.y);
        break;
    }

    case SDL_EVENT_MOUSE_BUTTON_UP:
    {
        if (isTouchMouse(e->button.which) || e->button.button != SDL_BUTTON_LEFT) break;

        if (isFingerActive(MOUSE_POINTER_ID))
        {
            setMousePointer(e->button.x, e->button.y);
            frameReleases.push_back(activeTouchMap[MOUSE_POINTER_ID]);
        }

        activeTouchMap.erase(MOUSE_POINTER_ID);
        break;
    }

    default:
        break;
    }
}

bool InputManager::isKeyDown(const SDL_Scancode& key) const
{
    bool isKeyDown = this->activeKeySet.contains(key);
    return isKeyDown;
}

bool InputManager::isKeyPressed(const SDL_Scancode& key) const
{
    return this->frameKeySet.contains(key);
}

bool InputManager::isMouseButtonDown(Uint8 button) const
{
    SDL_MouseButtonFlags mouseState = SDL_GetMouseState(nullptr, nullptr);
    return (mouseState & SDL_BUTTON_MASK(button)) != 0;
}

bool InputManager::getMousePosition(float& outX, float& outY) const
{
    SDL_GetMouseState(&outX, &outY);
    return true;
}

bool InputManager::hasActiveTouches() const
{
    return !activeTouchMap.empty();
}

int InputManager::getActiveTouchCount() const
{
    return static_cast<int>(activeTouchMap.size());
}

bool InputManager::isFingerActive(Uint64 fingerId) const
{
    return activeTouchMap.find(fingerId) != activeTouchMap.end();
}

bool InputManager::getFingerPosition(Uint64 fingerId, float& outX, float& outY) const
{
    auto it = activeTouchMap.find(fingerId);
    if (it == activeTouchMap.end())
    {
        return false;
    }

    Vector2D windowPos = rawToScreenPosition(it->second.x, it->second.y);

    outX = windowPos.x;
    outY = windowPos.y;
    return true;
}

bool InputManager::getFingerRawPosition(Uint64 fingerId, float &outX, float &outY) const {
    auto it = activeTouchMap.find(fingerId);
    if (it == activeTouchMap.end())
    {
        return false;
    }

    outX = toLogicalX(it->second.x);
    outY = toLogicalY(it->second.y);
    return true;
}

bool InputManager::isAnyFingerInRect(SDL_FRect fRect, Uint64& fingerId) const
{
    for (auto touch : getActiveTouches())
    {
        Vector2D windowPos = rawToScreenPosition(touch.x, touch.y);
        SDL_FPoint point = {windowPos.x, windowPos.y};
        fingerId = touch.fingerID;
        //SDL_Log("Checked finger: %lu at: (%.2f, %.2f) against rect at: (%.2f, %.2f)",
        //        fingerId, windowPos.x, windowPos.y, fRect.x, fRect.y);
        if (SDL_PointInRectFloat(&point, &fRect))
            return true;
    }

    return false;
}

bool InputManager::isAnyPressInRect(SDL_FRect fRect, Uint64* pFingerId) const
{
    for (const auto& press : framePresses)
    {
        Vector2D windowPos = rawToScreenPosition(press.x, press.y);
        SDL_FPoint point = { windowPos.x, windowPos.y };
        if (SDL_PointInRectFloat(&point, &fRect))
        {
            if (pFingerId) *pFingerId = press.fingerID;
            return true;
        }
    }

    return false;
}

bool InputManager::getPressPosition(Uint64 fingerId, float& outX, float& outY) const
{
    for (const auto& press : framePresses)
    {
        if (press.fingerID != fingerId) continue;

        Vector2D windowPos = rawToScreenPosition(press.x, press.y);
        outX = windowPos.x;
        outY = windowPos.y;
        return true;
    }

    return false;
}

bool InputManager::getReleasePosition(Uint64 fingerId, float& outX, float& outY) const
{
    for (const auto& release : frameReleases)
    {
        if (release.fingerID != fingerId) continue;

        Vector2D windowPos = rawToScreenPosition(release.x, release.y);
        outX = windowPos.x;
        outY = windowPos.y;
        return true;
    }

    return false;
}

bool InputManager::isTouchMouse(SDL_MouseID which) const
{
    if (which != SDL_TOUCH_MOUSEID) return false;

    // without a touch device it is a real mouse reported as touch (a touchpad, a remote desktop)
    int count = 0;
    SDL_free(SDL_GetTouchDevices(&count));
    return count > 0;
}

void InputManager::endFrame()
{
    framePresses.clear();
    frameReleases.clear();
    frameKeySet.clear();
}

void InputManager::reset()
{
    activeTouchMap.clear();
    activeKeySet.clear();
    endFrame();
}

std::vector<SDL_TouchFingerEvent> InputManager::getActiveTouches() const
{
    std::vector<SDL_TouchFingerEvent> touches;
    touches.reserve(activeTouchMap.size());

    for (const auto& pair : activeTouchMap)
    {
        touches.push_back(pair.second);
    }

    return touches;
}

float InputManager::toLogicalX(float normalizedX) const
{
    if (logicalX <= 0.0f)
    {
        return normalizedX;
    }
    return normalizedX * logicalX;
}

float InputManager::toLogicalY(float normalizedY) const
{
    if (logicalY <= 0.0f)
    {
        return normalizedY;
    }
    return normalizedY * logicalY;
}

Vector2D InputManager::rawToScreenPosition(float x, float y) const
{
    SDL_Renderer* renderer = RendererContext::getInstance()->getRenderer();
    int w = 0, h = 0;
    SDL_GetWindowSize(SDL_GetRenderWindow(renderer), &w, &h);

    // same space that the sprite rects are drawn in
    float renderX = 0.0f, renderY = 0.0f;
    SDL_RenderCoordinatesFromWindow(renderer, x * w, y * h, &renderX, &renderY);
    return Vector2D(renderX, renderY);
}

void InputManager::setMousePointer(float windowX, float windowY)
{
    SDL_Renderer* renderer = RendererContext::getInstance()->getRenderer();
    int w = 0, h = 0;
    SDL_GetWindowSize(SDL_GetRenderWindow(renderer), &w, &h);
    if (w <= 0 || h <= 0) return;

    // stored like a finger, normalized to the window
    SDL_TouchFingerEvent pointer{};
    pointer.fingerID = MOUSE_POINTER_ID;
    pointer.x = windowX / w;
    pointer.y = windowY / h;
    activeTouchMap[MOUSE_POINTER_ID] = pointer;
}
