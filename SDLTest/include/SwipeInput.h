#pragma once
#include "AComponent.h"
#include "SpriteRenderer.h"
#include "Vector2D.h"

// Reads a swipe or drag that starts on a sprite, with a finger or the mouse.
class SwipeInput : public AComponent
{
private:
	SpriteRenderer* pSprite;
	float fSwipeDistance;

	Uint64 nFingerId;    // the finger being followed
	bool bTracking;
	Vector2D pressPos;

	bool bPressed;
	bool bSwiped;
	Vector2D vecSwipeDirection;

public:
	SwipeInput(SpriteRenderer* pSprite, float fSwipeDistance);
	~SwipeInput();

	void perform() override;

	// true once, in the frame a press starts on the sprite
	bool consumePress();
	// true once per swipe; the direction is (1, 0), (-1, 0), (0, 1) or (0, -1) on the screen
	bool consumeSwipe(Vector2D& vecDirection);
	// stops following the current press, it cannot become a swipe any more
	void cancel();
};
