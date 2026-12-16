// ---------------------------------------------------------------------------
// Responsibilities: the light settings: read and write the JSON, pack the uniforms of the lighting shader.
// ---------------------------------------------------------------------------

#include "RigLighting.h"
#include "RigMatrix.h"
#include "AssetPath.h"
#include <nlohmann/json.hpp>
#include <SDL3/SDL.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace
{
    typedef nlohmann::ordered_json Json;

    double rounded(float fValue)
    {
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%.6g", (double)fValue);
        return std::strtod(buffer, nullptr);
    }

    float readFloat(const Json& object, const char* strMember, float fDefault)
    {
        auto it = object.find(strMember);
        if (it == object.end() || it->is_null()) return fDefault;
        if (!it->is_number()) throw std::runtime_error(std::string("'") + strMember + "' has to be a number");
        return it->get<float>();
    }

    // a list of exactly N numbers
    void readVector(const Json& object, const char* strMember, int nCount, float* pOut)
    {
        auto it = object.find(strMember);
        if (it == object.end()) throw std::runtime_error(std::string("'") + strMember + "' is missing");
        if (!it->is_array() || (int)it->size() != nCount)
        {
            throw std::runtime_error(std::string("'") + strMember + "' has to be a list of " + std::to_string(nCount) + " numbers");
        }
        for (int i = 0; i < nCount; i++)
        {
            if (!(*it)[i].is_number()) throw std::runtime_error(std::string("'") + strMember + "' has to hold numbers");
            pOut[i] = (*it)[i].get<float>();
        }
    }
}

RigLighting::RigLighting() : afAmbient{ 0.6f, 0.6f, 0.6f }, fRimPower(1.0f), fSaturation(1.0f), nLightCount(0) {}

// parse: the work is done on a copy, so a file that fails halfway leaves lightingOut alone
bool RigLighting::parse(const char* pText, size_t nSize, RigLighting& lightingOut, std::string& strErrorOut)
{
    RigLighting lighting;

    try
    {
        const Json root = Json::parse(pText, pText + nSize);
        if (!root.is_object()) throw std::runtime_error("the file is not a JSON object");

        if (root.contains("ambient")) readVector(root, "ambient", 3, lighting.afAmbient);
        lighting.fRimPower = readFloat(root, "rimPower", 1.0f);
        if (lighting.fRimPower < 0.0f) throw std::runtime_error("'rimPower' cannot be negative");
        lighting.fSaturation = readFloat(root, "saturation", 1.0f);
        if (lighting.fSaturation < 0.0f) throw std::runtime_error("'saturation' cannot be negative");

        auto it = root.find("lights");
        if (it != root.end() && !it->is_null())
        {
            if (!it->is_array()) throw std::runtime_error("'lights' has to be a list");
            if ((int)it->size() > MAX_LIGHTS) throw std::runtime_error("at most " + std::to_string(MAX_LIGHTS) + " lights");

            for (const Json& entry : *it)
            {
                RigLight& light = lighting.aLight[lighting.nLightCount];
                readVector(entry, "direction", 3, light.afDirection);
                readVector(entry, "color", 3, light.afColor);
                light.fBody = readFloat(entry, "body", 0.0f);
                light.fRim = readFloat(entry, "rim", 0.0f);

                const float* d = light.afDirection;
                if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] < 1e-12f)
                {
                    throw std::runtime_error("light " + std::to_string(lighting.nLightCount) + ": the direction cannot be (0, 0, 0)");
                }
                lighting.nLightCount++;
            }
        }
    }
    catch (const std::exception& e)
    {
        strErrorOut = e.what();
        return false;
    }

    lightingOut = lighting;
    return true;
}

bool RigLighting::load(const std::string& strAssetPath, RigLighting& lightingOut, std::string* pError)
{
    AssetBuffer buffer;
    std::string strError;
    if (!AssetPath::read(strAssetPath, buffer, &strError) ||
        !RigLighting::parse(reinterpret_cast<const char*>(buffer.data()), buffer.size(), lightingOut, strError))
    {
        if (pError) *pError = strAssetPath + ": " + strError;
        return false;
    }
    return true;
}

std::string RigLighting::toString() const
{
    Json root = Json::object();
    root["ambient"] = Json::array({ rounded(afAmbient[0]), rounded(afAmbient[1]), rounded(afAmbient[2]) });
    root["rimPower"] = rounded(fRimPower);
    root["saturation"] = rounded(fSaturation);

    Json lights = Json::array();
    for (int i = 0; i < nLightCount; i++)
    {
        const RigLight& light = aLight[i];
        Json entry = Json::object();
        entry["direction"] = Json::array({ rounded(light.afDirection[0]), rounded(light.afDirection[1]), rounded(light.afDirection[2]) });
        entry["color"] = Json::array({ rounded(light.afColor[0]), rounded(light.afColor[1]), rounded(light.afColor[2]) });
        entry["body"] = rounded(light.fBody);
        entry["rim"] = rounded(light.fRim);
        lights.push_back(entry);
    }
    root["lights"] = lights;
    return root.dump(2) + "\n";
}

// pack: O(L)
void RigLighting::pack(const float afOrientation[4], float fCameraAngle, RigLightUniforms& uniformsOut) const
{
    std::memset(&uniformsOut, 0, sizeof(uniformsOut));

    for (int i = 0; i < 4; i++) uniformsOut.q[i] = afOrientation[i];
    for (int i = 0; i < 3; i++) uniformsOut.ambient[i] = afAmbient[i];
    uniformsOut.rim[0] = fRimPower;
    uniformsOut.rim[1] = fSaturation;

    const float fCos = std::cos(fCameraAngle * RIG_DEG_TO_RAD);
    const float fSin = std::sin(fCameraAngle * RIG_DEG_TO_RAD);

    for (int i = 0; i < nLightCount && i < MAX_LIGHTS; i++)
    {
        const RigLight& light = aLight[i];

        const float fLength = std::sqrt(light.afDirection[0] * light.afDirection[0] + light.afDirection[1] * light.afDirection[1] +
            light.afDirection[2] * light.afDirection[2]);
        const float fX = light.afDirection[0] / fLength;
        const float fY = light.afDirection[1] / fLength;
        const float fZ = light.afDirection[2] / fLength;

        // counter-clockwise on a y-down screen, like RigMatrix
        uniformsOut.lightDir[i][0] = fX * fCos + fY * fSin;
        uniformsOut.lightDir[i][1] = -fX * fSin + fY * fCos;
        uniformsOut.lightDir[i][2] = fZ;
        uniformsOut.lightDir[i][3] = 1.0f;

        for (int c = 0; c < 3; c++) uniformsOut.lightColor[i][c] = light.afColor[c];
        uniformsOut.lightParams[i][0] = light.fBody;
        uniformsOut.lightParams[i][1] = light.fRim;
    }
}
