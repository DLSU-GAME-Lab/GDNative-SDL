#pragma once
#include "SDL3_ttf/SDL_ttf.h"
#include "ARenderer.h"
#include "FontManager.h"
#include "RendererContext.h"
#include "AGameObject.h"
#include "SpriteRenderer.h"

class TextRenderer :public ARenderer
{
private:
    std::string strFontFile;   // as given to setFont(): a font file name or the key of a loaded font
    std::string strFontKey;    // the FontManager key of that font
    int nFontSize;
    std::string strText;
    bool bDirty;               // text, font or size changed since the texture was made

    SDL_Texture* pTexture;     // shared through FontManager's TextCache, never destroyed here
    TextCache::Handle nCacheHandle;
    SDL_FRect mDestRect;

    bool flipX, flipY;
    double dAngle;
    Vector2D texSize;
    Vector2D pivot;
    bool bCropEnabled;
    float fScrollOffset;
    float fViewHeight;
    int nTextureEpoch;         // TextureManager's epoch when the texture was made: after a render device reset the text is rasterized again
    void releaseTexture();     // gives the cached texture back
public:
    TextRenderer();
    ~TextRenderer();

    void initialize(); // (when all resources are guaranteed to be loaded).
    void perform() override;
    void drawWidget() override;
    // Text, font and size can be changed at any time. A change only marks the texture
    // as out of date; it is rasterized once, when the text is next drawn or measured,
    // so changing several of them in one frame costs one render. The color (setColor)
    // only tints the texture and never re-renders it.
    void setText(const std::string& strText);
    void setFont(const std::string& strFont);   // a font file name ("Roboto.ttf") or the key of a loaded font
    void setFontSize(int nFontSize);
    const std::string& getText() const { return strText; }
    const std::string& getFont() const { return strFontFile; }
    int getFontSize() const { return nFontSize; }
    void refresh(bool bForce = false);          // rasterizes now if something changed
    Vector2D getTextSize();

    // sets all of the above in one call (kept for existing callers)
    // the text is rasterized in white and tinted by the renderer color, so the color is applied once
    void loadFromText(std::string fontType, int nFontSize, std::string strText, SDL_Color textColor);
    void resetText();
    void onAttach() override;
    float getTextHeight();
    void setCropEnabled(bool bbCropEnabled);

public:
    void setPivot(Vector2D pivot);
    float getScrollOffset();
    void setScrollOffset(float fOffset);
    void setViewHeight(float fViewHeight);
    float getViewHeight();

};