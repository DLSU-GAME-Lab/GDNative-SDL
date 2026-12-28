#pragma once

enum class GemType
{
	WHITE = 0,
	RED,
	YELLOW,
	GREEN,
	BLUE,
	PURPLE,
	BOMB,			// the small bomb
	BOMB_BIG,
	ROW_CLEAR,
	COL_CLEAR,
	COLOR_CLEAR,
	CRATE_0,
	CRATE_1,
	CRATE_2,
};

// the colours are the only gems that match
inline bool isColour(GemType EType)
{
	return EType <= GemType::PURPLE;
}

// bombs and powerups, they move like gems but never match
inline bool isPowerup(GemType EType)
{
	return EType >= GemType::BOMB && EType < GemType::CRATE_0;
}

// crates never move, each state is one hit
inline bool isCrate(GemType EType)
{
	return EType >= GemType::CRATE_0;
}
