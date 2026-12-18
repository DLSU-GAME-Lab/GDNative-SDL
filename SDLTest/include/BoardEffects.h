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
    // the bomb at the cell and the gems next to it
    static std::vector<Gem*> getBlast(const GemBoard& board, int r, int c);

    // takes the marked gems off the board; every crate next to one of them loses a state and
    // is destroyed when it has none left
    static RemovalResult removeGems(GemBoard& board, const std::vector<Gem*>& vecMarked);
};
