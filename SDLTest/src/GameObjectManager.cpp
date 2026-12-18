// ---------------------------------------------------------------------------
// Responsibilities: manage and iterate over game objects for input, update, draw.
// ---------------------------------------------------------------------------

#include "GameObjectManager.h"
#include <algorithm>
#include <cassert>
#include <iostream>
#include <unordered_set>

// counts the loops that are running over vecGameObject, so that changes which
// would disturb them can wait until the loop is over
struct TraversalScope
{
    int& nDepth;
    TraversalScope(int& nDepth) : nDepth(nDepth) { ++this->nDepth; }
    ~TraversalScope() { --this->nDepth; }
};

// ---------------------------------------------------------------------------
// Per-frame lifecycle
// ---------------------------------------------------------------------------
// The loops go by index and read the size every time, so objects added while
// they run (a gem spawned by a tween callback) cannot invalidate them.

// processInput: forwards a single SDL_Event to every enabled object.
// Complexity: O(G) per call.
void GameObjectManager::processInput(SDL_Event* pEvent)
{
    TraversalScope scope(this->nTraversalDepth);
    for (size_t i = 0; i < this->vecGameObject.size(); ++i)
    {
        AGameObject* pObject = this->vecGameObject[i];
        if (pObject->getEnabled())
            pObject->processInput(pEvent);
    }
}

// update: advances every enabled object by fDeltaTime, then flushes the queues
// so that deleted objects are gone before the frame is drawn.
// Complexity: O(G) when each object's update is O(1).
void GameObjectManager::update(float fDeltaTime)
{
    {
        TraversalScope scope(this->nTraversalDepth);
        for (size_t i = 0; i < this->vecGameObject.size(); ++i)
        {
            AGameObject* pObject = this->vecGameObject[i];
            if (pObject->getEnabled())
                pObject->update(fDeltaTime);
        }
    }

    this->cleanUpDeletedObjects();
}

// draw: submits draw calls for every enabled object.
// Complexity: O(G).
void GameObjectManager::draw(SDL_Renderer* pRenderer)
{
    TraversalScope scope(this->nTraversalDepth);
    for (size_t i = 0; i < this->vecGameObject.size(); ++i)
    {
        AGameObject* pObject = this->vecGameObject[i];
        if (pObject->getEnabled())
            pObject->draw(pRenderer);
    }
}

// cleanUpDeletedObjects: flush the deferred queues.
// Does nothing during a traversal; update() calls it once the loop is over.
// Complexity: O(G + D) where D = objects to delete.
void GameObjectManager::cleanUpDeletedObjects()
{
    if (this->nTraversalDepth > 0) return;

    // a destructor may schedule more deletions, those are handled in the next round
    while (!this->vecPendingDeletion.empty())
    {
        std::vector<AGameObject*> vecDelete;
        vecDelete.swap(this->vecPendingDeletion);
        std::unordered_set<AGameObject*> setDelete(vecDelete.begin(), vecDelete.end());

        // out of the ordered vector and the name map first
        this->vecGameObject.erase(
            std::remove_if(this->vecGameObject.begin(), this->vecGameObject.end(),
                [&setDelete](AGameObject* pObject) { return setDelete.count(pObject) > 0; }),
            this->vecGameObject.end());

        for (AGameObject* pObject : vecDelete)
        {
            // only remove the entry if it still belongs to this object,
            // a new object may have taken the same name in the meantime
            auto it = this->mapGameObject.find(pObject->getName());
            if (it != this->mapGameObject.end() && it->second == pObject)
                this->mapGameObject.erase(it);
        }

        // an object whose parent is deleted too is freed by the parent, anything
        // else is taken off its parent first. This is decided before anything
        // is freed because the parent pointers must still be valid.
        std::vector<AGameObject*> vecFree;
        for (AGameObject* pObject : vecDelete)
        {
            bool bFreedByParent = false;
            for (AGameObject* pAncestor = pObject->getParent(); pAncestor != nullptr && !bFreedByParent; pAncestor = pAncestor->getParent())
                bFreedByParent = setDelete.count(pAncestor) > 0;

            if (bFreedByParent) continue;

            if (pObject->getParent() != nullptr)
                pObject->getParent()->detachChild(pObject);

            vecFree.push_back(pObject);
        }

        for (AGameObject* pObject : vecFree)
            delete pObject;
    }

    // the moves that were asked for during the traversal
    std::vector<AGameObject*> vecToEnd;
    vecToEnd.swap(this->vecPendingToEnd);
    for (AGameObject* pObject : vecToEnd)
        this->moveToEnd(pObject);
}

// ---------------------------------------------------------------------------
// Object management
// ---------------------------------------------------------------------------

// addObject: take ownership of pGameObject, register it, call initialize().
// Complexity: amortized O(1) for vector push + O(1) average for map insert.
void GameObjectManager::addObject(AGameObject* pGameObject)
{
    assert(pGameObject != nullptr && "addObject: received a null pointer");

    this->vecGameObject.push_back(pGameObject);
    this->mapGameObject[pGameObject->getName()] = pGameObject;
    pGameObject->initialize();
}

// deleteObject: schedule pGameObject for deferred deletion.
// Safe to call during traversal; the object is not freed until
// cleanUpDeletedObjects() runs. Duplicate schedules are ignored.
// Complexity: O(D) for the duplicate check where D = pending queue size.
void GameObjectManager::deleteObject(AGameObject* pGameObject)
{
    if (!pGameObject) return;

    bool bAlreadyPending = std::find(this->vecPendingDeletion.begin(),
        this->vecPendingDeletion.end(),
        pGameObject) != this->vecPendingDeletion.end();
    if (bAlreadyPending) return;

    // from here on it is not updated, drawn or given input any more
    pGameObject->setEnabled(false);
    this->vecPendingDeletion.push_back(pGameObject);
}

// deleteObjectByName: look up then schedule for deletion.
// Complexity: O(1) average map lookup + O(D) pending-queue check.
void GameObjectManager::deleteObjectByName(const std::string& strName)
{
    AGameObject* pObject = this->findObjectByName(strName);
    if (pObject)
        this->deleteObject(pObject);
}

// deleteAllObjects: immediately free every object and clear all containers.
// Only the objects without a parent are freed here, their destructors free
// their children (a child can be in the list as well).
// Do not call during traversal.
// Complexity: O(G + D).
void GameObjectManager::deleteAllObjects()
{
    assert(this->nTraversalDepth == 0 && "deleteAllObjects: called during a traversal");

    if (this->vecGameObject.empty() && this->vecPendingDeletion.empty())
    {
        std::cout << "[GameObjectManager] No objects to delete.\n";
        return;
    }

    // the scheduled objects are in the list as well, each one is listed once
    std::unordered_set<AGameObject*> setSeen;
    std::vector<AGameObject*> vecRoots;
    for (AGameObject* pObject : this->vecGameObject)
    {
        if (pObject && pObject->getParent() == nullptr && setSeen.insert(pObject).second)
            vecRoots.push_back(pObject);
    }
    for (AGameObject* pObject : this->vecPendingDeletion)
    {
        if (pObject && pObject->getParent() == nullptr && setSeen.insert(pObject).second)
            vecRoots.push_back(pObject);
    }

    // the containers are emptied before anything is freed, so a destructor
    // that asks the manager for something does not find a dangling pointer
    this->vecGameObject.clear();
    this->mapGameObject.clear();
    this->vecPendingDeletion.clear();
    this->vecPendingToEnd.clear();

    for (AGameObject* pObject : vecRoots)
        delete pObject;

    // anything a destructor scheduled belongs to objects that are already gone
    this->vecPendingDeletion.clear();

    std::cout << "[GameObjectManager] All objects deleted.\n";
}

// sortObjectToEnd: put pGameObject behind every other object, the others keep their order.
// Complexity: O(G).
void GameObjectManager::sortObjectToEnd(AGameObject* pGameObject)
{
    if (!pGameObject) return;

    if (this->nTraversalDepth > 0)
    {
        // moving it now would shift the objects of the loop that is running
        if (std::find(this->vecPendingToEnd.begin(), this->vecPendingToEnd.end(), pGameObject) == this->vecPendingToEnd.end())
            this->vecPendingToEnd.push_back(pGameObject);
        return;
    }

    this->moveToEnd(pGameObject);
}

void GameObjectManager::moveToEnd(AGameObject* pGameObject)
{
    auto it = std::find(this->vecGameObject.begin(), this->vecGameObject.end(), pGameObject);
    if (it == this->vecGameObject.end()) return;

    std::rotate(it, it + 1, this->vecGameObject.end());
}

// ---------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------

// findObjectByName: safe map lookup that never inserts phantom entries.
// Complexity: O(1) average (unordered_map).
AGameObject* GameObjectManager::findObjectByName(const std::string& strName) const
{
    auto it = this->mapGameObject.find(strName);
    if (it != this->mapGameObject.end())
        return it->second;

    std::cout << "[ERROR] GameObjectManager::findObjectByName - \""
        << strName << "\" not found.\n";
    return nullptr;
}

// setObjectName: rename an existing object in both containers.
// Complexity: O(1) average.
void GameObjectManager::setObjectName(const std::string& strName,
    const std::string& strNewName)
{
    auto it = this->mapGameObject.find(strName);
    if (it == this->mapGameObject.end())
    {
        std::cout << "[ERROR] GameObjectManager::setObjectName - \""
            << strName << "\" not found.\n";
        return;
    }

    AGameObject* pObject = it->second;
    pObject->setName(strNewName);

    // Re-key in the map without a redundant lookup.
    this->mapGameObject.erase(it);
    this->mapGameObject[strNewName] = pObject;
}

// getAllObjects: O(1) reference return; callers bear the O(G) traversal cost.
std::vector<AGameObject*>& GameObjectManager::getAllObjects()
{
    return this->vecGameObject;
}

// ---------------------------------------------------------------------------
// Constructor and destructor
// ---------------------------------------------------------------------------

GameObjectManager::GameObjectManager()
{
    this->nTraversalDepth = 0;
}

GameObjectManager::~GameObjectManager()
{
    this->deleteAllObjects();
}

/* * * * * * * * * * * * * * * * * * * * *
 *       SINGLETON-RELATED CONTENT       *
 * * * * * * * * * * * * * * * * * * * * */
GameObjectManager* GameObjectManager::P_SHARED_INSTANCE = nullptr;

void GameObjectManager::initialize()
{
    P_SHARED_INSTANCE = new GameObjectManager();
}

void GameObjectManager::destroy()
{
    delete P_SHARED_INSTANCE;
    P_SHARED_INSTANCE = nullptr; // Guard against use-after-free.
}

GameObjectManager* GameObjectManager::getInstance()
{
    return P_SHARED_INSTANCE;
}
/* * * * * * * * * * * * * * * * * * * * */
