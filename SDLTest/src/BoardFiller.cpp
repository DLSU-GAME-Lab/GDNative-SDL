#include "BoardFiller.h"
#include "MatchFinder.h"
#include <cstdlib>

FillPlan BoardFiller::planFill(const GemBoard& board)
{
    const int nHeight = (int)board.getHeight();
    const int nWidth = (int)board.getWidth();
    const int EMPTY = -1;
    const int CRATE = -2;

    // every gem that takes part, an existing one or a new one, with the cells it goes through
    struct Entity
    {
        Gem* gem;
        std::vector<FillStep> path;
    };
    std::vector<Entity> entities;

    // the number of the entity in each cell, EMPTY, or CRATE for a gem that cannot move
    std::vector<std::vector<int>> grid(nHeight, std::vector<int>(nWidth, EMPTY));
    for (int r = 0; r < nHeight; ++r)
    {
        for (int c = 0; c < nWidth; ++c)
        {
            if (board.isBlocked(r, c)) continue;

            Gem* pGem = board.getGem(r, c);
            if (pGem == NULL) continue;

            if ((int)pGem->getType() >= (int)GemType::CRATE_0)
            {
                grid[r][c] = CRATE;
            }
            else
            {
                entities.push_back({ pGem, { { r, c } } });
                grid[r][c] = (int)entities.size() - 1;
            }
        }
    }

    // a cell that can hold a movable gem, so a gem can come from it
    auto isFeeder = [&](int r, int c)
    {
        return board.isInside(r, c) && !board.isBlocked(r, c) && grid[r][c] != CRATE;
    };

    // bottom to top, repeated until nothing changes: a gem only ever moves down,
    // so this ends, and a cell that waits for the one above is handled in a later round
    bool bChanged = true;
    int nRounds = 0;
    while (bChanged && nRounds++ < nHeight * nWidth + 1)
    {
        bChanged = false;

        for (int r = nHeight - 1; r >= 0; --r)
        {
            for (int c = 0; c < nWidth; ++c)
            {
                if (board.isBlocked(r, c) || grid[r][c] != EMPTY) continue;

                int nSourceRow = -1;
                int nSourceCol = -1;
                bool bHasFeeder = false;

                if (isFeeder(r - 1, c))
                {
                    // the cell above is open: its gem falls, or the cell waits for it to be filled
                    bHasFeeder = true;
                    if (grid[r - 1][c] >= 0)
                    {
                        nSourceRow = r - 1;
                        nSourceCol = c;
                    }
                }
                else
                {
                    // blocked or a crate above: a gem slides in from a corner above
                    int arrReadyCol[2];
                    int nReady = 0;
                    for (int d = -1; d <= 1; d += 2)
                    {
                        if (!isFeeder(r - 1, c + d)) continue;

                        bHasFeeder = true;
                        if (grid[r - 1][c + d] >= 0)
                            arrReadyCol[nReady++] = c + d;
                    }

                    if (nReady > 0)
                    {
                        nSourceRow = r - 1;
                        nSourceCol = (nReady == 1) ? arrReadyCol[0] : arrReadyCol[rand() % 2];
                    }
                }

                if (nSourceRow >= 0)
                {
                    int nEntity = grid[nSourceRow][nSourceCol];
                    grid[nSourceRow][nSourceCol] = EMPTY;
                    grid[r][c] = nEntity;
                    entities[nEntity].path.push_back({ r, c });
                    bChanged = true;
                }
                else if (!bHasFeeder)
                {
                    // nothing can ever come from above: a new gem drops in from the cell above this one
                    entities.push_back({ NULL, { { r - 1, c }, { r, c } } });
                    grid[r][c] = (int)entities.size() - 1;
                    bChanged = true;
                }
            }
        }
    }

    FillPlan plan;
    for (const Entity& entity : entities)
    {
        if (entity.gem != NULL && entity.path.size() < 2) continue;

        plan.moves.push_back({ entity.gem, entity.path });
    }

    return plan;
}

void BoardFiller::clearStartingMatches(std::vector<std::vector<int>>& types, const std::vector<std::vector<bool>>& bFixed)
{
    const int nHeight = (int)types.size();
    const int nWidth = nHeight > 0 ? (int)types[0].size() : 0;
    const int nColours = (int)GemType::PURPLE + 1;

    // would this colour make a run of 3 or more in the cell, with the gems around it as they are now
    auto makesRun = [&](int nType, int r, int c)
    {
        int nHori = 1;
        for (int i = c - 1; i >= 0 && types[r][i] == nType; --i) ++nHori;
        for (int i = c + 1; i < nWidth && types[r][i] == nType; ++i) ++nHori;

        int nVert = 1;
        for (int i = r - 1; i >= 0 && types[i][c] == nType; --i) ++nVert;
        for (int i = r + 1; i < nHeight && types[i][c] == nType; ++i) ++nVert;

        return nHori >= 3 || nVert >= 3;
    };

    // every replacement makes no run, so the runs only get fewer and this ends
    // (the limit is only there in case a level fixes gems in a way that leaves nothing to change)
    for (int nRound = 0; nRound < 100; ++nRound)
    {
        bool bReplaced = false;
        for (const std::pair<int, int>& cell : MatchFinder::findMatchedCells(types))
        {
            int r = cell.first;
            int c = cell.second;

            // an earlier replacement in this round may have broken this run already
            if (bFixed[r][c] || !makesRun(types[r][c], r, c)) continue;

            int arrColour[6];
            int nCandidates = 0;
            for (int nType = 0; nType < nColours; ++nType)
            {
                if (!makesRun(nType, r, c))
                    arrColour[nCandidates++] = nType;
            }

            if (nCandidates == 0) continue;

            types[r][c] = arrColour[rand() % nCandidates];
            bReplaced = true;
        }

        if (!bReplaced) break;
    }
}
