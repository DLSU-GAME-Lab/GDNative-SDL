#pragma once
#include "GemBoard.h"
#include <vector>

struct RemovedGem
{
    Gem* gem;
    int r;
    int c;
    bool bMarked;   // removed by a match or a bomb, false for a crate that was destroyed by the gems next to it
};

struct RemovalResult
{
    std::vector<RemovedGem> removed;   // in the order they were taken off the board, the objects themselves are not deleted here
    int nCrateBreaks;                  // crates that lost a state or were destroyed by a neighbour, one break sound each
    int nCratesDestroyed;              // crates that left the board, each one counted once
};

// what happens to the board when gems are removed: bomb blasts and crate damage
class BoardEffects
{
public:
    // every gem hit when the powerups in vecTriggers fire, including the ones set off by the blast;
    // pTarget is the gem a color powerup was swapped with, if any
    static std::vector<Gem*> getBlast(const GemBoard& board, const std::vector<Gem*>& vecTriggers, const Gem* pTarget = NULL);

    // every gem hit by a booster of this kind used on pTarget, it is not a gem of the board itself
    static std::vector<Gem*> getBoosterBlast(const GemBoard& board, GemType EPower, const Gem* pTarget);

    // takes the marked gems off the board; every crate next to one of them loses a state and
    // is destroyed when it has none left
    static RemovalResult removeGems(GemBoard& board, const std::vector<Gem*>& vecMarked);
};
