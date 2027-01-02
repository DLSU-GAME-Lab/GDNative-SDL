#pragma once
#include "AComponent.h"
#include "SwipeInput.h"

class GemSwapper : public AComponent
{
private:
	SwipeInput* pInput;

public:
	GemSwapper(SwipeInput* pInput);
	~GemSwapper();

	void onAttach() override;
	void perform() override;
};
