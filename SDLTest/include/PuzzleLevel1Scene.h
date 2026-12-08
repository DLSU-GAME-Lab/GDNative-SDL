#pragma once
#include "AScene.h"
#include "PauseScreen.h"
#include "StoryWindow.h"
class PuzzleLevel1Scene : public AScene
{
public:
    PuzzleLevel1Scene();
    ~PuzzleLevel1Scene();

public:
    virtual void onLoadResources() override;
virtual void onPrepareResources() override;
virtual bool areResourcesReady() const override;
virtual float getLoadProgress() const override;
    virtual void onLoadObjects() override;
    virtual void onUnloadResources() override;
};

