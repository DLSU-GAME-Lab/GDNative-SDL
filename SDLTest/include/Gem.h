#pragma once
#include "AGameObject.h"
#include "EnumGemType.h"
#include "TweenAnimator.h"
#include "IAnimatorListener.h"

class SpriteRenderer;

class Gem : public AGameObject, public IAnimatorListener
{
private:
	GemType EType;
	TweenAnimator* pTween;
	SpriteRenderer* pSprite;

	Uint8 r;
	Uint8 c;

	Uint8 nRopes;
	AGameObject* pRope;    // the rope overlay, a child of the gem so it moves with it

	void applyAppearance();

public:
	Gem(std::string strName, GemType EType);
	~Gem();

	void initialize() override;
	void onAnimationFinished() override;

	GemType getType() const;
	void setType(GemType EType);
	Uint8 getRopes() const;
	void addRopes(float fSize);
	void cutRope();
	bool isLocked() const;    // a crate or a roped gem cannot be swapped and does not fall
	Uint8 getRow() const;
	Uint8 getCol() const;
	void setGridPosition(Uint8 r, Uint8 c);
	TweenAnimator* getTweenAnimator() const;
};