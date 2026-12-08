#include "DataAssetManager.h"
#include "DataAssetResource.h"
#include <SDL3/SDL.h>

bool DataAssetManager::addDataAsset(std::string strName, ADataAsset* pDataAsset)
{
    if (!pDataAsset)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[DataAssetManager] no data asset given for '%s'", strName.c_str());
        return false;
    }

    // replacing: the old asset is unloaded (and deleted) first
    if (this->find(strName)) AResourceManager::unload(strName);

    // both load stages run in AResourceManager::load, initialize() among them
    this->pPendingAsset = pDataAsset;
    bool bSuccess = AResourceManager::load("(code)", strName);
    this->pPendingAsset = nullptr;
    return bSuccess;
}

void DataAssetManager::removeDataAsset(std::string strName)
{
    AResourceManager::unload(strName);   // deletes the asset; unknown names do nothing
}

ADataAsset* DataAssetManager::getDataAsset(std::string strName)
{
    DataAssetResource* pResource = static_cast<DataAssetResource*>(this->find(strName));
    return pResource ? pResource->getAsset() : nullptr;
}

AResource* DataAssetManager::createResource(const std::string& strKey, const std::string& strPath)
{
    return new DataAssetResource(strKey, strPath, this->pPendingAsset);
}

/* * * * * * * * * * * * * * * * * * * * *
 *       SINGLETON-RELATED CONTENT       *
 * * * * * * * * * * * * * * * * * * * * */
DataAssetManager* DataAssetManager::P_SHARED_INSTANCE = nullptr;

// every asset is deleted here, with the listeners told
DataAssetManager::~DataAssetManager()
{
    this->unloadAll();
}

void DataAssetManager::initialize()
{
    P_SHARED_INSTANCE = new DataAssetManager();
}

void DataAssetManager::destroy()
{
    delete P_SHARED_INSTANCE;
    P_SHARED_INSTANCE = nullptr;
}

DataAssetManager* DataAssetManager::getInstance()
{
    return P_SHARED_INSTANCE;
}
/* * * * * * * * * * * * * * * * * * * * */
