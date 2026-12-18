#pragma once
#include "GemBoard.h"
#include <vector>
#include <unordered_map>

struct MatchResult
{
    std::vector<Gem*> gems;                      // the gems of every run of 3 or more, each gem once
    std::unordered_map<GemType, int> mapCount;   // how many different gems of each colour
};

// finds the runs of 3 or more gems of one colour, horizontally and vertically
// crates and bombs never match, and it only reads the board
class MatchFinder
{
public:
    static MatchResult findMatches(const GemBoard& board);
};
