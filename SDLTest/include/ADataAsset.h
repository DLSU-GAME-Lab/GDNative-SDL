#pragma once

class ADataAsset
{
public:
	// the manager deletes assets through this base class, so the destructor has to be virtual
	virtual ~ADataAsset() {}

	virtual void initialize() = 0;
};
