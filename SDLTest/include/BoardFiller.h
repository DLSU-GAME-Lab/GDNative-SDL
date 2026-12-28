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

    // cleans up the starting grid: types[r][c] is a gem type (0 to 5 are the colours) or -1 for no gem,
    // bFixed marks the cells that must stay as they are. Every gem that is in a run of 3 or more is given
    // a colour that makes no run with the gems around it, until no run is left.
    static void clearStartingMatches(std::vector<std::vector<int>>& types, const std::vector<std::vector<bool>>& bFixed);
};
