#include "AssetPath.h"

void AssetBuffer::reset()
{
    if (pData)
    {
        SDL_free(pData);
        pData = nullptr;
    }
    nSize = 0;
}

std::string AssetPath::resolveFor(const std::string& strPath, bool bAndroid)
{
    std::string strRelative = strPath;

    for (char& c : strRelative)
    {
        if (c == '\\') c = '/';
    }

    // accept both "textures/a.png" and "Assets/textures/a.png"
    const std::string strPrefix = "Assets/";
    if (strRelative.rfind(strPrefix, 0) == 0)
    {
        strRelative = strRelative.substr(strPrefix.size());
    }

    if (bAndroid) return strRelative;
    return strPrefix + strRelative;
}

std::string AssetPath::resolve(const std::string& strPath)
{
#ifdef __ANDROID__
    return resolveFor(strPath, true);
#else
    return resolveFor(strPath, false);
#endif
}

std::vector<std::string> AssetPath::candidates(const std::string& strPath)
{
    std::string strResolved = resolve(strPath);
    std::vector<std::string> vecCandidates;
    vecCandidates.push_back(strResolved);

    size_t nSlash = strResolved.find_last_of('/');
    size_t nDot = strResolved.rfind('.');
    if (nDot == std::string::npos || (nSlash != std::string::npos && nDot < nSlash))
    {
        return vecCandidates;   // no extension
    }

    std::string strBase = strResolved.substr(0, nDot);
    std::string strExt = strResolved.substr(nDot);

    std::string strLower = strExt;
    std::string strUpper = strExt;
    for (char& c : strLower) c = (char)std::tolower((unsigned char)c);
    for (char& c : strUpper) c = (char)std::toupper((unsigned char)c);

    if (strLower != strExt) vecCandidates.push_back(strBase + strLower);
    if (strUpper != strExt && strUpper != strLower) vecCandidates.push_back(strBase + strUpper);

    return vecCandidates;
}

bool AssetPath::exists(const std::string& strPath)
{
    for (const std::string& strCandidate : candidates(strPath))
    {
        SDL_IOStream* pIO = SDL_IOFromFile(strCandidate.c_str(), "rb");
        if (pIO)
        {
            SDL_CloseIO(pIO);
            return true;
        }
    }
    return false;
}

bool AssetPath::read(const std::string& strPath, AssetBuffer& bufferOut, std::string* pError)
{
    bufferOut.reset();

    std::string strLastError;
    for (const std::string& strCandidate : candidates(strPath))
    {
        size_t nSize = 0;
        void* pData = SDL_LoadFile(strCandidate.c_str(), &nSize);
        if (pData && nSize > 0)
        {
            bufferOut = AssetBuffer(pData, nSize);
            return true;
        }

        if (pData) SDL_free(pData);   // an empty file
        strLastError = strCandidate + ": " + (pData ? "file is empty" : SDL_GetError());
    }

    if (pError) *pError = strLastError;
    return false;
}
