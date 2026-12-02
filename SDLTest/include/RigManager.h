#pragma once
#include "AResourceManager.h"
#include "RigData.h"
#include <string>

// ---------------------------------------------------------------------------
// RigManager: the rig registry, on top of AResourceManager (reference counts, background loading,
// the F3 debug panel and the loaded/unloading events come from the base class). A key owns a
// RigResource, which holds the shared, read-only RigData that RigPose instances are made from.
// ---------------------------------------------------------------------------
class RigManager : public AResourceManager
{
public:
    const char* getName() const override { return "RigManager"; }

    // The loaded rig of this key, nullptr when there is none or it is still loading. The pointer stays
    // valid until the key is unloaded. O(1). MAIN THREAD ONLY.
    const RigData* getData(const std::string& strKey) const;

    // the same, for the editor, which changes a rig in place
    RigData* getEditableData(const std::string& strKey);

protected:
    AResource* createResource(const std::string& strKey, const std::string& strPath) override;

    /* * * * * * * * * * * * * * * * * * * * *
     *       SINGLETON-RELATED CONTENT       *
     * * * * * * * * * * * * * * * * * * * * */
private:
    static RigManager* P_SHARED_INSTANCE;

private:
    RigManager() {};
    RigManager(const RigManager&) = delete;
    RigManager& operator=(const RigManager&) = delete;

public:
    static void initialize();
    static void destroy();

    static RigManager* getInstance();
    /* * * * * * * * * * * * * * * * * * * * */
};
