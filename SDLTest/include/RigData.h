#pragma once
#include "Vector2D.h"
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// RigData: the shared, read-only description of one rig (bones, slots, animations).
// Like a texture, it is loaded once and many objects can use it; the per-object state
// lives in RigPose. The editor is the only code that changes a RigData after it was
// loaded, so its members are public.
//
// Bones are stored parent first: a bone's parent index is always smaller than its own
// index (validate() checks it), so the world transforms are one pass over the array.
// ---------------------------------------------------------------------------

// how a value moves from one key to the next one
enum class RigCurve : int
{
    LINEAR,
    STEPPED,        // holds the value of the first key until the next key
    SMOOTH,         // 3t^2 - 2t^3: slow at both keys, what a curve with flat tangents (Unity's default keys) does
    QUAD_IN,
    QUAD_OUT,
    QUAD_IN_OUT,
    CUBIC_IN,
    CUBIC_OUT,
    CUBIC_IN_OUT,
    BACK_OUT,       // overshoots a little, then settles
    BOUNCE_OUT,
    COUNT
};

// what a track animates. All values are relative to the setup pose:
//   ROTATE    degrees added to the setup rotation
//   TRANSLATE offset added to the setup position
//   SCALE     factor multiplied with the setup scale (1 = unchanged)
enum class RigChannel : int
{
    ROTATE,
    TRANSLATE,
    SCALE,
    COUNT
};

struct RigColor
{
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;
};

// a texture the rig needs: the TextureManager key the slots use, and the file it is loaded from.
// The normal map and the mask (the files the shimmer / lit shader reads, "<name>_n.png" and "<name>_mask.png")
// are optional and empty when the artwork has none.
struct RigTextureRef
{
    std::string strKey;
    std::string strPath;
    std::string strNormalPath;
    std::string strMaskPath;
};

struct RigKey
{
    float fTime = 0.0f;
    float fValue[2] = { 0.0f, 0.0f };   // ROTATE uses [0] only
    RigCurve ECurve = RigCurve::LINEAR; // applies from this key to the next one
};

// the keys of one channel of one bone, sorted by time
struct RigTrack
{
    int nBone = -1;
    RigChannel EChannel = RigChannel::ROTATE;
    std::vector<RigKey> vecKey;

    // Value at fTime: O(log K) for K keys. Before the first key and after the last one the value
    // of that key is held. False when the track has no keys.
    bool sample(float fTime, float& fX, float& fY) const;

    // Adds a key, or replaces the one within KEY_EPSILON of fTime. Returns its index. O(K).
    int setKey(float fTime, float fX, float fY, RigCurve ECurve);

    // index of the key within KEY_EPSILON of fTime, -1 when there is none
    int findKey(float fTime) const;

    void removeKey(int nIndex);

    static constexpr float KEY_EPSILON = 0.0005f;
};

struct RigAnimationData
{
    std::string strName;
    float fDuration = 1.0f;
    std::vector<RigTrack> vecTrack;

    // nullptr when the bone has no track for the channel
    RigTrack* findTrack(int nBone, RigChannel EChannel);
    const RigTrack* findTrack(int nBone, RigChannel EChannel) const;

    // the track, created when it does not exist yet
    RigTrack& getTrack(int nBone, RigChannel EChannel);

    // the time of the last key of any track
    float computeLastKeyTime() const;
};

struct RigBoneData
{
    std::string strName;
    int nParent = -1;                   // -1 = a root bone
    Vector2D pos = Vector2D(0.0f, 0.0f);
    float fRotation = 0.0f;
    Vector2D scale = Vector2D(1.0f, 1.0f);
    float fLength = 40.0f;              // only used to draw the bone in the editor and to find its tip
};

// a picture that follows a bone. The order of the slots is the draw order (first = behind).
struct RigSlotData
{
    std::string strName;
    int nBone = 0;
    std::string strTexture;             // TextureManager key
    bool bVisible = true;               // a hidden slot is not drawn (the other looks of a part: a mouth shape, a closed hand)
    Vector2D pivot = Vector2D(0.5f, 0.5f);   // 0..1 of the picture, the point that sits on the bone
    Vector2D offset = Vector2D(0.0f, 0.0f);  // in the bone's space
    float fRotation = 0.0f;
    Vector2D scale = Vector2D(1.0f, 1.0f);
    RigColor color;
};

class RigData
{
public:
    std::string strName;
    std::vector<RigTextureRef> vecTexture;
    std::vector<RigBoneData> vecBone;
    std::vector<RigSlotData> vecSlot;
    std::vector<RigAnimationData> vecAnimation;

public:
    // Adds a bone at the end and returns its index. The parent has to exist already. O(1).
    int addBone(const std::string& strBoneName, int nParent);

    // -1 when there is none. O(N) for N items, the lists are small.
    int findBone(const std::string& strBoneName) const;
    int findSlot(const std::string& strSlotName) const;
    int findAnimation(const std::string& strAnimationName) const;
    int findTexture(const std::string& strTextureKey) const;

    // Checks parents, slot bones, track bones and the order of the keys. False and a message in
    // *pError when something is wrong. O(B + S + total keys).
    bool validate(std::string* pError = nullptr) const;

    // fT in 0..1 -> eased 0..1 (STEPPED and LINEAR are the identity here; STEPPED is handled by the
    // track). BACK_OUT overshoots 1 on the way.
    static float ease(RigCurve ECurve, float fT);

    static const char* getCurveName(RigCurve ECurve);
    // the curve with this name (as getCurveName spells it); false when there is none
    static bool findCurve(const std::string& strName, RigCurve& ECurveOut);
    static const char* getChannelName(RigChannel EChannel);
};
