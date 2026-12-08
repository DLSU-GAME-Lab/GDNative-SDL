#pragma once
#include "RigData.h"
#include <string>

// ---------------------------------------------------------------------------
// RigSerializer: the .rig.json file format.
//
//   {
//     "version": 1,
//     "name": "Hero",
//     "textures": [ { "key": "Hero/head", "path": "rigs/hero/head.png",
//                     "normal": "rigs/hero/head_n.png", "mask": "rigs/hero/head_mask.png" } ],
//     "bones":    [ { "name": "root", "x": 0, "y": 0, "rotation": 0, "scaleX": 1, "scaleY": 1, "length": 40 },
//                   { "name": "head", "parent": "root", "x": 0, "y": -50 } ],
//     "slots":    [ { "name": "head", "bone": "head", "texture": "Hero/head", "visible": true, "pivotX": 0.5, "pivotY": 0.5,
//                     "x": 0, "y": 0, "rotation": 0, "scaleX": 1, "scaleY": 1, "color": [1, 1, 1, 1] } ],
//     "animations": [ { "name": "wave", "duration": 1.0, "bones": [
//         { "bone": "head",
//           "rotate":    [ { "time": 0, "value": 0, "curve": "linear" } ],
//           "translate": [ { "time": 0, "x": 0, "y": 0, "curve": "quadOut" } ],
//           "scale":     [ { "time": 0, "x": 1, "y": 1 } ] } ] } ]
//   }
//
// Bones, slots and animations are arrays, so their order (draw order for the slots) is the order in the
// file. A bone's parent is given by name and has to come before it. Every number and list is optional
// and has the default shown in RigData.h. Texture paths are asset paths ("Assets/" is added by AssetPath).
//
// parse() and toString() touch no SDL object and are WORKER-SAFE; save() is desktop only.
// ---------------------------------------------------------------------------
class RigSerializer
{
public:
    static constexpr int VERSION = 1;

    // Parses and validates. On failure strErrorOut says what is wrong and dataOut is left as it was.
    // O(N) for the N bytes of text.
    static bool parse(const char* pText, size_t nSize, RigData& dataOut, std::string& strErrorOut);

    // the file text for this rig, two spaces indent. parse(toString(x)) gives x back.
    static std::string toString(const RigData& data);

    // Writes toString() to the asset path (resolved by AssetPath, so "Assets/..." on desktop).
    // Desktop only: false with a message on Android, where the assets are read-only.
    static bool save(const std::string& strPath, const RigData& data, std::string* pError = nullptr);
};
