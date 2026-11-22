#pragma once
#include "ADataAsset.h"
#include "AResourceManager.h"
#include <unordered_map>
#include <string>

// ---------------------------------------------------------------------------
// DataAssetManager: the data asset registry, on top of AResourceManager. The game
// creates an asset and hands it over; the manager initializes it, owns it and
// deletes it when it is removed (or released to zero references, or at shutdown).
// The functions below keep the old API.
// ---------------------------------------------------------------------------
class DataAssetManager : public AResourceManager
{
private:
	ADataAsset* pPendingAsset = nullptr;   // handed to createResource() by addDataAsset()

public:
	~DataAssetManager();

	const char* getName() const override { return "DataAssetManager"; }

	// Takes ownership. An asset already stored under this name is deleted and
	// replaced, as before. Returns false when nothing was stored.
	bool addDataAsset(std::string strName, ADataAsset* pDataAsset);
	void removeDataAsset(std::string strName);
	ADataAsset* getDataAsset(std::string strName);

protected:
	AResource* createResource(const std::string& strKey, const std::string& strPath) override;

    /* * * * * * * * * * * * * * * * * * * * *
     *       SINGLETON-RELATED CONTENT       *
     * * * * * * * * * * * * * * * * * * * * */
private:
    static DataAssetManager* P_SHARED_INSTANCE;

private:
    DataAssetManager() {};
    DataAssetManager(const DataAssetManager&) = delete;
    DataAssetManager& operator = (const DataAssetManager&) = delete;

public:
    static void initialize();
    static void destroy();

    static DataAssetManager* getInstance();
    /* * * * * * * * * * * * * * * * * * * * */
};

