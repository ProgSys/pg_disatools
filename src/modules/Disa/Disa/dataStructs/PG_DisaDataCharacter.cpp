#include "PG_DisaDataCharacter.h"
#include <Disa/fileformats/PG_ShiftJisEncoder.h>
#include <Disa/fileformats/PG_JsonUtil.h>
using namespace PG_JsonUtil;

std::string PG_DisaDataCharacter::getName() const {
    return shiftJisToString(toShiftJisString(name));
}

void PG_DisaDataCharacter::setName(const std::string& str) {
    memset(name.data(), 0, name.size());
    if (str.empty() || str.size() > 100) return;

    const std::string shiftStr = stringToShiftJis(str);
    memcpy(name.data(), shiftStr.data(), std::min(shiftStr.size(), name.size() - 1));
}

std::string PG_DisaDataCharacter::getTitle() const {
    return shiftJisToString(toShiftJisString(title));
}

void PG_DisaDataCharacter::setTitle(const std::string& str) {
    memset(title.data(), 0, title.size());
    if (str.empty() || str.size() > 100) return;

    const std::string shiftStr = stringToShiftJis(str);
    memcpy(title.data(), shiftStr.data(), std::min(shiftStr.size(), title.size() - 1));
}

void PG_DisaDataCharacter::clear() {
    memset(this, 0, sizeof(PG_DisaDataCharacter));
}

void PG_DisaDataCharacter::fromJson(const nlohmann::json& j) {
    {
        std::string str;
        readFromJson(j, "name", str, 32);
        if (!str.empty()) setName(str);
    }
    {
        std::string str;
        readFromJson(j, "title", str, 32);
        if(!str.empty()) setTitle(str);
    }

    readFromJson(j, "type", type);
    readFromJson(j, "unknownValue0x3d", unknownValue0x3d);
    readFromJson(j, "unknownValue0x3e", unknownValue0x3e);
    readFromJson(j, "gender", gender);
    readFromJson(j, "numberOfSkills", numberOfSkills);
    readFromJson(j, "paletteIndex", paletteIndex);
    readFromJson(j, "learnSpeed", learnSpeed);
    readFromJson(j, "jumpPower", jumpPower);
    readFromJson(j, "weaponMasteryBaseStats", weaponMasteryBaseStats);

    if (auto findIt = j.find("itemAptitude"); findIt != j.end()) {
        itemAptitude.fromJson(*findIt);
    }

    readFromJson(j, "immunity", immunity);
    readFromJson(j, "characterId", characterId);
    readFromJson(j, "spriteId", spriteId);
    readFromJson(j, "unknownValue0x5a", unknownValue0x5a);
    readFromJson(j, "unknownValue0x5c", unknownValue0x5c);
    readFromJson(j, "throwingRange", throwingRange);
    readFromJson(j, "helpID", helpID);

    if (auto findIt = j.find("baseStats"); findIt != j.end()) {
        baseStats.fromJson(*findIt);
    }

    readFromJson(j, "experienceScale", experienceScale);
    if(experienceScale == 0){
        OUT_WARNING("\"experienceScale\" of " << getName() << " is zero! Level computation will produce wrong result!");
    }
    readFromJson(j, "movement", movement);
    readFromJson(j, "movementType", movementType);
    readFromJson(j, "unknownValue0x78", unknownValue0x78);
    readFromJson(j, "unknownValue0x7a", unknownValue0x7a);
    readFromJson(j, "unknownValue0x7c", unknownValue0x7c);
    readFromJson(j, "unknownValue0x7e", unknownValue0x7e);
    readFromJson(j, "unknownValue0x80", unknownValue0x80);
    readFromJson(j, "unknownValue0x82", unknownValue0x82);
    readFromJson(j, "manaCostScale", manaCostScale);
    readFromJson(j, "counter", counter);

    std::vector<unsigned short> data;
    readFromJson(j, "skillIds", data);
    if (data.size() > 20) {
        OUT_WARNING("\"skillIds\" of " << getName() << " can only have a maximum of 20 entries!");
    }
    std::copy(data.begin(), std::next(data.begin(), std::min(data.size(), skillIds.size())), skillIds.begin());
    readFromJson(j, "skillLevels", data);
    if (data.size() > 20) {
        OUT_WARNING("\"skillLevels\" of " << getName() << " can only have a maximum of 20 entries!");
    }
    std::copy(data.begin(), std::next(data.begin(), std::min(data.size(), skillLevels.size())), skillLevels.begin());

}

std::string PG_DisaDataCharacter::toString() const {
    std::stringstream stream;
    stream << "(" << std::setw(4) << std::setfill(' ') << characterId << ") " << getName() << " - " << getTitle() << ";";
    return stream.str();
}