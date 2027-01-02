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

	bool bPressed = false; // a press that started on this button is still held
	SDL_FingerID pressPointer = 0; // finger that pressed it, 0 is the mouse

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

private:
	virtual void onMouseHovered(Vector2D mousePos);
	virtual void onMouseButtonDown(Uint8 mouseButton);
	virtual void onMouseButtonUp(Uint8 mouseButton);

	void releaseHold();
	bool isFingerEvent() const;
	bool isTouchMouseEvent() const;

	bool contains() const;
    bool contains(Vector2D inputPos) const;
};

