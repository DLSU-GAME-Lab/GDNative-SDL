#include "DataAssetResource.h"

DataAssetResource::DataAssetResource(const std::string& strKey, const std::string& strPath, ADataAsset* pAsset)
    : AResource(strKey, strPath)
    , pAsset(pAsset)
{}

DataAssetResource::~DataAssetResource()
{
    this->unload();   // safe to repeat, the manager normally has done it already
}

// nothing to read for a code-defined asset
bool DataAssetResource::loadData()
{
    if (!this->pAsset)
    {
        this->setError("no data asset was given");
        return false;
    }
    return true;
}

// main thread, like DataAssetManager::addDataAsset always did
bool DataAssetResource::finalize()
{
    this->pAsset->initialize();
    return true;
}

void DataAssetResource::unload()
{
    delete this->pAsset;
    this->pAsset = nullptr;
}
