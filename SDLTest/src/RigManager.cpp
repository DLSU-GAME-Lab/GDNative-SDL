// ---------------------------------------------------------------------------
// Responsibilities: hand out rig data by key. The registry, the reference counts and the
// background loading come from AResourceManager.
// ---------------------------------------------------------------------------

#include "RigManager.h"
#include "RigResource.h"

AResource* RigManager::createResource(const std::string& strKey, const std::string& strPath)
{
    return new RigResource(strKey, strPath);
}

// getData: O(1)
const RigData* RigManager::getData(const std::string& strKey) const
{
    const RigResource* pRig = static_cast<const RigResource*>(this->find(strKey));
    return pRig ? &pRig->getData() : nullptr;
}

RigData* RigManager::getEditableData(const std::string& strKey)
{
    RigResource* pRig = static_cast<RigResource*>(this->find(strKey));
    return pRig ? &pRig->getData() : nullptr;
}

/* * * * * * * * * * * * * * * * * * * * *
 *       SINGLETON-RELATED CONTENT       *
 * * * * * * * * * * * * * * * * * * * * */
RigManager* RigManager::P_SHARED_INSTANCE = NULL;

void RigManager::initialize()
{
    P_SHARED_INSTANCE = new RigManager();
}

void RigManager::destroy()
{
    delete P_SHARED_INSTANCE;
    P_SHARED_INSTANCE = NULL;
}

RigManager* RigManager::getInstance()
{
    return P_SHARED_INSTANCE;
}
/* * * * * * * * * * * * * * * * * * * * */
