#include "SceneSwitcher.h"
#include "AGameObject.h"
#include "SceneManager.h"

SceneSwitcher::SceneSwitcher(SceneTag ETag) : AComponent("SceneSwitcher", ComponentType::SCRIPT)
{
	this->ETag = ETag;
	this->pInput = NULL;
}

SceneSwitcher::~SceneSwitcher()
{

}

void SceneSwitcher::onAttach()
{
	this->pInput = (ButtonInput*)pOwner->findComponentByName("ButtonInput");
}

void SceneSwitcher::perform()
{
	if (pInput == NULL) this->pInput = (ButtonInput*)pOwner->findComponentByName("ButtonInput");
	if (pInput->getClicked())
	{
		pInput->setClicked(false);
		SceneManager::getInstance()->loadScene(this->ETag);
	}
}