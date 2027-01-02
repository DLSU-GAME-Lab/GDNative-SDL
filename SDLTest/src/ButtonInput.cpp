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
	// a button follows a touch through its finger events, so the mouse events SDL adds
// for the same touch are left out, and so are the touch events SDL adds for a mouse
	if (this->isFingerEvent())
	{
		if (eEvent->tfinger.touchID == SDL_MOUSE_TOUCHID) return;
		this->bFingerSeen = true;
		this->nLastFingerTicks = SDL_GetTicks();
	}
	else if (this->isTouchMouseEvent())
	{
		static int nDropped = 0;
		if (debugSwipe && nDropped++ < 3) SDL_Log("[Swipe] a mouse event that comes with a touch was left out");
		return;
	}

	Uint8 button = SDL_BUTTON_LEFT; // default for touch

	switch (eEvent->type)
	{
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
		button = eEvent->button.button;
		break;

	case SDL_EVENT_MOUSE_MOTION:
	case SDL_EVENT_FINGER_MOTION:
	case SDL_EVENT_FINGER_DOWN:
	case SDL_EVENT_FINGER_UP:
		break;

	default:
		return;
	}

	// Use logical coords converted by AGeneralInput
	const Vector2D inputPos(this->logicalX, this->logicalY);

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
