#include "BoardEffects.h"
#include <unordered_set>
#include <cstdlib>

// the cells one bomb reaches, its own cell included; blocked and empty cells have no gem
static void addBombArea(const GemBoard& board, int nRow, int nCol, bool bDiagonals, std::vector<Gem*>& vecHit)
{
    for (int r = nRow - 1; r <= nRow + 1; ++r)
    {
        for (int c = nCol - 1; c <= nCol + 1; ++c)
        {
            // the small bomb leaves out the corners
            if (!bDiagonals && r != nRow && c != nCol) continue;

            Gem* pGem = board.getGem(r, c);
            if (pGem != NULL) vecHit.push_back(pGem);
        }
    }
}

// every gem in a row or a column, on both sides of any blocked cell
static void addLineArea(const GemBoard& board, int nRow, int nCol, bool bRow, std::vector<Gem*>& vecHit)
{
    const int nLength = bRow ? (int)board.getWidth() : (int)board.getHeight();

    for (int i = 0; i < nLength; ++i)
    {
        Gem* pGem = bRow ? board.getGem(nRow, i) : board.getGem(i, nCol);
        if (pGem != NULL) vecHit.push_back(pGem);
    }
}

// every gem of one colour on the board
static void addColourArea(const GemBoard& board, GemType EColour, std::vector<Gem*>& vecHit)
{
    for (int r = 0; r < (int)board.getHeight(); ++r)
    {
        for (int c = 0; c < (int)board.getWidth(); ++c)
        {
            Gem* pGem = board.getGem(r, c);
            if (pGem != NULL && pGem->getType() == EColour) vecHit.push_back(pGem);
        }
    }
}

// one of the colours that are on the board, each as likely as the others
static GemType pickBoardColour(const GemBoard& board)
{
    std::vector<GemType> vecColours;
    for (int nType = 0; nType <= (int)GemType::PURPLE; ++nType)
    {
        std::vector<Gem*> vecGems;
        addColourArea(board, GemType(nType), vecGems);
        if (!vecGems.empty()) vecColours.push_back(GemType(nType));
    }

    // with no colour left there is nothing to hit, any colour will do
    return vecColours.empty() ? GemType::WHITE : vecColours[rand() % vecColours.size()];
}

// what a bomb or a powerup reaches from a cell; pTarget is the gem a color powerup goes by, if any
static void addArea(const GemBoard& board, GemType EPower, int r, int c, const Gem* pTarget, std::vector<Gem*>& vecHit)
{
    switch (EPower)
    {
    case GemType::BOMB:
    case GemType::BOMB_BIG:
        addBombArea(board, r, c, EPower == GemType::BOMB_BIG, vecHit);
        break;
    case GemType::ROW_CLEAR:
    case GemType::COL_CLEAR:
        addLineArea(board, r, c, EPower == GemType::ROW_CLEAR, vecHit);
        break;
    case GemType::COLOR_CLEAR:
        // the colour of the target gem, a random one when there is none
        addColourArea(board, (pTarget != NULL && isColour(pTarget->getType())) ? pTarget->getType() : pickBoardColour(board), vecHit);
        break;
    default:
        break;
    }
}

std::vector<Gem*> BoardEffects::getBlast(const GemBoard& board, const std::vector<Gem*>& vecTriggers, const Gem* pTarget)
{
    std::vector<Gem*> vecBlast = vecTriggers;
    std::unordered_set<Gem*> setHit(vecTriggers.begin(), vecTriggers.end());

    // the list grows while it is walked: a powerup that is hit fires too, each one only once
    for (size_t i = 0; i < vecBlast.size(); ++i)
    {
        std::vector<Gem*> vecArea;
        addArea(board, vecBlast[i]->getType(), vecBlast[i]->getRow(), vecBlast[i]->getCol(), pTarget, vecArea);

        for (Gem* pGem : vecArea)
        {
            if (setHit.insert(pGem).second) vecBlast.push_back(pGem);
        }
    }

    return vecBlast;
}

std::vector<Gem*> BoardEffects::getBoosterBlast(const GemBoard& board, GemType EPower, const Gem* pTarget)
{
    std::vector<Gem*> vecArea;
    addArea(board, EPower, pTarget->getRow(), pTarget->getCol(), pTarget, vecArea);

    // the powerups inside the area fire as they would in any other blast
    return getBlast(board, vecArea);
}

RemovalResult BoardEffects::removeGems(GemBoard& board, const std::vector<Gem*>& vecMarked)
{
    RemovalResult result;
    result.nCrateBreaks = 0;
    result.nCratesDestroyed = 0;

    // everything that is hit is collected before the board changes, so each gem and crate is processed once
    std::unordered_set<Gem*> setSeen;
    std::vector<Gem*> vecGems;
    std::vector<Gem*> vecCrates;
    std::vector<Gem*> vecRoped;

    auto addOnce = [&](std::vector<Gem*>& vecList, Gem* pGem)
        {
            if (setSeen.insert(pGem).second) vecList.push_back(pGem);
        };

    for (Gem* pGem : vecMarked)
    {
        if (pGem == NULL) continue;

        // a crate inside a blast is only hit, the same as one next to a removed gem
        if (isCrate(pGem->getType()))
        {
            addOnce(vecCrates, pGem);
            continue;
        }

        // a roped gem stays where it is, it only loses a rope
        addOnce(pGem->getRopes() > 0 ? vecRoped : vecGems, pGem);
        for (Gem* pAdjGem : board.getAdjacentGems(pGem->getRow(), pGem->getCol()))
        {
            if (isCrate(pAdjGem->getType()))
                addOnce(vecCrates, pAdjGem);
        }
    }

    auto takeOff = [&](Gem* pGem)
        {
            GemData* gemData = board.getDataFromGem(pGem);
            if (gemData == NULL) return;

            gemData->gem = NULL;
            result.removed.push_back({ pGem, gemData->r, gemData->c });
        };

    for (Gem* pGem : vecGems)
        takeOff(pGem);

    // one rope per gem, however many times it was hit
    for (Gem* pGem : vecRoped)
        pGem->cutRope();

    // one state per crate, however many gems hit it
    for (Gem* pCrate : vecCrates)
    {
        ++result.nCrateBreaks;
        if (pCrate->getType() == GemType::CRATE_0)
        {
            takeOff(pCrate);
            ++result.nCratesDestroyed;
        }
        else
        {
            pCrate->setType(GemType((int)pCrate->getType() - 1));
        }
    }

    return result;
}