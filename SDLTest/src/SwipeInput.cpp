#include "SwipeInput.h"
#include "InputManager.h"
#include <cmath>

SwipeInput::SwipeInput(SpriteRenderer* pSprite, float fSwipeDistance) : AComponent("SwipeInput", ComponentType::SCRIPT)
{
	this->pSprite = pSprite;
	this->fSwipeDistance = fSwipeDistance;
	this->nFingerId = 0;
	this->bTracking = false;
	this->pressPos = Vector2D(0.0f, 0.0f);
	this->bPressed = false;
	this->bSwiped = false;
	this->vecSwipeDirection = Vector2D(0.0f, 0.0f);
}

SwipeInput::~SwipeInput()
{

}

void SwipeInput::perform()
{
	// a press or a swipe only counts in the frame it happens
	this->bPressed = false;
	this->bSwiped = false;

	if (!this->pSprite) return;

	InputManager* pInput = InputManager::getInstance();
	float x = 0.0f, y = 0.0f;

	if (pInput->isAnyPressInRect(this->pSprite->getRect(), &this->nFingerId) &&
		pInput->getPressPosition(this->nFingerId, x, y))
	{
		this->pressPos = Vector2D(x, y);
		this->bTracking = true;
		this->bPressed = true;
	}

	if (!this->bTracking) return;

	const bool bHeld = pInput->getFingerPosition(this->nFingerId, x, y);
	// a quick flick is already released, a canceled touch has neither position
	if (!bHeld && !pInput->getReleasePosition(this->nFingerId, x, y))
	{
		this->bTracking = false;
		return;
	}

	const float dx = x - this->pressPos.x;
	const float dy = y - this->pressPos.y;

	if (dx * dx + dy * dy >= this->fSwipeDistance * this->fSwipeDistance)
	{
		// the longer way decides the direction
		if (std::abs(dx) >= std::abs(dy))
			this->vecSwipeDirection = Vector2D(dx > 0.0f ? 1.0f : -1.0f, 0.0f);
		else
			this->vecSwipeDirection = Vector2D(0.0f, dy > 0.0f ? 1.0f : -1.0f);

		this->bSwiped = true;
		this->bTracking = false;
	}
	else if (!bHeld)
	{
		this->bTracking = false;
	}
}

bool SwipeInput::consumePress()
{
	const bool bResult = this->bPressed;
	this->bPressed = false;
	return bResult;
}

bool SwipeInput::consumeSwipe(Vector2D& vecDirection)
{
	if (!this->bSwiped) return false;

	this->bSwiped = false;
	vecDirection = this->vecSwipeDirection;
	return true;
}

void SwipeInput::cancel()
{
	this->bTracking = false;
	this->bSwiped = false;
}
