#pragma once
#include "GemBoard.h"
#include <vector>
#include <unordered_map>

struct MatchResult
{
    std::vector<Gem*> gems;                      // the gems of every run of 3 or more, each gem once
    std::unordered_map<GemType, int> mapCount;   // how many different gems of each colour
    std::vector<std::vector<Gem*>> groups;       // the same gems, split into the ones of one colour that touch, top to bottom
};

// finds the runs of 3 or more gems of one colour, horizontally and vertically
// crates and bombs never match, and it only reads the board
class MatchFinder
{
public:
    static MatchResult findMatches(const GemBoard& board);

    // the same search on a grid of numbers instead of a board: a colour is 0 to 5, anything else
    // (a bomb, a crate, -1 for an empty cell) never matches. Returns the (row, column) of every
    // cell that is in a run of 3 or more.
    static std::vector<std::pair<int, int>> findMatchedCells(const std::vector<std::vector<int>>& grid);
};
