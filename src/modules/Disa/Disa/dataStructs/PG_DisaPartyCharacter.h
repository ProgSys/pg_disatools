#pragma once

#include <Disa/dataStructs/PG_DisaStats.h>
#include <cstddef>
#include <cstdint>
#include <span>

/**
* @brief An equippable item on a character or backpack
*/
struct PG_DisaEquippedItem { //size 0x90 (144)
    /**
    * @brief Info about a resident inside the item
    */
    struct DisaItemResident {
        unsigned short level; //+0x0
        unsigned char jobIdentifier; //+0x2 example 9 == Gladiator
        unsigned char characterClass; //+0x3 random monster name and character class.
    };


    std::array<DisaItemResident, 16> residentSlots; //0x00
    unsigned int unknownValue0x40; //0x40
    unsigned int unknownValue0x44; //0x44

    PG_DisaStats stats; //0x48 are recalculateed
    PG_DisaBaseStats baseStats; //0x68 then base stats of the item

    unsigned short id; //0x78 0 for an empty slot
    unsigned short level; //0x7a
    unsigned char field_0x7c; //0x7c
    unsigned char rarety; //0x7d
    unsigned char field_0x7e; //0x7e FUN_004db610 counts equipped items with the same value, also used for the weapon sprite (< 8, < 0x20)
    unsigned char itemType; //0x7f 1 - 7 weapon type (fists, sword, spear, bow, gun, axe, staff), 0x14 and 0x15 are used by the map item code

    unsigned char iconIndex; //0x80
    unsigned char maxResidents; //0x81
    int8_t movementBonus; //0x82 added to the movement by FUN_004db610
    int8_t jumpBonus; //0x83 added to the jumping power by FUN_004db610
    int8_t rank; //0x84 read signed (movsx)
    unsigned char range; //0x85
    unsigned char field_0x86; //0x86
    unsigned char field_0x87; //0x87

    unsigned int unknownValue0x88; //0x88
    unsigned int unknownValue0x8C; //0x8c

    nlohmann::json toJson() const;
};

static_assert(sizeof(PG_DisaEquippedItem) == 0x90);
static_assert(offsetof(PG_DisaEquippedItem, id) == 0x78);

/**
* @brief Unit inside current player party
* The number of units in player party is stored in aUnitsOwned.
* Located at &FP::getData<uint>(0x0061a45c) - 0x171.
*/
struct PG_DisaPartyCharacter { //size 0x6b8 (1720)
    constexpr static size_t byteSize = 1720;

    unsigned long long experience; //0x000 total number of experiance points the character has
    PG_DisaEquippedItem weapon; //0x008
    PG_DisaEquippedItem item1; //0x098
    PG_DisaEquippedItem item2; //0x128
    PG_DisaEquippedItem item3; //0x1b8

    std::array<char, 33> charName; //0x248 shiftJis encoded
    std::array<char, 27> charTitle; //0x269 shiftJis encoded

    /// Indices into specialistBonus with a known meaning
    enum ESpecialist : std::size_t {
        //ailment resistance, 1 or 99 when the matching immunity bit is set, plus the specialists
        Specialist_ResPoison = 20, //(PSN) character loses hp every turn
        Specialist_ResSleep = 21, //(SLP) character loses actions for a set number of turns based off of specialist strength
        Specialist_ResParalyze = 22, //(PAR) character can not move
        Specialist_ResForget = 23, //(F.G.T) character can not use special abilities
        Specialist_ResDeprave = 24, //(DPR) character can not gain EXP
        //added to the base resistances (baseResFire ...) to get activeResFire ...
        Specialist_ResFire = 25,
        Specialist_ResWind = 26,
        Specialist_ResIce = 27,
    };

    /**
    * @brief 0x284 sums of the specialists (residents) in the equipped items, index = resident jobIdentifier - 0x15, capped at 32000.
    * Written as a whole by FUN_004db610. Entries 40 - 42 are capped at 300, 43 at 1900 and 44 at 100.
    */
    std::array<int16_t, 64> specialistBonus; //0x284
    std::array<unsigned int, 2> field_0x304; //0x304 cleared after each map by FUN_004c7d90
    std::array<int8_t, 4> field_0x30c; //0x30c probably percent bonus of attack, defence, resistance and intelligence, FUN_004db610 scales them with (value + 100) / 100, cleared after each map by FUN_004c7d90 (probably temporary buffs / debuffs)
    std::array<unsigned int, 5> field_0x310; //0x310 cleared after each map by FUN_004c7d90

    std::array<unsigned int, 96> skillEXP; //0x324 total accumulated EXP throwout all levels
    std::array<unsigned short, 96> skillId; //0x4a4 from MAGIC.DAT
    std::array<unsigned char, 96> skillLevel; //0x564

    unsigned int currentHP; //0x5c4
    unsigned int currentSP; //0x5c8

    PG_DisaStats activeStats; //0x5cc active stats (they will recalculateed, based on equipped items and so on)
    PG_DisaStats stats; //0x5ec fixed character stats used to calculate active stats

    //weapon mastery (levels are saved seperatly, see weaponMasteryLevels)
    std::array<unsigned int, 8> weaponMasteryEXP; //0x60c fists, sword, spears, bows, guns, axes, staves, unknown (always zero)

    unsigned int mana; //0x62c
    PG_DisaBaseStats bonusStats; //0x630 added to the stats to compute final stats (FUN_004db610)
    std::array<unsigned char, 8> statGrowthRemainder; //0x640 the part of a level up stat gain below 1 (x % 100), carried over to the next level up
    std::array<unsigned char, 8> weaponMasteryLevels; //0x648 fists,sword, spears, bows, guns, axes, staves, unknown (always zero)
    std::array<unsigned char, 8> weaponMasteryBaseStats; //0x650 fists,sword, spears, bows, guns, axes, staves, unknown (always zero)
    std::array<unsigned char, 8> statGrowth; //0x658 low byte of the data baseStats, a level up adds 40 - 50 % of it to stats

    unsigned short level; //0x660 the game reads and writes only 16 bit
    unsigned short field_0x662; //0x662
    unsigned short characterId; //0x664 found in CHAR_E.DAT
    unsigned short spriteId; //0x666 found in CHAR_E.DAT
    unsigned short charDatIndex; //0x668 index of character data
    unsigned short field_0x66a; //0x66a copy of character data 0x5a
    unsigned short field_0x66c; //0x66c copy of character data 0x5c
    unsigned short field_0x66e; //0x66e
    unsigned short immunity; //0x670 copy of the character data immunity, bit 0 - 4 make the ailment resistances 99
    unsigned short field_0x672; //0x672 probably the offset of a random name in the name pool (FUN_004dadd0), 0 for a fixed name

    int8_t baseResFire; //0x674 -50, 0 or 50, plus Specialist_ResFire gives activeResFire
    int8_t baseResWind; //0x675
    int8_t baseResIce; //0x676
    int8_t activeResFire; //0x677 recalculated by FUN_004db610, clamped to -99 - 90
    int8_t activeResWind; //0x678
    int8_t activeResIce; //0x679

    unsigned char jumpingPowerBase; //0x67a (Jm) maximum height the character can move to an adjacent panel
    unsigned char jumpingPower; //0x67b
    unsigned char movementBase; //0x67c (MV) determines the number of panels the character can traverse
    unsigned char movement; //0x67d
    unsigned char counterBase; //0x67e
    unsigned char counter; //0x67f
    int8_t field_0x680; //0x680 probably a gender or voice variant, from the character data gender
    unsigned char skillCount; //0x681 number of entries in skillId, skillLevel and skillEXP (max 96)

    unsigned char paletteIndex; //0x682 found in CHAR_E.DAT (the color of character)
    unsigned char learnSpeed; //0x683 found in CHAR_E.DAT
    unsigned short field_0x684; //0x684 0xffff on create
    unsigned char field_0x686; //0x686
    unsigned char movementType; //0x687 copy of the character data movementType, DisaMapUnit::movementType (0 walk, 1 float, 2 warp)
    unsigned char attackRange; //0x688 the range of the weapon, without a weapon the character data 0x78
    unsigned char weaponType; //0x689 0 none, 1 - 7 the itemType of the weapon

    unsigned char weaponSprite; //0x68a from the weapon rank and field_0x7e (FUN_004db610), DisaMapUnit::weaponSprite reads it as % 20 sprite, / 20 palette
    unsigned char portraitImageId; //0x68b index found at FUN_0046dc60
    unsigned char portraitColor; //0x68c
    unsigned char field_0x68d; //0x68d
    unsigned char field_0x68e; //0x68e
    unsigned char field_0x68f; //0x68f 2 on create
    int8_t mentorIndex; //0x690 -1 for no mentor
    unsigned char rosterIndex; //0x691 index in the roster, renumbered after every move into or out of the reserve
    unsigned char alliance; //0x692 0 player, 1 enemy, 2 enemy third party ... (PG_MPD actor alliance), second argument of FUN_004db610, reset to 0 for roster units after each map by FUN_004c7d90
    unsigned char field_0x693; //0x693 alliance on the map, = alliance on create, set together with DisaMapUnit::alliance (0x401) by the script command in FUN_004b716a (sub-command 3), no reader found
    unsigned int field_0x694; //0x694
    unsigned short field_0x698; //0x698
    unsigned short field_0x69a; //0x69a
    unsigned int field_0x69c; //0x69c byte 0x69f == 1 probably halves the defence and doubles the resistance (FUN_004db610)
    unsigned int field_0x6a0; //0x6a0
    int32_t nameTextGroup; //0x6a4 text bank group of charName, -1 when the name is not from the text bank
    int32_t nameTextIndex; //0x6a8 text bank index of charName, -1 when the name is not from the text bank
    unsigned int nameTextStyle; //0x6ac the text style (DisaSettings::field_0x30) charName and charTitle are written in
    unsigned int hasCustomName; //0x6b0 1 when the player named the unit, then nameTextStyle is used and FUN_004cd1b0 keeps the name
    unsigned short field_0x6b4; //0x6b4
    unsigned short field_0x6b6; //0x6b6

    std::string getName() const;
    std::string getTitle() const;

    void setCustomPortraitId(unsigned short id);
    /**
    * @brief Sets the portrait from the face id of a mod character (PG_DisaModFacesModel::getFaceId).
    * A custom face id sets the custom portrait, an original face id sets portraitImageId, 0 (no face) changes nothing.
    */
    void setPortraitFromFaceId(unsigned short faceId);

    /**
    * @brief The status bytes 0x304 to 0x30f, FUN_00476160 adds the status changes of a hit to them.
    * 0x305 to 0x309 are the ailment turns (poison, sleep, paralyze, forget, deprave), clamped to 0 - 100.
    * 0x30c to 0x30f are the stat percent bonuses (field_0x30c), clamped to -50 - 100.
    */
    std::span<int8_t, 12> getStatusBytes();
    /// Deprave turns left (byte 0x309), a depraved character gains no experience and no mana.
    bool isDepraved() const;
    /// Low byte of field_0x684, the resident slot of the unit in the item world floor item, negative when it is none.
    int8_t getItemWorldResidentIndex() const;
    /// Byte 0x69e, not 0 quarters the experience a kill of this character gives (FUN_00476160).
    bool isExperienceQuartered() const;

    std::string toString() const;
    nlohmann::json toJson() const;
};

static_assert(sizeof(PG_DisaPartyCharacter) == PG_DisaPartyCharacter::byteSize);
static_assert(offsetof(PG_DisaPartyCharacter, charName) == 0x248);
static_assert(offsetof(PG_DisaPartyCharacter, skillEXP) == 0x324);
static_assert(offsetof(PG_DisaPartyCharacter, currentHP) == 0x5c4);
static_assert(offsetof(PG_DisaPartyCharacter, level) == 0x660);
static_assert(offsetof(PG_DisaPartyCharacter, mentorIndex) == 0x690);
static_assert(offsetof(PG_DisaPartyCharacter, nameTextGroup) == 0x6a4);
