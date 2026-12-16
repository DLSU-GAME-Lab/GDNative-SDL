// ---------------------------------------------------------------------------
// Responsibilities: turn a RigPose into quads and draw them. Per frame cost is O(B + S) for B bones
// and S slots, plus one SDL_RenderGeometry call for every run of slots that share a texture.
// ---------------------------------------------------------------------------

#include "RigRenderer.h"
#include "RigManager.h"
#include "TextureManager.h"
#include "ShaderManager.h"
#include "RigLightManager.h"
#include "AGameObject.h"
#include <algorithm>
#include <cmath>

RigRenderer::RigRenderer(const std::string& strRigKey)
    : ARenderer("RigRenderer"), strRigKey(strRigKey), pData(nullptr), pPose(nullptr),
    bShimmer(false), bSweep(false), bHasStyle(false), fShimmerSpeed(0.45f), fShimmerCooldown(5.0f),
    fShimmerOffset(0.0f), fShimmerStagger(0.0f), bLighting(false), bMask(false), fMaskDiameter(0.0f), pMaskTarget(nullptr),
    nMaskTargetSize(0), nMaskEpoch(0), bMaskWarned(false), nTextureEpoch(0), bTexturesMissing(true), nWaitFrames(0)
{}

RigRenderer::~RigRenderer()
{
    delete this->pPose;
    this->pPose = nullptr;

    if (this->pMaskTarget) SDL_DestroyTexture(this->pMaskTarget);
    this->pMaskTarget = nullptr;
}

// resolve: O(1) once the rig is there. Until then one hash lookup per call.
bool RigRenderer::resolve()
{
    if (this->pPose) return true;

    RigManager* pRigs = RigManager::getInstance();
    this->pData = pRigs ? pRigs->getData(this->strRigKey) : nullptr;

    if (!this->pData)
    {
        // a rig that is still loading in the background is normal; one that never shows up is a mistake
        if (++this->nWaitFrames == WARN_AFTER_FRAMES)
        {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "[RigRenderer] rig '%s' is still not loaded after %d frames: is it in the scene's ResourceGroup?",
                this->strRigKey.c_str(), WARN_AFTER_FRAMES);
        }
        return false;
    }

    this->pPose = new RigPose(this->pData);

    this->vecSlot.assign(this->pData->vecSlot.size(), SlotState());
    for (size_t i = 0; i < this->vecSlot.size(); i++)
    {
        const RigSlotData& slot = this->pData->vecSlot[i];
        SlotState& state = this->vecSlot[i];

        state.bVisible = slot.bVisible;
        state.strNormalKey = slot.strTexture + ShaderManager::normalSuffix();
        state.strMaskKey = slot.strTexture + ShaderManager::maskSuffix();

        const int nTexture = this->pData->findTexture(slot.strTexture);
        state.bMapsDeclared = nTexture >= 0 && !this->pData->vecTexture[nTexture].strNormalPath.empty();
    }

    this->vecVertex.reserve(this->pData->vecSlot.size() * 4);
    this->vecIndex.reserve(this->pData->vecSlot.size() * 6);

    this->nWaitFrames = 0;
    this->refreshTextures();
    return true;
}

// refreshTextures: O(S) lookups. Runs when the epoch changed (render device reset) and while a texture is missing.
void RigRenderer::refreshTextures()
{
    TextureManager* pTextures = TextureManager::getInstance();
    this->nTextureEpoch = TextureManager::getEpoch();
    this->bTexturesMissing = false;

    for (size_t i = 0; i < this->vecSlot.size(); i++)
    {
        const RigSlotData& slot = this->pData->vecSlot[i];
        SlotState& state = this->vecSlot[i];

        state.pTexture = pTextures ? pTextures->get(slot.strTexture) : nullptr;
        state.fWidth = 0.0f;
        state.fHeight = 0.0f;

        if (state.pTexture)
        {
            SDL_GetTextureSize(state.pTexture, &state.fWidth, &state.fHeight);
        }
        else if (!slot.strTexture.empty())
        {
            this->bTexturesMissing = true;
        }

        // the maps are separate textures that may arrive after the picture: keep looking while the file lists one
        state.bNormal = false;
        state.bMask = false;
        if ((this->bShimmer || this->bLighting) && pTextures)
        {
            state.bNormal = pTextures->get(state.strNormalKey) != nullptr;
            state.bMask = pTextures->get(state.strMaskKey) != nullptr;
            // not for ever: a group that did not ask for the maps (addRig without bWithMaps) never gets them
            if (state.bMapsDeclared && !state.bNormal && this->nWaitFrames < WARN_AFTER_FRAMES) this->bTexturesMissing = true;
        }
    }

    if (this->bTexturesMissing && ++this->nWaitFrames == WARN_AFTER_FRAMES)
    {
        for (size_t i = 0; i < this->vecSlot.size(); i++)
        {
            if (!this->vecSlot[i].pTexture && !this->pData->vecSlot[i].strTexture.empty())
            {
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "[RigRenderer] rig '%s': texture '%s' of slot '%s' is not loaded",
                    this->strRigKey.c_str(), this->pData->vecSlot[i].strTexture.c_str(), this->pData->vecSlot[i].strName.c_str());
            }
            else if ((this->bShimmer || this->bLighting) && this->vecSlot[i].bMapsDeclared && !this->vecSlot[i].bNormal)
            {
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "[RigRenderer] rig '%s': the normal map '%s' of slot '%s' is not loaded "
                    "(ResourceGroup::addRig needs bWithMaps = true), the slot is drawn plain",
                    this->strRigKey.c_str(), this->vecSlot[i].strNormalKey.c_str(), this->pData->vecSlot[i].strName.c_str());
            }
        }
    }
}

RigPose* RigRenderer::getPose()
{
    this->resolve();
    return this->pPose;
}

Vector2D RigRenderer::screenToRig(const Vector2D& screenPoint) const
{
    return this->matRoot.inverse().transformPoint(screenPoint);
}

// perform: O(B + S)
void RigRenderer::perform()
{
    if (!this->resolve()) return;
    if (this->bTexturesMissing || this->nTextureEpoch != TextureManager::getEpoch()) this->refreshTextures();

    AGameObject* pOwner = this->getOwner();

    // The owner's transform is the root of the pose (rotation counter-clockwise, like AGameObject::getRot()), in
    // screen space from here on: every corner below is already a screen position.
    const Vector2D ownerPos = pOwner->getPos();
    const Vector2D ownerScale = pOwner->getScale();
    float fCameraAngle = 0.0f;   // the lights stand in the world: the camera turns them with the scene
    if (pOwner->getIsScreenObject())
    {
        this->matRoot = RigMatrix::fromTRS(ownerPos, pOwner->getRot(), ownerScale);
    }
    else
    {
        // The camera tells where the object stands (one point), how much it magnifies and how much it turns (what it does
        // to a step along each axis). Its reflection is left out on purpose: SpriteRenderer never mirrors a sprite either,
        // and a camera whose world y points up would otherwise show the rig upside down.
        Camera* pCam = CameraManager::getInstance()->getCurrentCamera();
        const Vector2D screen = pCam->worldToScreenPoint(ownerPos);
        const Vector2D axisX = pCam->worldToScreenPoint(ownerPos + Vector2D(1.0f, 0.0f)) - screen;
        const Vector2D axisY = pCam->worldToScreenPoint(ownerPos + Vector2D(0.0f, 1.0f)) - screen;
        const float fZoomX = std::sqrt(axisX.x * axisX.x + axisX.y * axisX.y);
        const float fZoomY = std::sqrt(axisY.x * axisY.x + axisY.y * axisY.y);
        fCameraAngle = std::atan2(-axisX.y, axisX.x) * RIG_RAD_TO_DEG;

        this->matRoot = RigMatrix::fromTRS(screen, pOwner->getRot() + fCameraAngle,
            Vector2D(ownerScale.x * fZoomX, ownerScale.y * fZoomY));
    }

    this->pPose->setRootMatrix(this->matRoot);
    this->pPose->updateWorld();

    const float fTintR = this->mColor.r / 255.0f;
    const float fTintG = this->mColor.g / 255.0f;
    const float fTintB = this->mColor.b / 255.0f;
    const float fTintA = this->mColor.a / 255.0f;

    // the circle mask: from here on the rig is drawn into a texture, so every corner is shifted by the texture's place on the screen
    MaskPass maskPass;
    bool bMasked = false;
    float fOriginX = 0.0f;
    float fOriginY = 0.0f;
    if (this->bMask)
    {
        bMasked = this->beginMask(maskPass);
        if (bMasked)
        {
            const Vector2D maskCenter = this->matRoot.getPosition() + this->maskOffset;
            fOriginX = std::floor(maskCenter.x - maskPass.fSize * 0.5f + 0.5f);
            fOriginY = std::floor(maskCenter.y - maskPass.fSize * 0.5f + 0.5f);
        }
    }

    this->vecVertex.clear();
    this->vecIndex.clear();
    SDL_Texture* pBatchTexture = nullptr;
    ShaderMaterial* pBatchMaterial = nullptr;
    float fBatchPhase = -1.0f;
    float fBatchFlipX = 1.0f;
    RigLightMaterial* pBatchLit = nullptr;
    RigLightUniforms batchUniforms;
    ShaderManager* pShaders = this->bShimmer ? ShaderManager::getInstance() : nullptr;
    const bool bShaders = pShaders && pShaders->isSupported();
    RigLightManager* pLights = this->bLighting ? RigLightManager::getInstance() : nullptr;
    const bool bLights = pLights && pLights->isSupported();

    for (size_t i = 0; i < this->vecSlot.size(); i++)
    {
        const SlotState& state = this->vecSlot[i];
        if (!state.bVisible || !state.pTexture) continue;

        const RigSlotData& slot = this->pData->vecSlot[i];
        const float fAlpha = slot.color.a * fTintA;
        if (fAlpha <= 0.0f) continue;

        // slot space -> world: the bone's world matrix, then the slot's own placement on the bone
        const RigMatrix matrix = this->pPose->getWorld(slot.nBone) * RigMatrix::fromTRS(slot.offset, slot.fRotation, slot.scale);

        // the corners of the picture, the pivot being the point that sits on the bone (y is down, like the texture)
        const float fLeft = -slot.pivot.x * state.fWidth;
        const float fRight = (1.0f - slot.pivot.x) * state.fWidth;
        const float fTop = -slot.pivot.y * state.fHeight;
        const float fBottom = (1.0f - slot.pivot.y) * state.fHeight;
        const float afCornerX[4] = { fLeft, fRight, fRight, fLeft };
        const float afCornerY[4] = { fTop, fTop, fBottom, fBottom };
        const float afU[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
        const float afV[4] = { 0.0f, 0.0f, 1.0f, 1.0f };

        SDL_Vertex aVertex[4];
        float fMinX = 0.0f, fMinY = 0.0f, fMaxX = 0.0f, fMaxY = 0.0f;

        for (int c = 0; c < 4; c++)
        {
            const Vector2D point = matrix.transformPoint(Vector2D(afCornerX[c], afCornerY[c]));

            aVertex[c].position.x = point.x - fOriginX;
            aVertex[c].position.y = point.y - fOriginY;
            aVertex[c].color.r = slot.color.r * fTintR;
            aVertex[c].color.g = slot.color.g * fTintG;
            aVertex[c].color.b = slot.color.b * fTintB;
            aVertex[c].color.a = fAlpha;
            aVertex[c].tex_coord.x = afU[c];
            aVertex[c].tex_coord.y = afV[c];

            if (c == 0)
            {
                fMinX = fMaxX = point.x;
                fMinY = fMaxY = point.y;
            }
            else
            {
                fMinX = std::min(fMinX, point.x);
                fMaxX = std::max(fMaxX, point.x);
                fMinY = std::min(fMinY, point.y);
                fMaxY = std::max(fMaxY, point.y);
            }
        }

        // nothing of this slot is on the screen
        SDL_FRect bounds = { fMinX, fMinY, fMaxX - fMinX, fMaxY - fMinY };
        if (!this->inCameraView(bounds)) continue;

        // The static lighting, when it is on: a part without a normal map is lit as a flat surface (empty key), without a
        // mask it has no rim. The material takes the part's own uniforms: where its x and y axes point on the screen (the
        // normals are turned with them, a mirrored part flips them) and the lights as the camera sees them.
        RigLightMaterial* pLit = nullptr;
        RigLightUniforms litUniforms;
        if (bLights)
        {
            pLit = pLights->getMaterial(state.bNormal ? state.strNormalKey : std::string(), state.bMask ? state.strMaskKey : std::string());
            if (pLit)
            {
                const float fLengthX = std::sqrt(matrix.a * matrix.a + matrix.b * matrix.b);
                const float fLengthY = std::sqrt(matrix.c * matrix.c + matrix.d * matrix.d);
                float afOrientation[4] = { 1.0f, 0.0f, 0.0f, 1.0f };
                if (fLengthX > 1e-6f && fLengthY > 1e-6f)
                {
                    afOrientation[0] = matrix.a / fLengthX;
                    afOrientation[1] = matrix.b / fLengthX;
                    afOrientation[2] = matrix.c / fLengthY;
                    afOrientation[3] = matrix.d / fLengthY;
                }
                this->lighting.pack(afOrientation, fCameraAngle, litUniforms);
            }
        }

        // A slot with a normal map runs through the shimmer shader (as a sprite does: always when it has the map, without one only
        // while a sweep passes); phase -1 = no sweep. Not when the lighting took the slot.
        ShaderMaterial* pMaterial = nullptr;
        float fPhase = -1.0f;
        if (bShaders && !pLit)
        {
            const bool bSweeping = this->bSweep && this->getShimmerPhase((float)i * this->fShimmerStagger, fPhase);
            if (!bSweeping) fPhase = -1.0f;

            if (bSweeping || state.bNormal)
            {
                pMaterial = pShaders->getShimmerMaterial(state.bNormal ? state.strNormalKey : std::string(),
                    state.bMask ? state.strMaskKey : std::string());
            }
        }

        // a mirrored part (a negative scale somewhere up the chain) flips the normals; the shader cannot turn them with the
        // part, which is exact in the setup pose (the slots turn back by their bones) and a little off for a part that swings far
        const float fFlipX = (matrix.a * matrix.d - matrix.b * matrix.c) < 0.0f ? -1.0f : 1.0f;

        // a different texture, or a slot with a material (its uniforms are its own), ends the current run
        if (pMaterial || pLit || pBatchMaterial || pBatchLit || state.pTexture != pBatchTexture)
        {
            this->drawBatch(pBatchTexture, pBatchMaterial, fBatchPhase, fBatchFlipX, pBatchLit, &batchUniforms);
            pBatchTexture = state.pTexture;
            pBatchMaterial = pMaterial;
            fBatchPhase = fPhase;
            fBatchFlipX = fFlipX;
            pBatchLit = pLit;
            if (pLit) batchUniforms = litUniforms;
        }

        const int nBase = (int)this->vecVertex.size();
        for (int c = 0; c < 4; c++) this->vecVertex.push_back(aVertex[c]);
        this->vecIndex.push_back(nBase);
        this->vecIndex.push_back(nBase + 1);
        this->vecIndex.push_back(nBase + 2);
        this->vecIndex.push_back(nBase);
        this->vecIndex.push_back(nBase + 2);
        this->vecIndex.push_back(nBase + 3);
    }

    this->drawBatch(pBatchTexture, pBatchMaterial, fBatchPhase, fBatchFlipX, pBatchLit, &batchUniforms);

    if (bMasked) this->endMask(maskPass, fOriginX, fOriginY);
}

// drawBatch: one SDL_RenderGeometry call for the quads collected so far, with the material bound around it when there is one
void RigRenderer::drawBatch(SDL_Texture* pTexture, ShaderMaterial* pMaterial, float fPhase, float fFlipX, RigLightMaterial* pLitMaterial, const RigLightUniforms* pLitUniforms)
{
    if (pTexture && !this->vecVertex.empty())
    {
        // the vertices carry the colour; a colour or alpha mod left on the texture by a sprite would be applied twice
        SDL_SetTextureColorMod(pTexture, 255, 255, 255);
        SDL_SetTextureAlphaMod(pTexture, 255);

        if (pMaterial)
        {
            ShimmerUniforms u = this->bHasStyle ? this->style : ShaderManager::getInstance()->getDefaultStyle();
            u.phase = fPhase;
            u.flipX = fFlipX;
            u.flipY = 1.0f;
            pMaterial->setShimmerUniforms(u);
            pMaterial->bind(this->pRenderer);
        }
        else if (pLitMaterial)
        {
            pLitMaterial->setUniforms(*pLitUniforms);
            pLitMaterial->bind(this->pRenderer);
        }

        if (!SDL_RenderGeometry(this->pRenderer, pTexture, this->vecVertex.data(), (int)this->vecVertex.size(),
            this->vecIndex.data(), (int)this->vecIndex.size()))
        {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[RigRenderer] SDL_RenderGeometry failed: %s", SDL_GetError());
        }

        if (pMaterial) ShaderMaterial::unbind(this->pRenderer);
        else if (pLitMaterial) RigLightMaterial::unbind(this->pRenderer);
    }

    this->vecVertex.clear();
    this->vecIndex.clear();
}

// setLighting: the maps may not be looked up yet, so the next draw looks again
void RigRenderer::setLighting(const RigLighting& lighting)
{
    this->lighting = lighting;
    this->bLighting = true;
    this->bTexturesMissing = true;
    this->nWaitFrames = 0;
}

void RigRenderer::clearLighting()
{
    this->bLighting = false;
}

void RigRenderer::setCircleMask(const std::string& strMaskKey, const Vector2D& centerOffset, float fDiameter)
{
    this->strMaskKey = strMaskKey;
    this->maskOffset = centerOffset;
    this->fMaskDiameter = fDiameter;
    this->bMask = fDiameter > 0.0f;
}

void RigRenderer::clearCircleMask()
{
    this->bMask = false;
}

// beginMask: the rig is drawn into a texture the size of the circle, at MASK_OVERSAMPLE pixels per screen unit. False when the
// mask cannot be used (the picture of the circle is not loaded yet, the texture cannot be made): the rig is drawn plain.
bool RigRenderer::beginMask(MaskPass& passOut)
{
    SDL_Texture* pCircle = TextureManager::getInstance()->get(this->strMaskKey);
    if (!pCircle)
    {
        if (!this->bMaskWarned)
        {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "[RigRenderer] rig '%s': the mask texture '%s' is not loaded, the rig is drawn without the mask",
                this->strRigKey.c_str(), this->strMaskKey.c_str());
            this->bMaskWarned = true;
        }
        return false;
    }

    const int nPixels = (int)std::ceil(this->fMaskDiameter * MASK_OVERSAMPLE);
    if (this->pMaskTarget && (this->nMaskTargetSize != nPixels || this->nMaskEpoch != TextureManager::getEpoch()))
    {
        SDL_DestroyTexture(this->pMaskTarget);
        this->pMaskTarget = nullptr;
    }

    if (!this->pMaskTarget)
    {
        this->pMaskTarget = SDL_CreateTexture(this->pRenderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, nPixels, nPixels);
        if (!this->pMaskTarget)
        {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[RigRenderer] rig '%s': the mask texture failed: %s, the mask is off",
                this->strRigKey.c_str(), SDL_GetError());
            this->bMask = false;
            return false;
        }
        SDL_SetTextureBlendMode(this->pMaskTarget, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
        this->nMaskTargetSize = nPixels;
        this->nMaskEpoch = TextureManager::getEpoch();
    }

    passOut.pPreviousTarget = SDL_GetRenderTarget(this->pRenderer);
    SDL_GetRenderDrawColor(this->pRenderer, &passOut.nR, &passOut.nG, &passOut.nB, &passOut.nA);
    passOut.fSize = (float)nPixels / MASK_OVERSAMPLE;

    if (!SDL_SetRenderTarget(this->pRenderer, this->pMaskTarget))
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[RigRenderer] rig '%s': SDL_SetRenderTarget failed: %s", this->strRigKey.c_str(), SDL_GetError());
        return false;
    }
    SDL_SetRenderScale(this->pRenderer, MASK_OVERSAMPLE, MASK_OVERSAMPLE);
    SDL_SetRenderDrawColor(this->pRenderer, 0, 0, 0, 0);
    SDL_RenderClear(this->pRenderer);
    return true;
}

// endMask: the circle keeps only what is inside it (colour and alpha are multiplied by the alpha of the picture), then the texture
// goes on the screen, at the place the corners were shifted from
void RigRenderer::endMask(const MaskPass& pass, float fOriginX, float fOriginY)
{
    SDL_Texture* pCircle = TextureManager::getInstance()->get(this->strMaskKey);
    if (pCircle)
    {
        const SDL_BlendMode multiply = SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ZERO, SDL_BLENDFACTOR_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
            SDL_BLENDFACTOR_ZERO, SDL_BLENDFACTOR_SRC_ALPHA, SDL_BLENDOPERATION_ADD);
        SDL_BlendMode previous = SDL_BLENDMODE_BLEND;
        SDL_GetTextureBlendMode(pCircle, &previous);
        SDL_SetTextureBlendMode(pCircle, multiply);

        const SDL_FRect whole = { 0.0f, 0.0f, pass.fSize, pass.fSize };
        SDL_RenderTexture(this->pRenderer, pCircle, NULL, &whole);
        SDL_SetTextureBlendMode(pCircle, previous);
    }

    SDL_SetRenderTarget(this->pRenderer, pass.pPreviousTarget);
    SDL_SetRenderDrawColor(this->pRenderer, pass.nR, pass.nG, pass.nB, pass.nA);

    const SDL_FRect dest = { fOriginX, fOriginY, pass.fSize, pass.fSize };
    SDL_RenderTexture(this->pRenderer, this->pMaskTarget, NULL, &dest);
}

// setLit / setShimmer: the maps may not be looked up yet, so the next draw looks again
void RigRenderer::setLit(bool bEnabled)
{
    this->bShimmer = bEnabled;
    this->bSweep = false;
    this->bTexturesMissing = true;
    this->nWaitFrames = 0;
}

void RigRenderer::setShimmer(bool bEnabled)
{
    this->bShimmer = bEnabled;
    this->bSweep = true;
    this->bTexturesMissing = true;
    this->nWaitFrames = 0;
}

void RigRenderer::setShimmerTiming(float fSpeed, float fCooldown, float fOffset)
{
    this->fShimmerSpeed = fSpeed;
    this->fShimmerCooldown = fCooldown;
    this->fShimmerOffset = fOffset;
}

void RigRenderer::setShimmerStyle(const ShimmerUniforms& style)
{
    this->style = style;
    this->bHasStyle = true;
}

// Sweep timing comes from the clock, like on a sprite: every cycle is one sweep (1 / speed seconds) followed by the
// cooldown. False while resting.
bool RigRenderer::getShimmerPhase(float fExtraOffset, float& fPhase) const
{
    if (this->fShimmerSpeed <= 0.0f) return false;

    const double dSweep = 1.0 / this->fShimmerSpeed;
    const double dCycle = dSweep + this->fShimmerCooldown;
    const double dTime = std::fmod((double)SDL_GetTicks() / 1000.0 + this->fShimmerOffset + fExtraOffset, dCycle);
    if (dTime >= dSweep) return false;

    fPhase = (float)(dTime / dSweep);
    return true;
}

// findSlot: O(S). Needs the rig to be loaded.
int RigRenderer::findSlot(const std::string& strSlotName) const
{
    return this->pData ? this->pData->findSlot(strSlotName) : -1;
}

void RigRenderer::setSlotVisible(int nSlot, bool bVisible)
{
    if (nSlot < 0 || nSlot >= (int)this->vecSlot.size()) return;
    this->vecSlot[nSlot].bVisible = bVisible;
}

void RigRenderer::setSlotVisible(const std::string& strSlotName, bool bVisible)
{
    this->resolve();
    this->setSlotVisible(this->findSlot(strSlotName), bVisible);
}

bool RigRenderer::isSlotVisible(int nSlot) const
{
    return nSlot >= 0 && nSlot < (int)this->vecSlot.size() && this->vecSlot[nSlot].bVisible;
}
