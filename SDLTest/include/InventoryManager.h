#pragma once
#include "string"
#include "unordered_map"
#include "SDL3/SDL.h"
class InventoryManager
{
private:
    int nCoins;
    std::unordered_map<std::string, int> mapItems;
    std::string strSavePath;

public:
    int getCoins() const;
    void addCoins(int nAmount);
    void subtractCoins(int nAmount);
    int getItemCount(std::string strItemID) const;
    void addItem(std::string strItemID, int nAmount = 1);
    bool removeItem(std::string strItemID, int nAmount = 1);

    // writes the coins and items to the json save file, and reads them back
    void save();
    void load();

private:
    static bool SDLCALL onSystemEvent(void* pUserData, SDL_Event* pEvent);

/* * * * * * * * * * * * * * * * * * * * *
*       SINGLETON-RELATED CONTENT       *
* * * * * * * * * * * * * * * * * * * * */
private:
    static InventoryManager* P_SHARED_INSTANCE;

private:
    InventoryManager();
    InventoryManager(const InventoryManager&);
    InventoryManager& operator = (const InventoryManager&);

public:
    static void initialize();
    static void destroy();

    // created and loaded on first use, so it survives the level scenes
    static InventoryManager* getInstance();
/* * * * * * * * * * * * * * * * * * * * */
};
