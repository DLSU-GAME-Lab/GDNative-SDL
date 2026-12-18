#pragma once
#include "GemBoard.h"
#include <vector>

struct FillStep
{
    int r;
    int c;
};

struct FillMove
{
    Gem* gem;                    // NULL for a new gem
    std::vector<FillStep> path;  // the cells it goes through, the first is where it starts (the cell above its own one for a new gem) and the last is where it ends
};

struct FillPlan
{
    std::vector<FillMove> moves;   // only the gems that move and the new ones
};

// works out how the gems fall, slide and spawn so that no cell is left empty, it never changes the board
//   - a gem falls straight down when the cell above holds a movable gem
//   - when the cell above is blocked or holds a crate, a gem slides in from the upper-left or upper-right cell
//   - when the cell above could still fill (it is empty), the cell waits for it
//   - a new gem spawns only where none of those three cells can ever hold a gem
class BoardFiller
{
public:
    static FillPlan planFill(const GemBoard& board);
};
