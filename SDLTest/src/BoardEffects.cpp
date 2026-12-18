#include "BoardEffects.h"
#include <unordered_set>

std::vector<Gem*> BoardEffects::getBlast(const GemBoard& board, int r, int c)
{
    std::vector<Gem*> vecBlast;
    if (board.getGem(r, c) != NULL)
        vecBlast.push_back(board.getGem(r, c));

    for (Gem* pGem : board.getAdjacentGems(r, c))
        vecBlast.push_back(pGem);

    return vecBlast;
}

RemovalResult BoardEffects::removeGems(GemBoard& board, const std::vector<Gem*>& vecMarked)
{
    RemovalResult result;
    result.nCrateBreaks = 0;
    result.nCratesDestroyed = 0;

    std::unordered_set<Gem*> setCrates;
    for (Gem* pGem : vecMarked)
    {
        if (pGem == NULL) continue;

        int nRow = -1;
        int nCol = -1;
        GemData* gemData = board.getDataFromGem(pGem);
        if (gemData != NULL)
        {
            nRow = gemData->r;
            nCol = gemData->c;

            // checks for crates around the gem being removed
            for (Gem* pAdjGem : board.getAdjacentGems(nRow, nCol))
            {
                int typeNum = (int)pAdjGem->getType();
                if (typeNum > (int)GemType::CRATE_0)
                {
                    pAdjGem->setType(GemType(typeNum - 1));
                    ++result.nCrateBreaks;
                }
                else if (typeNum == (int)GemType::CRATE_0)
                {
                    GemData* adjGemData = board.getDataFromGem(pAdjGem);
                    adjGemData->gem = NULL;
                    ++result.nCrateBreaks;
                    setCrates.insert(pAdjGem);
                    result.removed.push_back({ pAdjGem, adjGemData->r, adjGemData->c, false });
                }
            }
            gemData->gem = NULL;
        }

        if ((int)pGem->getType() >= (int)GemType::CRATE_0)
            setCrates.insert(pGem);

        result.removed.push_back({ pGem, nRow, nCol, true });
    }

    result.nCratesDestroyed = (int)setCrates.size();
    return result;
}
