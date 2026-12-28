#include "ButtonInput.h"
#include "CameraManager.h"
#include "Settings.h"
#include "AGameObject.h"
#include <cmath>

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
    this->pressPos = Vector2D(0.0f);
    this->fSwipeDistance = 0.0f;
    this->bSwiped = false;
    this->vecSwipeDirection = Vector2D(0.0f);
    this->bFingerSeen = false;
    this->nLastFingerTicks = 0;
}

ButtonInput::~ButtonInput()
{

}

void ButtonInput::onAttach()
{

}

void ButtonInput::perform()
{
    // a button that reads swipes follows a touch through its finger events, so the mouse events SDL adds
    // for the same touch are left out
    if (this->fSwipeDistance > 0.0f)
    {
        if (this->isFingerEvent())
        {
            this->bFingerSeen = true;
            this->nLastFingerTicks = SDL_GetTicks();
        }
        else if (this->isTouchMouseEvent())
        {
            static int nDropped = 0;
            if (debugSwipe && nDropped++ < 3) SDL_Log("[Swipe] a mouse event that comes with a touch was left out");
            return;
        }
    }

    Vector2D inputPos;
    bool hasInput = false;
    Uint8 button = SDL_BUTTON_LEFT; // default for touch

    // Handle mouse events (for desktop testing)
    if (eEvent->type == SDL_EVENT_MOUSE_MOTION)
    {
        inputPos = Vector2D(eEvent->motion.x, eEvent->motion.y);
        hasInput = true;
        this->onMouseHovered(inputPos);
    }
    else if (eEvent->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
             eEvent->type == SDL_EVENT_MOUSE_BUTTON_UP)
    {
        inputPos = Vector2D(eEvent->button.x, eEvent->button.y);
        button = eEvent->button.button;
        hasInput = true;
    }
        // Handle touch events (for Android)
    else if (eEvent->type == SDL_EVENT_FINGER_MOTION)
    {
        // Convert normalized coordinates (0.0-1.0) to logical coordinates
        Vector2D windowSize = CameraManager::getInstance()->getWindowSize();
        Vector2D offset = CameraManager::getInstance()->getLetterboxOffset();
        Vector2D size = CameraManager::getInstance()->getLetterboxScale();
        Vector2D physical = CameraManager::getInstance()->getActualWindowSize();

        float physX = eEvent->tfinger.x * physical.x;
        float physY = eEvent->tfinger.y * physical.y;

        float logicalX = (physX - offset.x) / size.x * windowSize.x;
        float logicalY = (physY - offset.y) / size.y * windowSize.y;

        inputPos = Vector2D(logicalX, logicalY);
        hasInput = true;
        this->onMouseHovered(inputPos);
                SDL_Log("Contains check - finger:(%.1f,%.1f) rect:(%.1f,%.1f,%.1f,%.1f)",
            inputPos.x, inputPos.y,
            this->pSprite->getRect().x,
            this->pSprite->getRect().y,
            this->pSprite->getRect().w,
            this->pSprite->getRect().h);
    }
    else if (eEvent->type == SDL_EVENT_FINGER_DOWN ||
             eEvent->type == SDL_EVENT_FINGER_UP)
    {
        // Convert normalized coordinates (0.0-1.0) to logical coordinates
        Vector2D windowSize = CameraManager::getInstance()->getWindowSize();
        Vector2D offset = CameraManager::getInstance()->getLetterboxOffset();
        Vector2D size = CameraManager::getInstance()->getLetterboxScale();
        Vector2D physical = CameraManager::getInstance()->getActualWindowSize();

        float physX = eEvent->tfinger.x * physical.x;
        float physY = eEvent->tfinger.y * physical.y;

        float logicalX = (physX - offset.x) / size.x * windowSize.x;
        float logicalY = (physY - offset.y) / size.y * windowSize.y;

        inputPos = Vector2D(logicalX, logicalY);
        hasInput = true;
        SDL_Log("Contains check - finger:(%.1f,%.1f) rect:(%.1f,%.1f,%.1f,%.1f)",
            inputPos.x, inputPos.y,
            this->pSprite->getRect().x,
            this->pSprite->getRect().y,
            this->pSprite->getRect().w,
            this->pSprite->getRect().h);
    }

    if (!hasInput) return;

    if (this->fSwipeDistance > 0.0f)
    {
        this->performSwipe(inputPos, button);
        return;
    }

    // Update mouse position for hover
    if (eEvent->type == SDL_EVENT_MOUSE_MOTION ||
        eEvent->type == SDL_EVENT_FINGER_MOTION)
    {
        this->onMouseHovered(inputPos);
    }

    // Handle button/touch down and up if position is within bounds
    if (this->contains(inputPos))
    {
        if (eEvent->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
            eEvent->type == SDL_EVENT_FINGER_DOWN)
        {
            this->onMouseButtonDown(button);
        }
        else if (eEvent->type == SDL_EVENT_MOUSE_BUTTON_UP ||
                 eEvent->type == SDL_EVENT_FINGER_UP)
        {
            this->onMouseButtonUp(button);
        }
    }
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

void ButtonInput::setSwipeDistance(float fSwipeDistance)
{
	this->fSwipeDistance = fSwipeDistance;
}

Vector2D ButtonInput::getPressPos() const
{
	return this->pressPos;
}

bool ButtonInput::consumeSwipe(Vector2D& vecDirection)
{
	if (!this->bSwiped) return false;

	this->bSwiped = false;
	vecDirection = this->vecSwipeDirection;
	return true;
}

// the press logic of a button that reads swipes: a click needs the press to start on the button,
// a press that moves far enough is a swipe, and letting go anywhere ends the press
void ButtonInput::performSwipe(Vector2D inputPos, Uint8 button)
{
	this->mousePos = inputPos;

	if (eEvent->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
		eEvent->type == SDL_EVENT_FINGER_DOWN)
	{
		if (this->contains(inputPos))
		{
			this->pressPos = inputPos;
			this->bSwiped = false;
			this->onMouseButtonDown(button);
			if (debugSwipe) SDL_Log("[Swipe] press on %s at (%.0f, %.0f), a swipe is %.0f", this->pOwner->getName().c_str(), inputPos.x, inputPos.y, this->fSwipeDistance);
		}
	}
	else if (eEvent->type == SDL_EVENT_MOUSE_MOTION ||
		eEvent->type == SDL_EVENT_FINGER_MOTION)
	{
		this->checkSwipe(inputPos);
	}
	else if (eEvent->type == SDL_EVENT_MOUSE_BUTTON_UP ||
		eEvent->type == SDL_EVENT_FINGER_UP)
	{
		if (this->bHolding)
		{
			this->checkSwipe(inputPos);

			// still holding means it did not go far: letting go on the button is a click
			if (this->bHolding && this->contains(inputPos))
			{
				this->onMouseButtonUp(button);
				if (debugSwipe) SDL_Log("[Swipe] release on %s: a click", this->pOwner->getName().c_str());
			}
			else if (this->bHolding && debugSwipe)
			{
				SDL_Log("[Swipe] release off %s without a swipe: nothing", this->pOwner->getName().c_str());
			}
		}

		this->bHolding = false;
		this->bDragging = false;
	}
}

// a press that has moved far enough from where it started becomes a swipe, the longer way decides the direction
void ButtonInput::checkSwipe(Vector2D inputPos)
{
	if (!this->bHolding) return;

	Vector2D vecMoved = inputPos - this->pressPos;
	if (vecMoved.SqrMagnitude() < this->fSwipeDistance * this->fSwipeDistance) return;

	if (std::abs(vecMoved.x) >= std::abs(vecMoved.y))
		this->vecSwipeDirection = Vector2D(vecMoved.x > 0.0f ? 1.0f : -1.0f, 0.0f);
	else
		this->vecSwipeDirection = Vector2D(0.0f, vecMoved.y > 0.0f ? 1.0f : -1.0f);

	this->bSwiped = true;
	this->bHolding = false;
	this->bDragging = false;
	if (debugSwipe) SDL_Log("[Swipe] %s swiped (%.0f, %.0f) after moving %.0f", this->pOwner->getName().c_str(), this->vecSwipeDirection.x, this->vecSwipeDirection.y, std::sqrt(vecMoved.SqrMagnitude()));
}

bool ButtonInput::isFingerEvent() const
{
	return eEvent->type == SDL_EVENT_FINGER_DOWN ||
		eEvent->type == SDL_EVENT_FINGER_UP ||
		eEvent->type == SDL_EVENT_FINGER_MOTION;
}

// a mouse event that SDL made out of a touch comes right after a finger event; a mouse that is reported as a touch
// without any finger events (a touchpad, a remote desktop) is a real mouse
bool ButtonInput::isTouchMouseEvent() const
{
	bool bTouch = false;
	if (eEvent->type == SDL_EVENT_MOUSE_MOTION)
		bTouch = eEvent->motion.which == SDL_TOUCH_MOUSEID;
	else if (eEvent->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
		eEvent->type == SDL_EVENT_MOUSE_BUTTON_UP)
		bTouch = eEvent->button.which == SDL_TOUCH_MOUSEID;

	return bTouch && this->bFingerSeen && SDL_GetTicks() - this->nLastFingerTicks < 1000;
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
