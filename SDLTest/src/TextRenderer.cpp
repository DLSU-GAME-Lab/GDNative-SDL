#include "TextRenderer.h"
#include "CameraManager.h"
#include "Camera.h"
#include "TextureManager.h"
#include <algorithm>

TextRenderer::TextRenderer() :ARenderer("TextRenderer")
{
    this->strFontFile = "";
    this->strFontKey = "";
    this->nFontSize = 12;
    this->strText = "";
    this->bDirty = false;

    this->pTexture = NULL;
    this->nCacheHandle = 0;
    this->pRenderer = RendererContext::getInstance()->getRenderer();
    this->flipX = false;
    this->flipY = false;
    this->dAngle = 0.0;
    this->texSize = Vector2D(0.0f, 0.0f);
    this->pivot = Vector2D(0.5f, 0.5f);
    this->mColor = SDL_Color(255, 255, 255, 255);
    this->bCropEnabled = false;
    this->fScrollOffset = 0.f;
    this->fViewHeight = 0.f;
    this->nTextureEpoch = TextureManager::getEpoch();

    //SDL_Point anchor = { texW / 2,texH / 2 };
    mDestRect.x = 0;
    mDestRect.y = 0;
    mDestRect.w = this->texSize.x;
    mDestRect.h = this->texSize.y;
}

TextRenderer::~TextRenderer()
{
    this->releaseTexture();
}

// releaseTexture: the texture belongs to the cache, which keeps it for a while in case the same text comes back
void TextRenderer::releaseTexture()
{
    if (this->nCacheHandle != 0)
    {
        FontManager* pFonts = FontManager::getInstance();
        if (pFonts) pFonts->releaseText(this->nCacheHandle);
    }

    this->nCacheHandle = 0;
    this->pTexture = NULL;
}
void TextRenderer::initialize()
{
    // the texture is created later by loadFromText, so there is nothing to report if it is missing here
    if (pTexture != NULL)
    {

        float fw, fh;
        if (SDL_GetTextureSize(pTexture, &fw, &fh))
        {
            this->texSize = Vector2D(fw, fh);
        }

        if (mDestRect.w <= 0) mDestRect.w = this->texSize.x;
        if (mDestRect.h <= 0) mDestRect.h = this->texSize.y;
    }
}
void TextRenderer::perform()
{
    // after a render device reset the text texture is gone: rasterize it again (the old one is
    // destroyed by refresh). One integer compare per frame otherwise.
    if (this->nTextureEpoch != TextureManager::getEpoch())
    {
        this->nTextureEpoch = TextureManager::getEpoch();
        this->refresh(true);
    }

    // the text, font or size changed since the last frame
    if (this->bDirty) this->refresh();

    AGameObject* owner = this->getOwner();
    Camera* pCam = CameraManager::getInstance()->getCurrentCamera();
    SDL_FRect srcRect = {};

    if (owner)
    {
        this->dAngle = -owner->getRot();

        Vector2D scale = owner->getScale();
        Vector2D size = this->texSize * scale;
        Vector2D pos = owner->getPos();
        pos -= size * this->pivot;

        mDestRect.x = pos.x;
        mDestRect.y = pos.y;
        mDestRect.w = size.x;
        mDestRect.h = size.y;


        if (!owner->getIsScreenObject())
        {
            mDestRect = pCam->worldToScreenRect(mDestRect);
        }

        // the parent lookup is only needed when cropping
        AGameObject* pParent = this->bCropEnabled ? owner->getParent() : NULL;
        SpriteRenderer* pSpriteRenderer = NULL;
        if (pParent)
        {
            pSpriteRenderer = (SpriteRenderer*)pParent->findComponentByName("SpriteRenderer");
        }

        if (pParent && pSpriteRenderer)
        {
            SDL_FRect parentRect = pSpriteRenderer->getRect();
            SDL_FRect croppedSrcRect;

            if (SDL_GetRectIntersectionFloat(&parentRect, &mDestRect, &croppedSrcRect))
            {
                // offset in screen (dest) pixels between the cropped area and the original dest rect
                float offsetX = croppedSrcRect.x - mDestRect.x;
                float offsetY = croppedSrcRect.y - mDestRect.y;

                // Set destination to the cropped rectangle (this is in screen coords)
                mDestRect = croppedSrcRect;

                // Map dest (screen) pixels back to texture (source) pixels using the owner's scale.
                // size = texSize * scale earlier, so 1 source-pixel = scale pixels on screen.
                Vector2D scale = owner->getScale();

                // avoid division by zero
                float invScaleX = (scale.x != 0.0f) ? (1.0f / scale.x) : 1.0f;
                float invScaleY = (scale.y != 0.0f) ? (1.0f / scale.y) : 1.0f;

                // compute source rect in texture pixel coordinates
                srcRect.x = offsetX * invScaleX;                         // how many texture pixels from left
                srcRect.y = this->fScrollOffset + (offsetY * invScaleY); // add scroll offset (texture pixels)
                srcRect.w = croppedSrcRect.w * invScaleX;                // width in texture pixels
                srcRect.h = croppedSrcRect.h * invScaleY;                // height in texture pixels

                // clamp source rect to valid texture bounds just in case
                if (srcRect.x < 0) srcRect.x = 0;
                if (srcRect.y < 0) srcRect.y = 0;
                if (srcRect.x + srcRect.w > texSize.x) srcRect.w = texSize.x - srcRect.x;
                if (srcRect.y + srcRect.h > texSize.y) srcRect.h = texSize.y - srcRect.y;
            }
        }
    }

    if (pTexture && this->inCameraView(mDestRect))
    {
        // GPU draw call: theoretical O(1), but expensive constant cost.
        SDL_SetTextureColorMod(pTexture, mColor.r, mColor.g, mColor.b);
        SDL_SetTextureAlphaMod(pTexture, mColor.a);
        SDL_FRect* pSrcRect = NULL;
        if (srcRect.w != 0 && srcRect.h != 0)
        {
            pSrcRect = &srcRect;
        }
        if (this->flipX && this->flipY) SDL_RenderTextureRotated(pRenderer, pTexture, pSrcRect, &mDestRect, this->dAngle - 180.0f, NULL, SDL_FLIP_NONE);
        else if (this->flipX) SDL_RenderTextureRotated(pRenderer, pTexture, pSrcRect, &mDestRect, this->dAngle, NULL, SDL_FLIP_HORIZONTAL);
        else if (this->flipY) SDL_RenderTextureRotated(pRenderer, pTexture, pSrcRect, &mDestRect, this->dAngle, NULL, SDL_FLIP_VERTICAL);
        else SDL_RenderTextureRotated(pRenderer, pTexture, pSrcRect, &mDestRect, this->dAngle, NULL, SDL_FLIP_NONE);
    }
}
void TextRenderer::drawWidget()
{

}

void TextRenderer::setText(const std::string& strText)
{
    // the same text only needs a new texture if there is none yet (for example after a failed load)
    if (strText != this->strText || (this->pTexture == NULL && !strText.empty())) this->bDirty = true;
    this->strText = strText;
}

void TextRenderer::setFont(const std::string& strFont)
{
    if (strFont == this->strFontFile) return;

    this->strFontFile = strFont;
    this->strFontKey = FontManager::getFontKey(strFont);
    this->bDirty = true;
}

void TextRenderer::setFontSize(int nFontSize)
{
    if (nFontSize == this->nFontSize) return;

    this->nFontSize = nFontSize;
    this->bDirty = true;
}

// refresh: takes the white texture of the text from FontManager's text cache (it is rasterized on the first
// request only) and gives the old one back. The renderer color tints it in perform, so changing the color
// never needs this. The font is loaded on first use, and a size that is not open yet is added.
void TextRenderer::refresh(bool bForce)
{
    if (!this->bDirty && !bForce) return;
    this->bDirty = false;

    SDL_Texture* newTex = NULL;
    TextCache::Handle nNewHandle = 0;
    if (!this->strText.empty())
    {
        FontManager* pFonts = FontManager::getInstance();
        if (this->strFontKey.empty())
        {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[TextRenderer] no font set for the text '%s'", this->strText.c_str());
        }
        else if (pFonts->loadFont(this->strFontFile, this->strFontKey, this->nFontSize))
        {
            nNewHandle = pFonts->acquireText(this->pRenderer, this->strFontKey, this->nFontSize, this->strText, &newTex);
        }
    }

    // the new texture is taken before the old one is given back, so the same text costs nothing
    this->releaseTexture();

    if (!newTex)
    {
        this->texSize = Vector2D(0.0f, 0.0f);
        return;
    }

    this->pTexture = newTex;
    this->nCacheHandle = nNewHandle;

    float fw = 0.0f, fh = 0.0f;
    if (SDL_GetTextureSize(pTexture, &fw, &fh))
    {
        this->texSize = Vector2D(fw, fh);
    }

    if (mDestRect.w <= 0) mDestRect.w = this->texSize.x;
    if (mDestRect.h <= 0) mDestRect.h = this->texSize.y;
}

Vector2D TextRenderer::getTextSize()
{
    this->refresh();
    return this->texSize;
}

void TextRenderer::loadFromText(std::string fontType, int nFontSize, std::string strText, SDL_Color textColor)
{
    this->setFont(fontType);
    this->setFontSize(nFontSize);
    this->setText(strText);
    this->setColor(textColor);
    this->refresh(true);
}

void TextRenderer::resetText()
{
    this->bDirty = false;
    if (this->pTexture == NULL) return;
    this->releaseTexture();
    this->texSize = Vector2D(0.0f, 0.0f);
}

void TextRenderer::onAttach()
{
    this->initialize();
}
float TextRenderer::getTextHeight()
{
    this->refresh();
    return this->mDestRect.h;
}
void TextRenderer::setCropEnabled(bool bCropEnabled)
{
    this->bCropEnabled = bCropEnabled;
}

void TextRenderer::setPivot(Vector2D pivot)
{
    this->pivot = Vector2D(SDL_clamp(pivot.x, 0, 1), SDL_clamp(pivot.y, 0, 1));
}

float TextRenderer::getScrollOffset()
{
    return this->fScrollOffset;
}

void TextRenderer::setScrollOffset(float fOffset)
{
    float maxOffset = std::max(0.0f, texSize.y - fViewHeight);
    fScrollOffset = SDL_clamp(fOffset, 0.0f, maxOffset);

}

void TextRenderer::setViewHeight(float fViewHeight)
{
    this->fViewHeight = fViewHeight;
}

float TextRenderer::getViewHeight()
{
    return this->fViewHeight;
}