#pragma once
#include "AGeneralInput.h"
#include "SpriteRenderer.h"

class ButtonInput : public AGeneralInput
{
private:
	SpriteRenderer* pSprite;
	Vector2D mousePos;

	bool bHolding;
	bool bDragging;
	bool bClicked;
	bool bRightClick;
	bool bLefttClick;

	Vector2D pressPos;
	float fSwipeDistance;
	bool bSwiped;
	Vector2D vecSwipeDirection;
	bool bFingerSeen;
	Uint64 nLastFingerTicks;

public:
	ButtonInput(SpriteRenderer* pSprite);
	~ButtonInput();

	void onAttach() override;
	void perform() override;

	Vector2D getMousePos() const;
	Vector2D getMouseWorldPos() const;
	bool getHolding() const;
	bool getDragging() const;
	bool getClicked() const;
	void setClicked(bool bClicked);
	bool isRightClick();
	void setRightClick(bool bRightClick);
	bool isLeftClick();
	void setLeftClick(bool bLeftClick);

	// swipe: with a distance set, a press that moves that far from where it started is a swipe instead
	// of a click, and a click needs the press to start on the button. 0 (the default) leaves the button as it was.
	void setSwipeDistance(float fSwipeDistance);
	Vector2D getPressPos() const;

	// true once per swipe; the direction is (1, 0), (-1, 0), (0, 1) or (0, -1) on the screen
	bool consumeSwipe(Vector2D& vecDirection);

private:
	virtual void onMouseHovered(Vector2D mousePos);
	virtual void onMouseButtonDown(Uint8 mouseButton);
	virtual void onMouseButtonUp(Uint8 mouseButton);

	void performSwipe(Vector2D inputPos, Uint8 button);
	void checkSwipe(Vector2D inputPos);
	bool isFingerEvent() const;
	bool isTouchMouseEvent() const;

	bool contains() const;
    bool contains(Vector2D inputPos) const;
};

