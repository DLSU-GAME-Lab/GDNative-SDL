#pragma once
#include "AComponent.h"
#include "Grid.h"
#include "Gem.h"
#include "GemBoard.h"
#include "BoardFiller.h"
#include <vector>
#include <string>
#include <unordered_set>

class BubblePop;

class GemManager : public AComponent
{
private:
    enum class BoardState
    {
        IDLE,           // waiting for the player
        SWAPPING,       // the two selected gems are moving
        SWAPPING_BACK,  // a swap that made no match is being undone
        MATCHING,       // the removed gems show the match animation
        FILLING         // gems are falling and spawning after a removal
    };

    GemBoard board;

    GemData* pSelected[2];
    float fGemScale;
    BoardState EState;
    std::unordered_set<Gem*> setAnimating;   // the gems that have a tween running
    Uint64 nTweenStarted;                    // SDL_GetTicks() when the last tween started, for the safety net in perform()
    bool bBombMove;                          // the move being resolved set off a bomb
    bool bStartFilled;                       // the first fill, the starting board, has been done
    Uint64 nMatchStarted;                    // SDL_GetTicks() when the match animation began
    std::vector<BubblePop*> vecBubbles;      // the bubbles of the match animation, made once and reused
    std::vector<Gem*> toRemove;
    std::vector<FillStep> vecNewPowerups;    // cells that get a powerup once the bubbles are over
    Uint64 nGemNum;

    AGameObject* pSelector;

    bool bSpawnCratesAuto;
    bool bSpawnBombsAuto;

public:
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
    void swipeGem(Gem* pGem, int nRowStep, int nColStep);
    bool applyBooster(Gem* pGem);   // true if a selected booster used the touch
    float getSwipeDistance() const;
    int getCrateCount() const;
    bool isBusy() const;       // true while anything is moving or being matched
    void clearSelection();     // forgets a gem that was tapped first

    void placeGem(GemType EType, Uint8 r, Uint8 c);
    void placeRope(Uint8 r, Uint8 c);
    void spawnGems();
    // called by a gem when its tween ends, the board moves on once the last one has
    void onGemAnimationFinished(Gem* pGem);

    void loadLayout(const std::vector<std::string>& rows);
    void setBlocked(Uint8 r, Uint8 c, bool bBlocked);
    void setBlocked(Uint8 r, const std::vector<Uint8>& cols, bool bBlocked);

    void setSpawnCratesAuto(bool bSpawnCratesAuto);
    void setSpawnBombsAuto(bool bSpawnBombsAuto);

private:
    Vector2D getGemDataPosition(GemData gemData);

    void setTween(GemData gemData, Vector2D startOffset, bool bounce = false);

    bool checkMatches();
    bool checkBombs();
    bool useBooster(Gem* pGem);
    Gem* pickPowerupSpot(const std::vector<Gem*>& group) const;
    void markForRemoval(Gem* pGem);
    void moveGems();
    void startSwap();
    void onAllAnimationsFinished();
    void resolveSwap();
    void clearMatches();
    void refillBoard();
    void broadcastRemoved(GemType EType, int nRemoved);
    void createBubblePool();
    void showMatchBubbles(Vector2D vecPos, float fGemSize, int nBubbles);
    float getGemSize(Gem* pGem);
    void finishMove();
    void keepEndScreenOnTop();
    Gem* createGem(GemType EType, Uint8 r, Uint8 c, Vector2D vecStartPos);
    GemType pickSpawnType(int r, int c);
    GemType drawGemType();
    void setPathTween(Gem* pGem, const std::vector<FillStep>& path);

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