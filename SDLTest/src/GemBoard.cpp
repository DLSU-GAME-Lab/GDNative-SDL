#include "GemBoard.h"

GemBoard::GemBoard(Uint8 nWidth, Uint8 nHeight, float fCellSize)
{
    this->nWidth = nWidth;
    this->nHeight = nHeight;
    this->fCellSize = fCellSize;

    for (Uint8 r = 0; r < this->nHeight; r++)
    {
        std::vector<GemData> row;
        for (Uint8 c = 0; c < this->nWidth; c++)
        {
            row.push_back({ r, c, NULL, false });
        }

        this->data.push_back(row);
    }
}

Uint8 GemBoard::getWidth() const
{
    return this->nWidth;
}

Uint8 GemBoard::getHeight() const
{
    return this->nHeight;
}

float GemBoard::getCellSize() const
{
    return this->fCellSize;
}

bool GemBoard::isInside(int r, int c) const
{
    return r >= 0 && r < (int)this->nHeight && c >= 0 && c < (int)this->nWidth;
}

// cells outside the grid count as blocked
bool GemBoard::isBlocked(int r, int c) const
{
    if (!this->isInside(r, c)) return true;
    return this->data[r][c].blocked;
}

void GemBoard::setBlocked(Uint8 r, Uint8 c, bool bBlocked)
{
    if (!this->isInside(r, c)) return;
    this->data[r][c].blocked = bBlocked;
}

void GemBoard::setBlocked(Uint8 r, const std::vector<Uint8>& cols, bool bBlocked)
{
    if (r >= this->nHeight || cols.empty()) return;
    for (Uint8 c : cols)
    {
        if (c < this->nWidth)
            this->data[r][c].blocked = bBlocked;
    }
}

// the gem in a cell, NULL for an empty cell or one outside the grid
Gem* GemBoard::getGem(int r, int c) const
{
    if (!this->isInside(r, c)) return NULL;
    return this->data[r][c].gem;
}

void GemBoard::setGem(int r, int c, Gem* pGem)
{
    if (!this->isInside(r, c)) return;
    this->data[r][c].gem = pGem;
}

GemData* GemBoard::getData(int r, int c)
{
    if (!this->isInside(r, c)) return NULL;
    return &this->data[r][c];
}

// the cell the gem remembers being in
GemData* GemBoard::getDataFromGem(Gem* pGem)
{
    return this->getData(pGem->getRow(), pGem->getCol());
}

Vector2D GemBoard::getCellPosition(int r, int c, Vector2D vecOrigin) const
{
    Vector2D cellSize = Vector2D(this->fCellSize);
    Vector2D gridSize = Vector2D((float)this->nWidth, (float)this->nHeight);
    Vector2D pos = cellSize * (Vector2D((float)c, (float)r) - (gridSize * 0.5f));
    // screen space: y grows downward, so no flip
    pos += vecOrigin;
    return pos;
}

std::vector<Gem*> GemBoard::getAdjacentGems(int r, int c) const
{
    std::vector<Gem*> adjGems;
    Gem* arrNeighbours[4] = { this->getGem(r, c - 1), this->getGem(r, c + 1), this->getGem(r - 1, c), this->getGem(r + 1, c) };

    for (Gem* pGem : arrNeighbours)
    {
        if (pGem != NULL)
            adjGems.push_back(pGem);
    }

    return adjGems;
}
