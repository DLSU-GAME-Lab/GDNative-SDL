// ---------------------------------------------------------------------------
// Responsibilities: turn a rig into .rig.json text and back. Errors are reported with the name of
// the item that is wrong, so a hand edited file can be fixed from the message alone.
// ---------------------------------------------------------------------------

#include "RigSerializer.h"
#include "AssetPath.h"
#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace
{
    typedef nlohmann::ordered_json Json;

    // a float written with six significant digits, so 0.1f is "0.1" and not "0.10000000149011612"
    double roundedFloat(float fValue)
    {
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%.6g", (double)fValue);
        return std::strtod(buffer, nullptr);
    }

    // ---- reading: a missing member gives the default, a member of the wrong type is an error ----
    float readFloat(const Json& object, const char* strMember, float fDefault)
    {
        auto it = object.find(strMember);
        if (it == object.end() || it->is_null()) return fDefault;
        if (!it->is_number()) throw std::runtime_error(std::string("'") + strMember + "' has to be a number");
        return it->get<float>();
    }

    bool readBool(const Json& object, const char* strMember, bool bDefault)
    {
        auto it = object.find(strMember);
        if (it == object.end() || it->is_null()) return bDefault;
        if (!it->is_boolean()) throw std::runtime_error(std::string("'") + strMember + "' has to be true or false");
        return it->get<bool>();
    }

    std::string readString(const Json& object, const char* strMember, const std::string& strDefault, bool bRequired = false)
    {
        auto it = object.find(strMember);
        if (it == object.end() || it->is_null())
        {
            if (bRequired) throw std::runtime_error(std::string("'") + strMember + "' is missing");
            return strDefault;
        }
        if (!it->is_string()) throw std::runtime_error(std::string("'") + strMember + "' has to be a text");
        return it->get<std::string>();
    }

    const Json* readArray(const Json& object, const char* strMember)
    {
        auto it = object.find(strMember);
        if (it == object.end() || it->is_null()) return nullptr;
        if (!it->is_array()) throw std::runtime_error(std::string("'") + strMember + "' has to be a list");
        return &(*it);
    }

    RigCurve readCurve(const Json& key)
    {
        const std::string strCurve = readString(key, "curve", "linear");
        RigCurve ECurve = RigCurve::LINEAR;
        if (!RigData::findCurve(strCurve, ECurve)) throw std::runtime_error("unknown curve '" + strCurve + "'");
        return ECurve;
    }

    // one channel of one bone: "rotate" keys have "value", "translate" and "scale" keys have "x" and "y"
    void readTrack(const Json& keys, RigTrack& track)
    {
        for (const Json& key : keys)
        {
            if (!key.is_object() || !key.contains("time")) throw std::runtime_error("a key needs a 'time'");

            const float fTime = readFloat(key, "time", 0.0f);
            const RigCurve ECurve = readCurve(key);

            if (track.EChannel == RigChannel::ROTATE)
            {
                track.setKey(fTime, readFloat(key, "value", 0.0f), 0.0f, ECurve);
            }
            else
            {
                const float fDefault = track.EChannel == RigChannel::SCALE ? 1.0f : 0.0f;
                track.setKey(fTime, readFloat(key, "x", fDefault), readFloat(key, "y", fDefault), ECurve);
            }
        }
    }

    void readData(const Json& root, RigData& data)
    {
        if (!root.is_object()) throw std::runtime_error("the file is not a JSON object");

        const int nVersion = (int)readFloat(root, "version", (float)RigSerializer::VERSION);
        if (nVersion != RigSerializer::VERSION)
        {
            throw std::runtime_error("file version " + std::to_string(nVersion) + ", this build reads version " +
                std::to_string(RigSerializer::VERSION));
        }

        data.strName = readString(root, "name", "");

        if (const Json* pTextures = readArray(root, "textures"))
        {
            for (const Json& texture : *pTextures)
            {
                RigTextureRef ref;
                ref.strKey = readString(texture, "key", "", true);
                ref.strPath = readString(texture, "path", "", true);
                ref.strNormalPath = readString(texture, "normal", "");
                ref.strMaskPath = readString(texture, "mask", "");
                data.vecTexture.push_back(ref);
            }
        }

        if (const Json* pBones = readArray(root, "bones"))
        {
            for (const Json& bone : *pBones)
            {
                RigBoneData boneData;
                boneData.strName = readString(bone, "name", "", true);

                const std::string strParent = readString(bone, "parent", "");
                if (!strParent.empty())
                {
                    boneData.nParent = data.findBone(strParent);
                    if (boneData.nParent < 0)
                    {
                        throw std::runtime_error("bone '" + boneData.strName + "': parent '" + strParent +
                            "' does not exist or comes after it");
                    }
                }

                boneData.pos = Vector2D(readFloat(bone, "x", 0.0f), readFloat(bone, "y", 0.0f));
                boneData.fRotation = readFloat(bone, "rotation", 0.0f);
                boneData.scale = Vector2D(readFloat(bone, "scaleX", 1.0f), readFloat(bone, "scaleY", 1.0f));
                boneData.fLength = readFloat(bone, "length", 40.0f);
                data.vecBone.push_back(boneData);
            }
        }

        if (const Json* pSlots = readArray(root, "slots"))
        {
            for (const Json& slot : *pSlots)
            {
                RigSlotData slotData;
                slotData.strName = readString(slot, "name", "", true);

                const std::string strBone = readString(slot, "bone", "", true);
                slotData.nBone = data.findBone(strBone);
                if (slotData.nBone < 0)
                {
                    throw std::runtime_error("slot '" + slotData.strName + "': bone '" + strBone + "' does not exist");
                }

                slotData.strTexture = readString(slot, "texture", "");
                slotData.bVisible = readBool(slot, "visible", true);
                slotData.pivot = Vector2D(readFloat(slot, "pivotX", 0.5f), readFloat(slot, "pivotY", 0.5f));
                slotData.offset = Vector2D(readFloat(slot, "x", 0.0f), readFloat(slot, "y", 0.0f));
                slotData.fRotation = readFloat(slot, "rotation", 0.0f);
                slotData.scale = Vector2D(readFloat(slot, "scaleX", 1.0f), readFloat(slot, "scaleY", 1.0f));

                if (const Json* pColor = readArray(slot, "color"))
                {
                    if (pColor->size() != 4) throw std::runtime_error("slot '" + slotData.strName + "': 'color' needs 4 numbers");
                    slotData.color.r = (*pColor)[0].get<float>();
                    slotData.color.g = (*pColor)[1].get<float>();
                    slotData.color.b = (*pColor)[2].get<float>();
                    slotData.color.a = (*pColor)[3].get<float>();
                }

                data.vecSlot.push_back(slotData);
            }
        }

        if (const Json* pAnimations = readArray(root, "animations"))
        {
            for (const Json& animation : *pAnimations)
            {
                RigAnimationData animData;
                animData.strName = readString(animation, "name", "", true);
                animData.fDuration = readFloat(animation, "duration", 1.0f);

                if (const Json* pBones = readArray(animation, "bones"))
                {
                    for (const Json& boneEntry : *pBones)
                    {
                        const std::string strBone = readString(boneEntry, "bone", "", true);
                        const int nBone = data.findBone(strBone);
                        if (nBone < 0)
                        {
                            throw std::runtime_error("animation '" + animData.strName + "': bone '" + strBone + "' does not exist");
                        }

                        const char* astrChannel[] = { "rotate", "translate", "scale" };
                        for (int c = 0; c < (int)RigChannel::COUNT; c++)
                        {
                            if (const Json* pKeys = readArray(boneEntry, astrChannel[c]))
                            {
                                readTrack(*pKeys, animData.getTrack(nBone, (RigChannel)c));
                            }
                        }
                    }
                }

                data.vecAnimation.push_back(animData);
            }
        }
    }
}

// parse: O(N). The work is done on a copy, so a file that fails halfway leaves dataOut alone.
bool RigSerializer::parse(const char* pText, size_t nSize, RigData& dataOut, std::string& strErrorOut)
{
    RigData data;

    try
    {
        const Json root = Json::parse(pText, pText + nSize);
        readData(root, data);
    }
    catch (const std::exception& e)
    {
        strErrorOut = e.what();
        return false;
    }

    std::string strError;
    if (!data.validate(&strError))
    {
        strErrorOut = strError;
        return false;
    }

    dataOut = std::move(data);
    return true;
}

// toString: O(size of the rig)
std::string RigSerializer::toString(const RigData& data)
{
    Json root = Json::object();
    root["version"] = VERSION;
    root["name"] = data.strName;

    Json textures = Json::array();
    for (const RigTextureRef& ref : data.vecTexture)
    {
        Json entry = Json::object();
        entry["key"] = ref.strKey;
        entry["path"] = ref.strPath;
        if (!ref.strNormalPath.empty()) entry["normal"] = ref.strNormalPath;
        if (!ref.strMaskPath.empty()) entry["mask"] = ref.strMaskPath;
        textures.push_back(entry);
    }
    root["textures"] = textures;

    Json bones = Json::array();
    for (const RigBoneData& bone : data.vecBone)
    {
        Json entry = Json::object();
        entry["name"] = bone.strName;
        if (bone.nParent >= 0) entry["parent"] = data.vecBone[bone.nParent].strName;
        entry["x"] = roundedFloat(bone.pos.x);
        entry["y"] = roundedFloat(bone.pos.y);
        entry["rotation"] = roundedFloat(bone.fRotation);
        entry["scaleX"] = roundedFloat(bone.scale.x);
        entry["scaleY"] = roundedFloat(bone.scale.y);
        entry["length"] = roundedFloat(bone.fLength);
        bones.push_back(entry);
    }
    root["bones"] = bones;

    Json slots = Json::array();
    for (const RigSlotData& slot : data.vecSlot)
    {
        Json entry = Json::object();
        entry["name"] = slot.strName;
        entry["bone"] = data.vecBone[slot.nBone].strName;
        entry["texture"] = slot.strTexture;
        entry["visible"] = slot.bVisible;
        entry["pivotX"] = roundedFloat(slot.pivot.x);
        entry["pivotY"] = roundedFloat(slot.pivot.y);
        entry["x"] = roundedFloat(slot.offset.x);
        entry["y"] = roundedFloat(slot.offset.y);
        entry["rotation"] = roundedFloat(slot.fRotation);
        entry["scaleX"] = roundedFloat(slot.scale.x);
        entry["scaleY"] = roundedFloat(slot.scale.y);
        entry["color"] = Json::array({ roundedFloat(slot.color.r), roundedFloat(slot.color.g),
                                       roundedFloat(slot.color.b), roundedFloat(slot.color.a) });
        slots.push_back(entry);
    }
    root["slots"] = slots;

    Json animations = Json::array();
    for (const RigAnimationData& anim : data.vecAnimation)
    {
        Json entry = Json::object();
        entry["name"] = anim.strName;
        entry["duration"] = roundedFloat(anim.fDuration);

        // the tracks of one bone are written together, in the order the bones first appear in the tracks
        Json boneList = Json::array();
        std::vector<int> vecDone;
        for (const RigTrack& first : anim.vecTrack)
        {
            bool bDone = false;
            for (int nDone : vecDone) bDone = bDone || nDone == first.nBone;
            if (bDone) continue;
            vecDone.push_back(first.nBone);

            Json boneEntry = Json::object();
            boneEntry["bone"] = data.vecBone[first.nBone].strName;

            const char* astrChannel[] = { "rotate", "translate", "scale" };
            for (int c = 0; c < (int)RigChannel::COUNT; c++)
            {
                const RigTrack* pTrack = anim.findTrack(first.nBone, (RigChannel)c);
                if (!pTrack || pTrack->vecKey.empty()) continue;

                Json keys = Json::array();
                for (const RigKey& key : pTrack->vecKey)
                {
                    Json keyEntry = Json::object();
                    keyEntry["time"] = roundedFloat(key.fTime);
                    if (pTrack->EChannel == RigChannel::ROTATE)
                    {
                        keyEntry["value"] = roundedFloat(key.fValue[0]);
                    }
                    else
                    {
                        keyEntry["x"] = roundedFloat(key.fValue[0]);
                        keyEntry["y"] = roundedFloat(key.fValue[1]);
                    }
                    keyEntry["curve"] = RigData::getCurveName(key.ECurve);
                    keys.push_back(keyEntry);
                }
                boneEntry[astrChannel[c]] = keys;
            }
            boneList.push_back(boneEntry);
        }
        entry["bones"] = boneList;
        animations.push_back(entry);
    }
    root["animations"] = animations;

    return root.dump(2) + "\n";
}

bool RigSerializer::save(const std::string& strPath, const RigData& data, std::string* pError)
{
#if defined(__ANDROID__)
    if (pError) *pError = "the assets are read-only on Android";
    return false;
#else
    const std::string strText = toString(data);
    const std::string strFull = AssetPath::resolve(strPath);

    if (!SDL_SaveFile(strFull.c_str(), strText.data(), strText.size()))
    {
        if (pError) *pError = std::string("can't write '") + strFull + "': " + SDL_GetError();
        return false;
    }
    return true;
#endif
}
