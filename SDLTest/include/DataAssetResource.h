#pragma once
#include "AResource.h"
#include "ADataAsset.h"
#include <string>

// ---------------------------------------------------------------------------
// DataAssetResource: owns one code-defined data asset (D8: ScriptableObject-like,
// nothing is read from a file today). The asset is created by the game, handed to
// DataAssetManager::addDataAsset, initialized in finalize() on the main thread as
// before, and deleted by unload().
// A file-backed asset can later read and parse in loadData() (step 6.2).
// ---------------------------------------------------------------------------
class DataAssetResource : public AResource
{
private:
    ADataAsset* pAsset;

public:
    DataAssetResource(const std::string& strKey, const std::string& strPath, ADataAsset* pAsset);
    ~DataAssetResource() override;

    const char* getTypeName() const override { return "data asset"; }
    bool loadData() override;
    bool finalize() override;
    void unload() override;
    size_t getMemoryBytes() const override { return 0; }   // the size of a code-defined asset is not known

    ADataAsset* getAsset() const { return pAsset; }
};
