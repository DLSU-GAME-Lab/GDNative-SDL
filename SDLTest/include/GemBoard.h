#pragma once
#include "Vector2D.h"
#include "Gem.h"
#include <vector>

struct GemData
{
    Uint8 r;
    Uint8 c;
    Gem* gem;
    bool blocked;
};

// the grid of cells and the gem in each one, it knows nothing about matching or animation
class GemBoard
{
private:
    typedef std::vector<std::vector<GemData>> GemData2D;

    Uint8 nWidth;
    Uint8 nHeight;
    float fCellSize;
    GemData2D data;

public:
    GemBoard(Uint8 nWidth, Uint8 nHeight, float fCellSize);

    Uint8 getWidth() const;
    Uint8 getHeight() const;
    float getCellSize() const;

    bool isInside(int r, int c) const;
    bool isBlocked(int r, int c) const;
    void setBlocked(Uint8 r, Uint8 c, bool bBlocked);
    void setBlocked(Uint8 r, const std::vector<Uint8>& cols, bool bBlocked);

    Gem* getGem(int r, int c) const;
    void setGem(int r, int c, Gem* pGem);
    GemData* getData(int r, int c);
    GemData* getDataFromGem(Gem* pGem);

    // world position of a cell, vecOrigin is the position of the board's owner
    Vector2D getCellPosition(int r, int c, Vector2D vecOrigin) const;

    // the gems left, right, above and below a cell, empty cells are left out
    std::vector<Gem*> getAdjacentGems(int r, int c) const;
};
