#pragma once
#include "AGameObject.h"
class StoreItem :public AGameObject
{
private:
	int nPrice;
	Vector2D vecPos;
	std::string strSpriteName;
	std::string strLabel;
	float fIconScale;
public:
	StoreItem(std::string strName, std::string strLabel, int nPrice, Vector2D vecPos, std::string strSpriteName, float fIconScale);
	~StoreItem();

	// Inherited via AGameObject
	void initialize() override;
};

