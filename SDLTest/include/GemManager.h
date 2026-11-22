#pragma once
#include "AComponent.h"
#include "Grid.h"
#include "Gem.h"
#include <vector>

struct GemData
{
    Uint8 r;
    Uint8 c;
    Gem* gem;
    bool blocked;
};

class GemManager : public AComponent
{
private:
    typedef std::vector<std::vector<GemData>> GemData2D;

    Uint8 nWidth;
    Uint8 nHeight;
    float fGemSize;
    GemData2D data;

    GemData* pSelected[2];
    float fGemScale;
    bool bAnimating;
    std::vector<Gem*> toRemove;
    Uint64 nGemNum;

    AGameObject* pSelector;

    bool bSpawnCratesAuto;
    bool bSpawnBombsAuto;

public:
    void onAttach() override;
    void perform() override;

    static void loadResources();
    static void unloadResources();

    // the same load in the background, for the level scenes' onPrepareResources():
    // one more user of the shared group, loaded on the workers (see ResourceGroup::useAsync).
    // unloadResources() gives the user back, whether the load finished or was abandoned.
    static void loadResourcesAsync();
    static bool isLoadingResources();
    // items of the shared group that this load has to bring in, and how many have ended
    static void getResourcesProgress(size_t& nItems, size_t& nFinished);

    // Warms the shared group while a scene that is not a level is showing (the title): loaded in the
    // background at the lowest priority with no user, kept while that scene shows, and freed when it
    // leaves if no level took it. Honours Settings.h (enablePrefetch, prefetchMaxProcessMB) and does
    // nothing while the app is in the background. cancelPrefetch() is its twin for onUnloadResources().
    static void prefetchResources();
    static void cancelPrefetch();
    static void loadGUI();

    void setSelected(Gem* pGem);

    void placeGem(GemType EType, Uint8 r, Uint8 c);
    void spawnGems();
    void updateBoard();
    void finishAnimation();

    void setBlocked(Uint8 r, Uint8 c, bool bBlocked);
    void setBlocked(Uint8 r, const std::vector<Uint8>& cols, bool bBlocked);

    void setSpawnCratesAuto(bool bSpawnCratesAuto);
    void setSpawnBombsAuto(bool bSpawnBombsAuto);

private:
    Vector2D getGemDataPosition(GemData gemData);
    GemData* getDataFromGem(Gem* pGem);

    void setTween(GemData gemData, Vector2D startOffset, bool bounce = false);

    bool checkMatches();
    bool checkBombs();
    void markForRemoval(Gem* pGem);
    void moveGems();
    void cascadeDown();
    void printGridData();

    std::vector<Gem*> getAdjacentGems(const GemData gemData);
    std::vector<Gem*> getAdjacentVerticalGems(const GemData gemData);
    std::vector<Gem*> getAdjacentHorizontalGems(const GemData gemData);

    /* * * * * * * * * * * * * * * * * * * * *
     *       SINGLETON-RELATED CONTENT       *
     * * * * * * * * * * * * * * * * * * * * */
private:
    static GemManager* P_SHARED_INSTANCE;

private:
    GemManager(Uint8 w, Uint8 h, float fCellSize, float fGemScale);
    GemManager(const GemManager&);
    GemManager& operator = (const GemManager&) { return *this; }

public:
    static void initialize(Uint8 w, Uint8 h, float fCellSize, float fGemScale, Vector2D offset);
    static void destroy();

    static GemManager* getInstance();
    /* * * * * * * * * * * * * * * * * * * * */

};