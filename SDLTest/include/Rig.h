#pragma once
#include "AGameObject.h"

class RigRenderer;
class RigAnimator;

// ---------------------------------------------------------------------------
// Rig: a game object that shows one rig (see RigRenderer). Used like Sprite:
//   Rig* pHero = new Rig("Hero", "Mermaid", Vector2D(304, 600), Vector2D(0.8f));
//   pHero->setIsScreenObject(true);
//   GameObjectManager::getInstance()->addObject(pHero);
// The rig key is the one given to ResourceGroup::addRig. The object has a RigRenderer (draws) and a RigAnimator (plays
// animations: pHero->getRigAnimator()->play("idle")).
// ---------------------------------------------------------------------------
class Rig : public AGameObject
{
private:
	std::string strRigKey;
	RigRenderer* pRigRenderer;
	RigAnimator* pRigAnimator;

public:
	Rig(const std::string& strName, const std::string& strRigKey, Vector2D fVecTranslate = Vector2D(), Vector2D fVecScale = Vector2D(1.0f, 1.0f), float fRot = 0.0f);

	void initialize() override;

	// null until initialize() has run
	RigRenderer* getRigRenderer() const;
	RigAnimator* getRigAnimator() const;
};
