#pragma once

#include <Disa/dataStructs/PG_DisaStats.h>
#include <cstddef>

/**
* @brief From Char.dat
*/
struct PG_DisaDataCharacter { //size 0xd8 (216)
    std::array<char, 33> name; //0x00 shiftJis encoded
    std::array<char, 27> title; //0x21 shiftJis encoded

    unsigned char type; //0x3c
    unsigned char unknownValue0x3d; //0x3d
    unsigned char unknownValue0x3e; //0x3e
    unsigned char gender; //0x3f also selects the random name pool
    unsigned char numberOfSkills; //0x40
    unsigned char paletteIndex; //0x41
    unsigned char learnSpeed; //0x42
    unsigned char jumpPower; //0x43
    std::array<unsigned char, 8> weaponMasteryBaseStats; //0x44 fists, swort, spears, bows, guns, axes, staves, unknown (always zero)
    PG_DisaStartingStats itemAptitude; //0x4c per stat, multiplies the stats of equipped items (FUN_004db610)
    unsigned short immunity; //0x54 ailment immunity bits 0 - 4

    unsigned short characterId; //0x56
    unsigned short spriteId; //0x58
    unsigned short unknownValue0x5a; //0x5a copied to the party character 0x66a
    unsigned short unknownValue0x5c; //0x5c copied to the party character 0x66c
    unsigned short throwingRange; //0x5e
    unsigned short helpID; //0x60
    PG_DisaBaseStats baseStats; //0x62 starting stats, the low byte is also the stat growth per level
    unsigned short experienceScale; //0x72 scales how much experience the character needs to level up
    unsigned short movement; //0x74
    unsigned short movementType; //0x76
    unsigned short unknownValue0x78; //0x78 probably the default attack range, used without a weapon (FUN_004db610)
    unsigned short unknownValue0x7a; //0x7a
    unsigned short unknownValue0x7c; //0x7c
    unsigned short unknownValue0x7e; //0x7e
    unsigned short unknownValue0x80; //0x80
    unsigned short unknownValue0x82; //0x82
    unsigned short manaCostScale; //0x84 (baseRankCost * manaCostScale) / 10
    unsigned short counter; //0x86

    std::array<unsigned short, 20> skillIds; //0x88
    std::array<unsigned short, 20> skillLevels; //0xb0 when the skill unlockes

    std::string getName() const;
    void setName(const std::string& name);

    std::string getTitle() const;
    void setTitle(const std::string& title);

    void clear();

    void fromJson(const nlohmann::json& j);

    std::string toString() const;
};

static_assert(sizeof(PG_DisaDataCharacter) == 0xd8);
static_assert(offsetof(PG_DisaDataCharacter, characterId) == 0x56);
static_assert(offsetof(PG_DisaDataCharacter, baseStats) == 0x62);
static_assert(offsetof(PG_DisaDataCharacter, counter) == 0x86);
