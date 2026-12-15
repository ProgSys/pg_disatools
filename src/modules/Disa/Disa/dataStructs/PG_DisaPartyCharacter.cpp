#include "PG_DisaPartyCharacter.h"
#include <Disa/fileformats/PG_ShiftJisEncoder.h>
#include <Disa/fileformats/PG_JsonUtil.h>
#include <Disa/PG_DisaIdentifier.h>
using namespace PG_JsonUtil;

nlohmann::json  PG_DisaEquippedItem::toJson() const {
    nlohmann::json j;
    {
        std::vector<nlohmann::json> jResidentSlots;
        for (const DisaItemResident& resident : residentSlots) {
            if (resident.jobIdentifier == 0) break;
            nlohmann::json jSlot;
            jSlot["level"] = resident.level;
            jSlot["jobIdentifier"] = resident.jobIdentifier;
            jSlot["characterClass"] = resident.characterClass;
            jResidentSlots.push_back(std::move(jSlot));
        }
        if (!jResidentSlots.empty()) {
            j["residentSlots"] = std::move(jResidentSlots);
        }
    }


    j["unknownValue0x40"] = unknownValue0x40;
    j["unknownValue0x44"] = unknownValue0x44;
    j["stats"] = stats.toJson();
    j["baseStats"] = baseStats.toJson();

    j["id"] = id;
    j["level"] = level;
    j["field_0x7c"] = field_0x7c;
    j["rarety"] = rarety;
    j["field_0x7e"] = field_0x7e;
    j["itemType"] = itemType;

    j["iconIndex"] = iconIndex;
    j["maxResidents"] = maxResidents;
    j["movementBonus"] = movementBonus;
    j["jumpBonus"] = jumpBonus;
    j["rank"] = rank;
    j["range"] = range;
    j["field_0x86"] = field_0x86;
    j["field_0x87"] = field_0x87;

    j["unknownValue0x88"] = unknownValue0x88;
    j["unknownValue0x8C"] = unknownValue0x8C;

    return j;
}


std::string PG_DisaPartyCharacter::getName() const {
    return shiftJisToString(toShiftJisString(charName));
}

std::string PG_DisaPartyCharacter::getTitle() const {
    return shiftJisToString(toShiftJisString(charTitle));
}

void PG_DisaPartyCharacter::setCustomPortraitId(unsigned short id) {
    if (id & 0x0080) {
        portraitImageId = 0;
        portraitColor = 0;
        return; //too big
    }
    memcpy(&portraitImageId, &id, sizeof(short));
    //memcpy(&portraitColor, ((char*)&id) + 1, sizeof(char));
    portraitColor |= 0x80; //add flag bit
}

void PG_DisaPartyCharacter::setPortraitFromFaceId(unsigned short faceId) {
    if (PG_DisaIdentifier::isCustomId(faceId)) {
        setCustomPortraitId(faceId);
    }
    else if (faceId > 0) {
        portraitImageId = static_cast<unsigned char>(faceId); //original face, replaced by a mod or not
    }
}

std::span<int8_t, 12> PG_DisaPartyCharacter::getStatusBytes() {
    return std::span<int8_t, 12>(reinterpret_cast<int8_t*>(field_0x304.data()), 12);
}

bool PG_DisaPartyCharacter::isDepraved() const {
    return reinterpret_cast<const int8_t*>(field_0x304.data())[5] != 0;
}

int8_t PG_DisaPartyCharacter::getItemWorldResidentIndex() const {
    return static_cast<int8_t>(field_0x684 & 0xff);
}

bool PG_DisaPartyCharacter::isExperienceQuartered() const {
    return reinterpret_cast<const uint8_t*>(&field_0x69c)[2] != 0;
}

std::string PG_DisaPartyCharacter::toString() const {
    std::stringstream stream;
    stream << "(" << std::setw(4) << std::setfill(' ') << characterId << ") " << getName() << " - " << getTitle() << ";";
    return stream.str();
}


nlohmann::json PG_DisaPartyCharacter::toJson() const {
    nlohmann::json j;

    j["experience"] = experience;
    j["weapon"] = weapon.toJson();
    j["item1"] = item1.toJson();
    j["item2"] = item2.toJson();
    j["item3"] = item3.toJson();

     j["name"] = getName();
     j["title"] = getTitle();

    j["specialistBonus"] = specialistBonus;
    j["resPoison"] = specialistBonus[Specialist_ResPoison];
    j["resSleep"] = specialistBonus[Specialist_ResSleep];
    j["resParalyze"] = specialistBonus[Specialist_ResParalyze];
    j["resForget"] = specialistBonus[Specialist_ResForget];
    j["resDeprave"] = specialistBonus[Specialist_ResDeprave];
    j["resFire"] = specialistBonus[Specialist_ResFire];
    j["resWind"] = specialistBonus[Specialist_ResWind];
    j["resIce"] = specialistBonus[Specialist_ResIce];
    j["field_0x304"] = field_0x304;
    j["field_0x30c"] = field_0x30c;
    j["field_0x310"] = field_0x310;

    j["skillEXP"] = skillEXP;
    j["skillId"] = skillId;
    j["skillLevel"] = skillLevel;

    j["currentHP"] = currentHP;
    j["currentSP"] = currentSP;

    j["activeStats"] = activeStats.toJson();
    j["stats"] = stats.toJson();
    j["weaponMasteryEXP"] = weaponMasteryEXP;

    j["mana"] = mana;

    j["bonusStats"] = bonusStats.toJson();
    j["statGrowthRemainder"] = statGrowthRemainder;
    j["weaponMasteryLevels"] = weaponMasteryLevels;
    j["weaponMasteryBaseStats"] = weaponMasteryBaseStats;
    j["statGrowth"] = statGrowth;

    j["level"] = level;
    j["field_0x662"] = field_0x662;
    j["characterId"] = characterId;
    j["spriteId"] = spriteId;
    j["charDatIndex"] = charDatIndex;
    j["field_0x66a"] = field_0x66a;
    j["field_0x66c"] = field_0x66c;
    j["field_0x66e"] = field_0x66e;
    j["immunity"] = immunity;
    j["field_0x672"] = field_0x672;

    j["baseResFire"] = baseResFire;
    j["baseResWind"] = baseResWind;
    j["baseResIce"] = baseResIce;
    j["activeResFire"] = activeResFire;
    j["activeResWind"] = activeResWind;
    j["activeResIce"] = activeResIce;

    j["jumpingPowerBase"] = jumpingPowerBase;
    j["jumpingPower"] = jumpingPower;
    j["movementBase"] = movementBase;
    j["movement"] = movement;
    j["counterBase"] = counterBase;
    j["counter"] = counter;
    j["field_0x680"] = field_0x680;
    j["skillCount"] = skillCount;

    j["paletteIndex"] = paletteIndex;
    j["learnSpeed"] = learnSpeed;
    j["field_0x684"] = field_0x684;
    j["field_0x686"] = field_0x686;
    j["movementType"] = movementType;
    j["attackRange"] = attackRange;
    j["weaponType"] = weaponType;
    j["weaponSprite"] = weaponSprite;
    j["portraitImageId"] = portraitImageId;
    j["portraitColor"] = portraitColor;
    j["field_0x68d"] = field_0x68d;
    j["field_0x68e"] = field_0x68e;
    j["field_0x68f"] = field_0x68f;
    j["mentorIndex"] = mentorIndex;
    j["rosterIndex"] = rosterIndex;
    j["alliance"] = alliance;
    j["field_0x693"] = field_0x693;
    j["field_0x694"] = field_0x694;
    j["field_0x698"] = field_0x698;
    j["field_0x69a"] = field_0x69a;
    j["field_0x69c"] = field_0x69c;
    j["field_0x6a0"] = field_0x6a0;

    j["nameTextGroup"] = nameTextGroup;
    j["nameTextIndex"] = nameTextIndex;
    j["nameTextStyle"] = nameTextStyle;
    j["hasCustomName"] = hasCustomName;
    j["field_0x6b4"] = field_0x6b4;
    j["field_0x6b6"] = field_0x6b6;

    return j;
}