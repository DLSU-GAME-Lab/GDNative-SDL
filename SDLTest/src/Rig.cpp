#include "Rig.h"
#include "RigRenderer.h"
#include "RigAnimator.h"

Rig::Rig(const std::string& strName, const std::string& strRigKey, Vector2D fVecTranslate, Vector2D fVecScale, float fRot) :
	AGameObject(strName), strRigKey(strRigKey), pRigRenderer(nullptr), pRigAnimator(nullptr)
{
	this->fVecTranslate = fVecTranslate;
	this->fVecScale = fVecScale;
	this->fRot = fRot;
}

void Rig::initialize()
{
	this->pRigRenderer = new RigRenderer(this->strRigKey);
	this->attachComponent((AComponent*)this->pRigRenderer);

	this->pRigAnimator = new RigAnimator();
	this->attachComponent((AComponent*)this->pRigAnimator);
}

RigRenderer* Rig::getRigRenderer() const
{
	return this->pRigRenderer;
}

RigAnimator* Rig::getRigAnimator() const
{
	return this->pRigAnimator;
}
