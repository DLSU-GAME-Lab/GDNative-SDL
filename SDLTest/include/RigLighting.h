#pragma once
#include <string>

// ---------------------------------------------------------------------------
// RigLight: one light that stands in the world (up to RigLighting::MAX_LIGHTS of them).
//   afDirection   towards the light, in screen space: x right, y DOWN, z towards the viewer (it is normalised when used)
//   afColor       the colour of the light
//   fBody         how much it lights the picture: the picture is multiplied by (ambient + sum of colour * body * n.L)
//   fRim          how strongly it draws the rim: where the mask map is set and a normal faces the light, the pixel
//                 becomes the colour of the light (see shaders/rig_lit.frag)
// A light that comes from the side (small z) only reaches the parts of a surface that face it: the thin coloured edges.
// ---------------------------------------------------------------------------
struct RigLight
{
    float afDirection[3];
    float afColor[3];
    float fBody;
    float fRim;

    RigLight() : afDirection{ 0.0f, 0.0f, 1.0f }, afColor{ 1.0f, 1.0f, 1.0f }, fBody(0.0f), fRim(0.0f) {}
};

// The uniform block of shaders/rig_lit.frag (std140): 60 floats. One per drawn part, because q is the part's own.
struct RigLightUniforms
{
    float q[4];
    float ambient[4];
    float lightDir[4][4];
    float lightColor[4][4];
    float lightParams[4][4];
    float rim[4];
};
static_assert(sizeof(RigLightUniforms) == 240, "RigLightUniforms has to match the Params block of rig_lit.frag");

// ---------------------------------------------------------------------------
// RigLighting: the lights of a scene, as one RigRenderer shows them (RigRenderer::setLighting). Lights are fixed in
// the world: a rig that moves or turns, or a part that swings, is lit from the same directions, because the normals of
// every part are turned with the part (and the directions are turned by the camera).
//
// The settings are a JSON file the game and rig_lit_preview.py both read, so a look can be tuned on the desktop:
//   { "ambient": [0.8, 0.9, 0.7], "rimPower": 4.0, "saturation": 0.8,
//     "lights": [ { "direction": [-1, 0.25, 0.08], "color": [0, 1, 0.24], "body": 0, "rim": 2 }, ... ] }
// ---------------------------------------------------------------------------
class RigLighting
{
public:
    static constexpr int MAX_LIGHTS = 4;

    float afAmbient[3];
    float fRimPower;                // the higher, the thinner the rim (front facing normals reach it less)
    float fSaturation;              // 1 = the colours of the picture as drawn, 0 = grey; the rim colours are not affected
    int nLightCount;                // how many of aLight are in use
    RigLight aLight[MAX_LIGHTS];

public:
    RigLighting();

    // Parses the JSON. On failure strErrorOut says what is wrong and lightingOut is left as it was.
    static bool parse(const char* pText, size_t nSize, RigLighting& lightingOut, std::string& strErrorOut);

    // Reads and parses an asset file (a few hundred bytes, main thread is fine).
    static bool load(const std::string& strAssetPath, RigLighting& lightingOut, std::string* pError = nullptr);

    std::string toString() const;

    // The uniforms for one part. afOrientation is where the part's x axis and y axis point on the screen (RigRenderer
    // takes it from the part's world matrix). fCameraAngle is the camera's rotation in degrees (counter-clockwise): the
    // lights stand in the world, so the camera turns their directions with the rest of the scene. O(L).
    void pack(const float afOrientation[4], float fCameraAngle, RigLightUniforms& uniformsOut) const;
};
