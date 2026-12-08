#pragma once
#include <string>
#include <vector>

// frameList: the file names "<prefix><first><ext>" ... "<prefix><last><ext>" (both included), for
// ResourceGroup::addTextureFrames() when the frames of an animation are numbered from any start:
//
//     resources.addTextureFrames("Run", frameList("animations/player_run/frame", 1, 12, ".PNG", 2));
//
// gives frame01.PNG ... frame12.PNG. nDigits pads the number with zeros (0 = no padding). The extension
// may be written in either case: AssetPath tries the other spelling (".png" / ".PNG").
inline std::vector<std::string> frameList(const std::string& strPrefix, int nFirst, int nLast, const std::string& strExt, int nDigits = 0)
{
    std::vector<std::string> vecPath;
    for (int i = nFirst; i <= nLast; i++)
    {
        std::string strNumber = std::to_string(i);
        if ((int)strNumber.size() < nDigits) strNumber.insert(0, (size_t)(nDigits - (int)strNumber.size()), '0');
        vecPath.push_back(strPrefix + strNumber + strExt);
    }
    return vecPath;
}
