#pragma once

#include "EnumComponentType.h"
#include "AGameObject.h"
#include <unordered_map>
#include <vector>
#include <string>

// ---------------------------------------------------------------------------
// GameObjectManager
// Owns and iterates over all AGameObject instances for input, update, draw.
// Objects can be added, deleted and moved to the end of the list while a
// traversal is running: additions are picked up by index, deletions and moves
// wait until the traversal is over (update() empties the queues when it is done).
// ---------------------------------------------------------------------------
class GameObjectManager
{
public:
    // --- Per-frame lifecycle ---------------------------------------------------
    void processInput(SDL_Event* pEvent);

    // Advances every enabled object, then flushes the deferred queues.
    void update(float fDeltaTime);
    void draw(SDL_Renderer* pRenderer);

    // Frees the objects scheduled by deleteObject() and applies the pending
    // sortObjectToEnd() moves. update() already calls it, calling it again is
    // harmless. Does nothing while a traversal is running.
    void cleanUpDeletedObjects();

    // --- Object management ----------------------------------------------------

    // Takes ownership of pGameObject; calls pGameObject->initialize().
    // Asserts that pGameObject is non-null. Safe to call during traversal.
    void addObject(AGameObject* pGameObject);

    // Schedules pGameObject for deletion at the next cleanUpDeletedObjects().
    // The object is disabled at once, so it no longer updates, draws or receives
    // input. Safe to call during traversal. No-op if already scheduled.
    void deleteObject(AGameObject* pGameObject);

    void deleteObjectByName(const std::string& strName);

    // Immediately frees all objects and clears internal containers.
    // Do NOT call during a processInput / update / draw traversal.
    void deleteAllObjects();

    // Moves pGameObject behind every other object, so it is drawn last.
    // During a traversal the move waits until the traversal is over.
    void sortObjectToEnd(AGameObject* pGameObject);

    // --- Queries --------------------------------------------------------------

    // Returns nullptr (not a side-effecting operator[]) when name is absent.
    AGameObject* findObjectByName(const std::string& strName) const;

    // Renames an existing object; no-op (with error log) if strName not found.
    void setObjectName(const std::string& strName, const std::string& strNewName);

    // O(1), callers that iterate will pay O(G).
    std::vector<AGameObject*>& getAllObjects();

    /* * * * * * * * * * * * * * * * * * * * *
     *       SINGLETON-RELATED CONTENT       *
     * * * * * * * * * * * * * * * * * * * * */
public:
    static void initialize();
    static void destroy();
    static GameObjectManager* getInstance();

private:
    static GameObjectManager* P_SHARED_INSTANCE;

    GameObjectManager();
    ~GameObjectManager();

    // Non-copyable, non-movable.
    GameObjectManager(const GameObjectManager&) = delete;
    GameObjectManager& operator=(const GameObjectManager&) = delete;
    GameObjectManager(GameObjectManager&&) = delete;
    GameObjectManager& operator=(GameObjectManager&&) = delete;
    /* * * * * * * * * * * * * * * * * * * * */

private:
    void moveToEnd(AGameObject* pGameObject);

private:
    std::unordered_map<std::string, AGameObject*> mapGameObject;
    std::vector<AGameObject*>                     vecGameObject;
    std::vector<AGameObject*>                     vecPendingDeletion;
    std::vector<AGameObject*>                     vecPendingToEnd;
    int                                           nTraversalDepth;   // loops over vecGameObject that are running
};
