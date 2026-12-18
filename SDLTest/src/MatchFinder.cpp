#include "MatchFinder.h"
#include <unordered_set>
#include <functional>

// walks one row or column, an empty entry (a gap, a blocked cell, a crate or a bomb) ends the run
static void scanLine(const std::vector<Gem*>& line, const std::function<void(Gem*)>& addGem)
{
    GemType runType = GemType::WHITE;
    int count = 0;

    for (int i = 0; i < (int)line.size(); ++i)
    {
        if (line[i] == NULL)
        {
            count = 0;
            continue;
        }

        GemType currentType = line[i]->getType();

        if (count == 0)
        {
            runType = currentType;
            count = 1;
        }
        else if (currentType == runType)
        {
            ++count;
            if (count == 3)
            {
                // the three in the run (current and previous two)
                addGem(line[i]);
                addGem(line[i - 1]);
                addGem(line[i - 2]);
            }
            else if (count > 3)
            {
                // longer run; add current one
                addGem(line[i]);
            }
        }
        else
        {
            // different gem type; start a new run
            runType = currentType;
            count = 1;
        }
    }
}

// the gem a run can use in a cell, NULL for anything that cannot match
static Gem* getMatchableGem(const GemBoard& board, int r, int c)
{
    if (board.isBlocked(r, c)) return NULL;

    Gem* pGem = board.getGem(r, c);
    if (pGem == NULL || (int)pGem->getType() > (int)GemType::PURPLE) return NULL;

    return pGem;
}

MatchResult MatchFinder::findMatches(const GemBoard& board)
{
    MatchResult result;
    std::unordered_set<Gem*> setFound;
    auto addGem = [&](Gem* pGem)
    {
        // a gem in two runs (an L or a T) is counted once
        if (!setFound.insert(pGem).second) return;

        result.gems.push_back(pGem);
        ++result.mapCount[pGem->getType()];
    };

    // horizontal scan
    for (int r = 0; r < (int)board.getHeight(); ++r)
    {
        std::vector<Gem*> line;
        for (int c = 0; c < (int)board.getWidth(); ++c)
            line.push_back(getMatchableGem(board, r, c));

        scanLine(line, addGem);
    }

    // vertical scan
    for (int c = 0; c < (int)board.getWidth(); ++c)
    {
        std::vector<Gem*> line;
        for (int r = 0; r < (int)board.getHeight(); ++r)
            line.push_back(getMatchableGem(board, r, c));

        scanLine(line, addGem);
    }

    return result;
}
