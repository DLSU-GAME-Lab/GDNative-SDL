#include "ButtonInput.h"
#include "CameraManager.h"

bool ButtonInput::contains(Vector2D inputPos) const
{
    if (!this->pSprite) return false;

    SDL_FRect spriteRect = this->pSprite->getRect();
    SDL_FRect pointRect = { inputPos.x, inputPos.y, 1, 1 };

    return SDL_HasRectIntersectionFloat(&spriteRect, &pointRect);
}

bool ButtonInput::contains() const
{
    if (!this->pSprite) return false;

    SDL_FRect spriteRect = this->pSprite->getRect();
    SDL_FRect pointRect = { this->mousePos.x, this->mousePos.y, 1, 1 };

    return SDL_HasRectIntersectionFloat(&spriteRect, &pointRect);
}

ButtonInput::ButtonInput(SpriteRenderer* pSprite) : AGeneralInput("ButtonInput")
{
    this->pSprite = pSprite;
    this->bHolding = false;
    this->bDragging = false;
    this->bClicked = false;
    this->bRightClick = false;
    this->bLefttClick = false;
}

ButtonInput::~ButtonInput()
{

}

void ButtonInput::onAttach()
{

}

void ButtonInput::perform()
{
    // mouse events that SDL adds for a touch are left out, and so are the touch events it adds for a mouse
    if (this->isFingerEvent())
    {
        if (eEvent->tfinger.touchID == SDL_MOUSE_TOUCHID) return;
    }
    else if (this->isTouchMouseEvent()) return;

    if (eEvent->type == SDL_EVENT_WINDOW_FOCUS_LOST)
    {
        this->releaseHold();
        return;
    }

    SDL_FingerID pointer = 0; // 0 is the mouse
    Uint8 button = SDL_BUTTON_LEFT; // default for touch
    bool isPress = false;
    bool isRelease = false;

    switch (eEvent->type)
    {
    case SDL_EVENT_MOUSE_MOTION:
        break;

    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        button = eEvent->button.button;
        isPress = eEvent->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        isRelease = !isPress;
        break;

    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_CANCELED:
        pointer = eEvent->tfinger.fingerID;
        isPress = eEvent->type == SDL_EVENT_FINGER_DOWN;
        isRelease = eEvent->type == SDL_EVENT_FINGER_UP;
        break;

    default:
        return;
    }

    // Use logical coords converted by AGeneralInput
    const Vector2D inputPos(this->logicalX, this->logicalY);

    // while pressed, only that pointer drives the button (a new press on the button takes over)
    if (this->bPressed && pointer != this->pressPointer && !(isPress && this->contains(inputPos))) return;

    if (eEvent->type == SDL_EVENT_FINGER_CANCELED)
    {
        this->releaseHold();
        return;
    }

    // hover handling (will set dragging if holding)
    this->onMouseHovered(inputPos);

    if (isPress && this->contains(inputPos))
    {
        this->bPressed = true;
        this->pressPointer = pointer;
        this->onMouseButtonDown(button);
    }
    else if (isRelease && this->bPressed)
    {
        // a click needs the release to be on the button too
        if (this->contains(inputPos)) this->onMouseButtonUp(button);
        this->releaseHold();
    }
}

void ButtonInput::releaseHold()
{
    this->bPressed = false;
    this->bHolding = false;
    this->bDragging = false;
}

Vector2D ButtonInput::getMousePos() const
{
    return this->mousePos;
}

Vector2D ButtonInput::getMouseWorldPos() const
{
    Camera* cam = CameraManager::getInstance()->getCurrentCamera();
    Vector2D mouseWorldPos = cam->screenToWorldPoint(mousePos);
    return mouseWorldPos;
}

bool ButtonInput::getHolding() const
{
    return this->bHolding;
}

bool ButtonInput::getDragging() const
{
    return this->bDragging;
}

bool ButtonInput::getClicked() const
{
    return this->bClicked;
}

void ButtonInput::setClicked(bool bClicked)
{
    this->bClicked = bClicked;
}

bool ButtonInput::isRightClick()
{
    return this->bRightClick;
}

void ButtonInput::setRightClick(bool bRightClick)
{
    this->bRightClick = bRightClick;
}

bool ButtonInput::isLeftClick()
{
    return this->bLefttClick;
}

void ButtonInput::setLeftClick(bool bLeftClick)
{
    this->bLefttClick = bLeftClick;
}

bool ButtonInput::isFingerEvent() const
{
    return eEvent->type == SDL_EVENT_FINGER_DOWN ||
        eEvent->type == SDL_EVENT_FINGER_UP ||
        eEvent->type == SDL_EVENT_FINGER_MOTION ||
        eEvent->type == SDL_EVENT_FINGER_CANCELED;
}

bool ButtonInput::isTouchMouseEvent() const
{
    bool bTouch = false;
    if (eEvent->type == SDL_EVENT_MOUSE_MOTION)
        bTouch = eEvent->motion.which == SDL_TOUCH_MOUSEID;
    else if (eEvent->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
        eEvent->type == SDL_EVENT_MOUSE_BUTTON_UP)
        bTouch = eEvent->button.which == SDL_TOUCH_MOUSEID;

    if (!bTouch) return false;

    // without a touch device it is a real mouse reported as touch (a touchpad, a remote desktop)
    int nDevices = 0;
    SDL_free(SDL_GetTouchDevices(&nDevices));
    return nDevices > 0;
}

void ButtonInput::onMouseHovered(Vector2D mousePos)
{
    this->mousePos = mousePos;
    if (this->bHolding) this->bDragging = true;
    else this->bDragging = false;
}

void ButtonInput::onMouseButtonDown(Uint8 mouseButton)
{
    this->bHolding = true;

}

void ButtonInput::onMouseButtonUp(Uint8 mouseButton)
{
    this->bHolding = false;
    this->bDragging = false;
    this->bClicked = true;
    if (mouseButton == SDL_BUTTON_RIGHT)
    {
        this->bRightClick = true;
    }
    else if (mouseButton == SDL_BUTTON_LEFT)
    {
        this->bLefttClick = true;
    }

}