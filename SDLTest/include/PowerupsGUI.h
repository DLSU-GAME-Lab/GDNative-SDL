#pragma once
#include "AGameObject.h"
#include "EnumGemType.h"
#include <string>
#include <vector>

class ButtonInput;
class Text;

// the boosters in the bottom bar: which one is selected, its count and the dark layer behind the board
class PowerupsGUI : public AGameObject
{
private:
    struct Slot
    {
        std::string strID;      // the name of the item in the inventory
        GemType EPower;         // what it does on the board
        AGameObject* pBase;
        AGameObject* pIcon;
        Text* pCount;
        ButtonInput* pInput;
    };

    std::vector<Slot> vecSlots;
    AGameObject* pDim;
    int nSelected;              // index in vecSlots, -1 for none

public:
    PowerupsGUI(std::string strName);
    ~PowerupsGUI();

    // Inherited via AGameObject
    void initialize() override;
    void update(float fDeltaTime) override;

    // false when no booster is selected
    bool getSelectedPower(GemType& EPower) const;
    // the selected booster has been used: one item is spent and nothing is selected any more
    void consumeSelected();

private:
    void createDim();
    void createSlot(int nIndex, const std::string& strID, GemType EPower, const std::string& strTextureKey, float fIconScale);
    void select(int nIndex);
    void applyScale(int nIndex, float fScale);
};
