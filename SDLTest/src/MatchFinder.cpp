#include "MatchFinder.h"
#include <unordered_set>
#include <functional>
#include <algorithm>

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

// splits the matched gems into groups of one colour that touch each other, so an L or a T is one group
static void buildGroups(const GemBoard& board, const std::unordered_set<Gem*>& setFound, MatchResult& result)
{
    std::unordered_set<Gem*> setDone;
    for (Gem* pStart : result.gems)
    {
        if (!setDone.insert(pStart).second) continue;

        // the group grows while it is walked
        std::vector<Gem*> group = { pStart };
        for (size_t i = 0; i < group.size(); ++i)
        {
            for (Gem* pNext : board.getAdjacentGems(group[i]->getRow(), group[i]->getCol()))
            {
                if (setFound.count(pNext) && pNext->getType() == pStart->getType() && setDone.insert(pNext).second)
                    group.push_back(pNext);
            }
        }

        std::sort(group.begin(), group.end(), [](const Gem* pA, const Gem* pB)
            {
                if (pA->getRow() != pB->getRow()) return pA->getRow() < pB->getRow();
                return pA->getCol() < pB->getCol();
            });
        result.groups.push_back(group);
    }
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

    buildGroups(board, setFound, result);
    return result;
}

std::vector<std::pair<int, int>> MatchFinder::findMatchedCells(const std::vector<std::vector<int>>& grid)
{
    const int nHeight = (int)grid.size();
    const int nWidth = nHeight > 0 ? (int)grid[0].size() : 0;
    const int nLastColour = (int)GemType::PURPLE;

    std::vector<std::pair<int, int>> vecCells;
    std::vector<std::vector<bool>> found(nHeight, std::vector<bool>(nWidth, false));
    auto addCell = [&](int r, int c)
    {
        if (found[r][c]) return;

        found[r][c] = true;
        vecCells.push_back({ r, c });
    };

    // a run of the same colour is closed by anything else, and counts once it has 3
    for (int r = 0; r < nHeight; ++r)
    {
        int nRun = 0;
        for (int c = 0; c < nWidth; ++c)
        {
            bool bColour = grid[r][c] >= 0 && grid[r][c] <= nLastColour;
            nRun = (bColour && c > 0 && grid[r][c] == grid[r][c - 1]) ? nRun + 1 : (bColour ? 1 : 0);
            if (nRun == 3) { addCell(r, c); addCell(r, c - 1); addCell(r, c - 2); }
            else if (nRun > 3) addCell(r, c);
        }
    }

    for (int c = 0; c < nWidth; ++c)
    {
        int nRun = 0;
        for (int r = 0; r < nHeight; ++r)
        {
            bool bColour = grid[r][c] >= 0 && grid[r][c] <= nLastColour;
            nRun = (bColour && r > 0 && grid[r][c] == grid[r - 1][c]) ? nRun + 1 : (bColour ? 1 : 0);
            if (nRun == 3) { addCell(r, c); addCell(r - 1, c); addCell(r - 2, c); }
            else if (nRun > 3) addCell(r, c);
        }
    }

    return vecCells;
}
