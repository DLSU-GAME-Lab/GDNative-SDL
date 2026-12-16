#include "InventoryManager.h"
#include "iostream"
#include "Settings.h"

// the save folder is made from these two names, changing them later leaves the old save behind
static const char* SAVE_ORG = "GemHunterMatch";
static const char* SAVE_APP = "GemHunterMatch";
static const char* SAVE_FILE = "inventory.json";

// escapes the characters that would break a json string
static std::string escapeJson(const std::string& strValue)
{
    std::string strOut;
    for (char ch : strValue)
    {
        if (ch == '"' || ch == '\\') strOut += '\\';
        strOut += ch;
    }
    return strOut;
}

static void skipSpace(const std::string& strText, size_t& nPos)
{
    while (nPos < strText.size() && (strText[nPos] == ' ' || strText[nPos] == '\t' || strText[nPos] == '\r' || strText[nPos] == '\n'))
        nPos++;
}

// reads a json string that starts at nPos (on the opening quote)
static bool readString(const std::string& strText, size_t& nPos, std::string& strOut)
{
    if (nPos >= strText.size() || strText[nPos] != '"') return false;
    nPos++;
    strOut.clear();
    while (nPos < strText.size() && strText[nPos] != '"')
    {
        if (strText[nPos] == '\\' && nPos + 1 < strText.size()) nPos++;
        strOut += strText[nPos];
        nPos++;
    }
    if (nPos >= strText.size()) return false;
    nPos++;
    return true;
}

// reads a whole number that starts at nPos
static bool readInt(const std::string& strText, size_t& nPos, int& nOut)
{
    const char* pStart = strText.c_str() + nPos;
    char* pEnd = NULL;
    long nValue = strtol(pStart, &pEnd, 10);
    if (pEnd == pStart) return false;
    nPos += (size_t)(pEnd - pStart);
    nOut = (int)nValue;
    return true;
}

int InventoryManager::getCoins() const
{
    return this->nCoins;
}

void InventoryManager::addCoins(int nAmount)
{
    this->nCoins += nAmount;
    if (this->nCoins < 0) this->nCoins = 0;
}

void InventoryManager::subtractCoins(int nAmount)
{
    this->addCoins(-nAmount);
}

int InventoryManager::getItemCount(std::string strItemID) const
{
    auto it = this->mapItems.find(strItemID);
    return it == this->mapItems.end() ? 0 : it->second;
}

void InventoryManager::addItem(std::string strItemID, int nAmount)
{
    this->mapItems[strItemID] += nAmount;
}

// returns false and changes nothing when there are not enough
bool InventoryManager::removeItem(std::string strItemID, int nAmount)
{
    auto it = this->mapItems.find(strItemID);
    if (it == this->mapItems.end() || it->second < nAmount) return false;

    it->second -= nAmount;
    return true;
}

// {"coins": 100, "items": {"Life": 1, "Bomb_Powerup": 2}}
void InventoryManager::save()
{
    if (!enableSaves) return;

    std::string strJson = "{\n";
    strJson += "  \"coins\": " + std::to_string(this->nCoins) + ",\n";
    strJson += "  \"items\": {";

    bool bFirst = true;
    for (const auto& pair : this->mapItems)
    {
        strJson += bFirst ? "\n" : ",\n";
        strJson += "    \"" + escapeJson(pair.first) + "\": " + std::to_string(pair.second);
        bFirst = false;
    }

    strJson += bFirst ? "}\n" : "\n  }\n";
    strJson += "}\n";

    if (!SDL_SaveFile(this->strSavePath.c_str(), strJson.c_str(), strJson.size()))
    {
        std::cout << "[InventoryManager] Could not save: " << SDL_GetError() << std::endl;
    }
}

// a missing or damaged file leaves an empty inventory
void InventoryManager::load()
{
    if (!enableSaves) return;

    this->nCoins = 0;
    this->mapItems.clear();

    size_t nSize = 0;
    void* pData = SDL_LoadFile(this->strSavePath.c_str(), &nSize);
    if (pData == NULL) return;

    std::string strJson((const char*)pData, nSize);
    SDL_free(pData);

    size_t nPos = strJson.find("\"coins\"");
    if (nPos != std::string::npos)
    {
        nPos = strJson.find(':', nPos);
        int nCoins = 0;
        if (nPos != std::string::npos)
        {
            nPos++;
            skipSpace(strJson, nPos);
            if (readInt(strJson, nPos, nCoins) && nCoins > 0) this->nCoins = nCoins;
        }
    }

    nPos = strJson.find("\"items\"");
    if (nPos != std::string::npos) nPos = strJson.find('{', nPos);
    if (nPos == std::string::npos) return;
    nPos++;

    while (nPos < strJson.size())
    {
        skipSpace(strJson, nPos);
        if (nPos < strJson.size() && strJson[nPos] == ',') nPos++;
        skipSpace(strJson, nPos);
        if (nPos >= strJson.size() || strJson[nPos] == '}') break;

        std::string strKey;
        int nCount = 0;
        if (!readString(strJson, nPos, strKey)) break;
        skipSpace(strJson, nPos);
        if (nPos >= strJson.size() || strJson[nPos] != ':') break;
        nPos++;
        skipSpace(strJson, nPos);
        if (!readInt(strJson, nPos, nCount)) break;

        if (nCount > 0) this->mapItems[strKey] = nCount;
    }
}

// quit, and a mobile app going to the background or being closed by the system, are saved
// from an event watch because the app may be suspended before the main loop sees the event
bool SDLCALL InventoryManager::onSystemEvent(void* pUserData, SDL_Event* pEvent)
{
    switch (pEvent->type)
    {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
    case SDL_EVENT_TERMINATING:
        if (P_SHARED_INSTANCE) P_SHARED_INSTANCE->save();
        break;
    }
    return true;
}

/* * * * * * * * * * * * * * * * * * * * *
 *       SINGLETON-RELATED CONTENT       *
 * * * * * * * * * * * * * * * * * * * * */
InventoryManager* InventoryManager::P_SHARED_INSTANCE = NULL;

InventoryManager::InventoryManager()
{
    this->nCoins = 0;

    char* pPrefPath = SDL_GetPrefPath(SAVE_ORG, SAVE_APP);
    if (pPrefPath)
    {
        this->strSavePath = std::string(pPrefPath) + SAVE_FILE;
        SDL_free(pPrefPath);
    }
    else
    {
        this->strSavePath = SAVE_FILE;
    }
}

void InventoryManager::initialize()
{
    if (P_SHARED_INSTANCE) return;

    P_SHARED_INSTANCE = new InventoryManager();
    P_SHARED_INSTANCE->load();
    SDL_AddEventWatch(InventoryManager::onSystemEvent, NULL);
}

void InventoryManager::destroy()
{
    if (P_SHARED_INSTANCE)
    {
        P_SHARED_INSTANCE->save();
        SDL_RemoveEventWatch(InventoryManager::onSystemEvent, NULL);
        delete P_SHARED_INSTANCE;
        P_SHARED_INSTANCE = NULL;
    }
}

InventoryManager* InventoryManager::getInstance()
{
    if (P_SHARED_INSTANCE == NULL) initialize();
    return P_SHARED_INSTANCE;
}
/* * * * * * * * * * * * * * * * * * * * */
