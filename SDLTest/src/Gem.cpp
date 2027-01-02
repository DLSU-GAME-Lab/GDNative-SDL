#include "Gem.h"
#include "GemSwapper.h"
#include "TweenAnimator.h"
#include "GemManager.h"
#include "TextureManager.h"
#include "SpriteRenderer.h"
#include "Sprite.h"
#include "SwipeInput.h"
#include <cstdlib>

// texture key of a gem type, crates show State_3..1 (CRATE_0..2) as they take damage
// and fall back to the plain "Crate" art while the state art isn't loaded
static std::string getTextureKey(GemType EType)
{
	const std::string textures[]{ "White", "Red", "Yellow", "Green", "Blue", "Purple", "BombS",
		"Large_Bomb", "HorizontalBonus", "VerticalBonus", "ColorBonus" };
	int typeIndex = static_cast<int>(EType);
	int crateIndex = static_cast<int>(GemType::CRATE_0);

	if (typeIndex >= crateIndex)
	{
		int nOffset = typeIndex - crateIndex;
		if (nOffset > 2) nOffset = 2;
		int nState = 3 - nOffset;
		std::string strState = "State_" + std::to_string(nState);
		return TextureManager::getInstance()->get(strState) ? strState : "Crate";
	}

	return textures[typeIndex];
}

Gem::Gem(std::string strName, GemType EType) : AGameObject(strName)
{
	this->EType = EType;
	this->pTween = NULL;
	this->pSprite = NULL;
	this->r = 0;
	this->c = 0;
	this->nRopes = 0;
	this->pRope = NULL;
}

Gem::~Gem()
{

}

void Gem::initialize()
{
	SpriteRenderer* pRenderer = new SpriteRenderer(getTextureKey(this->EType));
	this->pSprite = pRenderer;
	this->attachComponent(pRenderer);

	SwipeInput* pInput = new SwipeInput(pRenderer, GemManager::getInstance()->getSwipeDistance());
	this->attachComponent(pInput);

	GemSwapper* pSwapper = new GemSwapper(pInput);
	this->attachComponent(pSwapper);

	this->pTween = new TweenAnimator();
	this->pTween->addListener(this);
	this->attachComponent(pTween);

	// the sweeps are spread out at random
	const float fSpeed = 0.45f;
	const float fCooldown = 5.0f;
	float fOffset = (rand() % 1000) / 1000.0f * (1.0f / fSpeed + fCooldown);
	pRenderer->setShimmerTiming(fSpeed, fCooldown, fOffset);

	this->applyAppearance();
}

// texture and shimmer follow the gem type, gems shimmer only when their art has a
// normal map loaded as "<texture>_Normal" (and optionally a mask as "<texture>_Mask")
void Gem::applyAppearance()
{
	std::string strTexture = getTextureKey(this->EType);
	this->pSprite->setTextureKey(strTexture);

	this->pSprite->setShimmerFromTexture(strTexture);
}

void Gem::onAnimationFinished()
{
	GemManager::getInstance()->onGemAnimationFinished(this);
}

GemType Gem::getType() const
{
	return this->EType;
}

void Gem::setType(GemType EType)
{
	this->EType = EType;
	if (this->pSprite) this->applyAppearance();   // e.g. a damaged crate swaps its state art
}

Uint8 Gem::getRopes() const
{
	return this->nRopes;
}

// ties both ropes on, drawn over the gem; fSize is how wide they are on screen
void Gem::addRopes(float fSize)
{
	if (this->pRope != NULL) return;

	Sprite* pOverlay = new Sprite(this->strName + "_Rope", "rope_state_2", Vector2D(0, 0), Vector2D(1, 1), 0.0f, false);
	pOverlay->setIsScreenObject(this->getIsScreenObject());
	this->attachChild(pOverlay);
	this->pRope = pOverlay;
	this->nRopes = 2;

	SpriteRenderer* pRenderer = (SpriteRenderer*)pOverlay->findComponentByName("SpriteRenderer");
	pRenderer->setShimmerFromTexture("rope_state_2");

	// the scale is on top of the gem's own scale
	float fTexWidth = 0.0f;
	float fTexHeight = 0.0f;
	if (pRenderer->getTexture() != NULL && SDL_GetTextureSize(pRenderer->getTexture(), &fTexWidth, &fTexHeight))
	{
		float fScale = fSize / (fTexWidth * this->getScale().x);
		pOverlay->setLocalScale(Vector2D(fScale, fScale));
	}
}

void Gem::cutRope()
{
	if (this->nRopes == 0) return;

	if (--this->nRopes == 0)
	{
		this->pRope->setEnabled(false);
		return;
	}

	SpriteRenderer* pRenderer = (SpriteRenderer*)this->pRope->findComponentByName("SpriteRenderer");
	pRenderer->setTextureKey("rope_state_1");
	pRenderer->setShimmerFromTexture("rope_state_1");
}

bool Gem::isLocked() const
{
	return isCrate(this->EType) || this->nRopes > 0;
}

Uint8 Gem::getRow() const
{
	return this->r;
}

Uint8 Gem::getCol() const
{
	return this->c;
}

void Gem::setGridPosition(Uint8 r, Uint8 c)
{
	this->r = r;
	this->c = c;
}

TweenAnimator* Gem::getTweenAnimator() const
{
	return this->pTween;
}