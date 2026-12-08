#pragma once
#include "AScene.h"
#include "GUIToggle.h"
#include "PauseScreen.h"
#include "InventoryGUI.h"
#include "PlatformerPickupGUI.h"

class PlatformerLevel1Scene : public AScene
{
public:
    PlatformerLevel1Scene();
    ~PlatformerLevel1Scene();

public:
    virtual void onLoadResources() override;
virtual void onPrepareResources() override;
virtual bool areResourcesReady() const override;
virtual float getLoadProgress() const override;
    virtual void onLoadObjects() override;
    virtual void onUnloadResources() override;
	virtual void onUnloadObjects() override;
};

