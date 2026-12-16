#pragma once
#include "AComponent.h"

class BuyButtonState : public AComponent
{
private:
	int nPrice;
	int nState;

public:
	BuyButtonState(int nPrice);
	~BuyButtonState();

	// Inherited via AComponent
	void perform() override;
};
