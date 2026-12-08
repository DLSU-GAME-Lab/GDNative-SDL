#include "Text.h"
#include "FontManager.h"
#include "Settings.h"

Text::Text(const std::string& strName, std::string strFontName, int nFontSize, float fRot, bool bFlipX) :
	AGameObject(strName)
{
	this->fVecScale = Vector2D(1);
	this->color = colorBlack;
	this->nFontSize = nFontSize;
	this->strFontName = strFontName;
	this->fVecPivot = Vector2D(0.5f, 0.5f);
	this->fRot = fRot;
}

Text::~Text()
{
	//Base class destructor is called automatically, don't call it explicitly
}

void Text::setMessage(const std::string& strMessage)
{
	this->strMessage = strMessage;
	if (TextRenderer* pRenderer = (TextRenderer*)this->findComponentByName("TextRenderer"))
	{
		pRenderer->setText(strMessage);
	}
}

// same as setMessage, kept for existing callers
void Text::modifyText(std::string strNewText)
{
	this->setMessage(strNewText);
}

std::string Text::getMessage()
{
	return this->strMessage;
}

void Text::setFont(const std::string& strFontName)
{
	this->strFontName = strFontName;
	if (TextRenderer* pRenderer = (TextRenderer*)this->findComponentByName("TextRenderer"))
	{
		pRenderer->setFont(strFontName);
	}
}

void Text::setFontSize(int nFontSize)
{
	this->nFontSize = nFontSize;
	if (TextRenderer* pRenderer = (TextRenderer*)this->findComponentByName("TextRenderer"))
	{
		pRenderer->setFontSize(nFontSize);
	}
}

void Text::setColor(SDL_Color color)
{
	this->color = color;
	if (TextRenderer* pRenderer = (TextRenderer*)this->findComponentByName("TextRenderer"))
	{
		pRenderer->setColor(color);
	}
}

void Text::setPivot(Vector2D fVecPivot)
{
	this->fVecPivot = fVecPivot;
	if (TextRenderer* pRenderer = (TextRenderer*)this->findComponentByName("TextRenderer"))
	{
		pRenderer->setPivot(fVecPivot);
	}
}

const std::string& Text::getFont() const
{
	return this->strFontName;
}

int Text::getFontSize() const
{
	return this->nFontSize;
}

SDL_Color Text::getColor() const
{
	return this->color;
}

void Text::initialize()
{
	if (this->findComponentByName("TextRenderer")) return;

	TextRenderer* pTextRenderer = new TextRenderer();
	this->attachComponent((AComponent*)pTextRenderer);

	// apply whatever was set before the text was attached
	pTextRenderer->setFont(this->strFontName);
	pTextRenderer->setFontSize(this->nFontSize);
	pTextRenderer->setText(this->strMessage);
	pTextRenderer->setColor(this->color);
	pTextRenderer->setPivot(this->fVecPivot);

	// rasterize now, so the size is known as soon as the text exists
	pTextRenderer->refresh();
}