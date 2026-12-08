// ---------------------------------------------------------------------------
// Responsibilities: the rig description, the key search and the easing curves.
// No rendering and no SDL calls: everything here can run on any thread.
// ---------------------------------------------------------------------------

#include "RigData.h"
#include <algorithm>
#include <cmath>

// ease: O(1)
float RigData::ease(RigCurve ECurve, float fT)
{
    fT = std::min(1.0f, std::max(0.0f, fT));

    switch (ECurve)
    {
    case RigCurve::SMOOTH:
        return fT * fT * (3.0f - 2.0f * fT);

    case RigCurve::QUAD_IN:
        return fT * fT;

    case RigCurve::QUAD_OUT:
        return 1.0f - (1.0f - fT) * (1.0f - fT);

    case RigCurve::QUAD_IN_OUT:
        return fT < 0.5f ? 2.0f * fT * fT : 1.0f - 2.0f * (1.0f - fT) * (1.0f - fT);

    case RigCurve::CUBIC_IN:
        return fT * fT * fT;

    case RigCurve::CUBIC_OUT:
    {
        const float fInv = 1.0f - fT;
        return 1.0f - fInv * fInv * fInv;
    }

    case RigCurve::CUBIC_IN_OUT:
    {
        if (fT < 0.5f) return 4.0f * fT * fT * fT;
        const float fInv = 1.0f - fT;
        return 1.0f - 4.0f * fInv * fInv * fInv;
    }

    case RigCurve::BACK_OUT:
    {
        const float fC1 = 1.70158f;
        const float fC3 = fC1 + 1.0f;
        const float fU = fT - 1.0f;
        return 1.0f + fC3 * fU * fU * fU + fC1 * fU * fU;
    }

    case RigCurve::BOUNCE_OUT:
    {
        const float fN1 = 7.5625f;
        const float fD1 = 2.75f;
        if (fT < 1.0f / fD1) return fN1 * fT * fT;
        if (fT < 2.0f / fD1) { fT -= 1.5f / fD1; return fN1 * fT * fT + 0.75f; }
        if (fT < 2.5f / fD1) { fT -= 2.25f / fD1; return fN1 * fT * fT + 0.9375f; }
        fT -= 2.625f / fD1;
        return fN1 * fT * fT + 0.984375f;
    }

    default:   // LINEAR, STEPPED
        return fT;
    }
}

const char* RigData::getCurveName(RigCurve ECurve)
{
    switch (ECurve)
    {
    case RigCurve::LINEAR: return "linear";
    case RigCurve::STEPPED: return "stepped";
    case RigCurve::SMOOTH: return "smooth";
    case RigCurve::QUAD_IN: return "quadIn";
    case RigCurve::QUAD_OUT: return "quadOut";
    case RigCurve::QUAD_IN_OUT: return "quadInOut";
    case RigCurve::CUBIC_IN: return "cubicIn";
    case RigCurve::CUBIC_OUT: return "cubicOut";
    case RigCurve::CUBIC_IN_OUT: return "cubicInOut";
    case RigCurve::BACK_OUT: return "backOut";
    case RigCurve::BOUNCE_OUT: return "bounceOut";
    default: return "?";
    }
}

bool RigData::findCurve(const std::string& strName, RigCurve& ECurveOut)
{
    for (int i = 0; i < (int)RigCurve::COUNT; i++)
    {
        if (strName == getCurveName((RigCurve)i))
        {
            ECurveOut = (RigCurve)i;
            return true;
        }
    }
    return false;
}

const char* RigData::getChannelName(RigChannel EChannel)
{
    switch (EChannel)
    {
    case RigChannel::ROTATE: return "rotate";
    case RigChannel::TRANSLATE: return "translate";
    case RigChannel::SCALE: return "scale";
    default: return "?";
    }
}

// sample: O(log K)
bool RigTrack::sample(float fTime, float& fX, float& fY) const
{
    if (this->vecKey.empty()) return false;

    const RigKey& first = this->vecKey.front();
    const RigKey& last = this->vecKey.back();

    if (fTime <= first.fTime)
    {
        fX = first.fValue[0];
        fY = first.fValue[1];
        return true;
    }

    if (fTime >= last.fTime)
    {
        fX = last.fValue[0];
        fY = last.fValue[1];
        return true;
    }

    // the first key that is after fTime; the one before it starts the span
    auto it = std::upper_bound(this->vecKey.begin(), this->vecKey.end(), fTime,
        [](float fValue, const RigKey& key) { return fValue < key.fTime; });

    const RigKey& next = *it;
    const RigKey& prev = *(it - 1);

    if (prev.ECurve == RigCurve::STEPPED)
    {
        fX = prev.fValue[0];
        fY = prev.fValue[1];
        return true;
    }

    const float fSpan = next.fTime - prev.fTime;
    const float fT = fSpan > 0.0f ? (fTime - prev.fTime) / fSpan : 1.0f;
    const float fE = RigData::ease(prev.ECurve, fT);

    fX = prev.fValue[0] + (next.fValue[0] - prev.fValue[0]) * fE;
    fY = prev.fValue[1] + (next.fValue[1] - prev.fValue[1]) * fE;
    return true;
}

int RigTrack::findKey(float fTime) const
{
    for (size_t i = 0; i < this->vecKey.size(); i++)
    {
        if (std::fabs(this->vecKey[i].fTime - fTime) <= KEY_EPSILON) return (int)i;
    }
    return -1;
}

// setKey: O(K)
int RigTrack::setKey(float fTime, float fX, float fY, RigCurve ECurve)
{
    const int nExisting = this->findKey(fTime);
    if (nExisting >= 0)
    {
        RigKey& key = this->vecKey[nExisting];
        key.fValue[0] = fX;
        key.fValue[1] = fY;
        key.ECurve = ECurve;
        return nExisting;
    }

    RigKey key;
    key.fTime = fTime;
    key.fValue[0] = fX;
    key.fValue[1] = fY;
    key.ECurve = ECurve;

    auto it = std::upper_bound(this->vecKey.begin(), this->vecKey.end(), fTime,
        [](float fValue, const RigKey& other) { return fValue < other.fTime; });
    it = this->vecKey.insert(it, key);
    return (int)(it - this->vecKey.begin());
}

void RigTrack::removeKey(int nIndex)
{
    if (nIndex < 0 || nIndex >= (int)this->vecKey.size()) return;
    this->vecKey.erase(this->vecKey.begin() + nIndex);
}

RigTrack* RigAnimationData::findTrack(int nBone, RigChannel EChannel)
{
    for (RigTrack& track : this->vecTrack)
    {
        if (track.nBone == nBone && track.EChannel == EChannel) return &track;
    }
    return nullptr;
}

const RigTrack* RigAnimationData::findTrack(int nBone, RigChannel EChannel) const
{
    for (const RigTrack& track : this->vecTrack)
    {
        if (track.nBone == nBone && track.EChannel == EChannel) return &track;
    }
    return nullptr;
}

RigTrack& RigAnimationData::getTrack(int nBone, RigChannel EChannel)
{
    RigTrack* pTrack = this->findTrack(nBone, EChannel);
    if (pTrack) return *pTrack;

    RigTrack track;
    track.nBone = nBone;
    track.EChannel = EChannel;
    this->vecTrack.push_back(track);
    return this->vecTrack.back();
}

float RigAnimationData::computeLastKeyTime() const
{
    float fLast = 0.0f;
    for (const RigTrack& track : this->vecTrack)
    {
        if (!track.vecKey.empty()) fLast = std::max(fLast, track.vecKey.back().fTime);
    }
    return fLast;
}

int RigData::addBone(const std::string& strBoneName, int nParent)
{
    RigBoneData bone;
    bone.strName = strBoneName;
    bone.nParent = nParent;
    this->vecBone.push_back(bone);
    return (int)this->vecBone.size() - 1;
}

int RigData::findBone(const std::string& strBoneName) const
{
    for (size_t i = 0; i < this->vecBone.size(); i++)
    {
        if (this->vecBone[i].strName == strBoneName) return (int)i;
    }
    return -1;
}

int RigData::findSlot(const std::string& strSlotName) const
{
    for (size_t i = 0; i < this->vecSlot.size(); i++)
    {
        if (this->vecSlot[i].strName == strSlotName) return (int)i;
    }
    return -1;
}

int RigData::findAnimation(const std::string& strAnimationName) const
{
    for (size_t i = 0; i < this->vecAnimation.size(); i++)
    {
        if (this->vecAnimation[i].strName == strAnimationName) return (int)i;
    }
    return -1;
}

int RigData::findTexture(const std::string& strTextureKey) const
{
    for (size_t i = 0; i < this->vecTexture.size(); i++)
    {
        if (this->vecTexture[i].strKey == strTextureKey) return (int)i;
    }
    return -1;
}

// validate: O(B + S + total keys)
bool RigData::validate(std::string* pError) const
{
    auto fail = [pError](const std::string& strMessage)
    {
        if (pError) *pError = strMessage;
        return false;
    };

    const int nBones = (int)this->vecBone.size();

    for (int i = 0; i < nBones; i++)
    {
        const int nParent = this->vecBone[i].nParent;
        if (nParent < -1 || nParent >= i)
        {
            return fail("bone '" + this->vecBone[i].strName + "' has a parent that does not come before it");
        }
    }

    for (const RigSlotData& slot : this->vecSlot)
    {
        if (slot.nBone < 0 || slot.nBone >= nBones)
        {
            return fail("slot '" + slot.strName + "' follows a bone that does not exist");
        }
    }

    for (const RigAnimationData& anim : this->vecAnimation)
    {
        for (const RigTrack& track : anim.vecTrack)
        {
            if (track.nBone < 0 || track.nBone >= nBones)
            {
                return fail("animation '" + anim.strName + "' has a track for a bone that does not exist");
            }

            for (size_t k = 1; k < track.vecKey.size(); k++)
            {
                if (track.vecKey[k].fTime <= track.vecKey[k - 1].fTime)
                {
                    return fail("animation '" + anim.strName + "' has keys that are not in time order");
                }
            }
        }
    }

    return true;
}
