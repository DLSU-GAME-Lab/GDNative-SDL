#pragma once
#include "AGameObject.h"
#include "TextRenderer.h"

class Text :public AGameObject
{
private:
	std::string strFontName;
	std::string strMessage;
	int nFontSize;
	SDL_Color color;
	Vector2D fVecPivot;

public:
	Text(const std::string& strName, std::string strFontName, int nFontSize, float fRot = 0.0f, bool bFlipX = false);
	virtual ~Text();

	// message, font, size, color and pivot can be set at any time, also before the
	// text is attached or initialized; each one is passed on to the TextRenderer
	void setMessage(const std::string& strMessage);
	void modifyText(std::string strNewText);
	std::string getMessage();
	void setFont(const std::string& strFontName);   // a font file name ("Roboto.ttf")
	void setFontSize(int nFontSize);
	void setColor(SDL_Color color);
	void setPivot(Vector2D fVecPivot);

	const std::string& getFont() const;
	int getFontSize() const;
	SDL_Color getColor() const;
	void initialize() override;
};