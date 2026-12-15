#pragma once

#include <DisaFunctions.h>
#include <DisaDarkAssembly.h>
#include <nlohmann/json.hpp>
#include <optional>
#include <Disa/dataStructs/PG_DisaStats.h>
#include <Disa/dataStructs/PG_DisaDataCharacter.h>
#include <Disa/dataStructs/PG_DisaPartyCharacter.h>
#include <Disa/dataStructs/PG_DisaDataMagic.h>
#include <array>
#include <cstddef>
#include <cstdint>

struct DisaMapUnit;


/**
* @brief Unit inside current player party
* The number of units in player party is stored in aUnitsOwned.
* Located at &FP::getData<uint>(0x0061a45c) - 0x171.
*/
struct DisaPartyCharacterInfo : public PG_DisaPartyCharacter { //1720 unsigned char
    static std::string playerPartyToString();
    static std::string playerPartyToJson();

    /**
    * @brief Adds an empty unit (all zero, no mentor) at the end of the player party.
    * Only an interface for now, nothing calls it.
    * @return nullptr when the party is full, see addNewEntry(characterId, level).
    */
    static DisaPartyCharacterInfo* addNewEntry();
    /**
    * @brief Creates a new unit at the end of the player party.
    * Port of FUN_004d3f10 (same behaviour), the game uses it itself when a unit joins (FUN_00489420, script FUN_004b6420).
    * It calls 0x004dafc0, which builds the unit from the entry with characterId in the character table (entry 0 when the id is missing),
    * then writes the party index of the unit to 0x691 and increases aUnitsOwned.
    * hasCustomName (0x6b0) is set only for the original id ranges of generics, monsters, prinnies and 2900-2912, so never for custom ids.
    * @return nullptr when the party is full. The array has 128 records and the stored units (0x0065db12)
    * are kept at its end, so it is full once aUnitsOwned + stored units reaches 128.
    */
    static DisaPartyCharacterInfo* addNewEntry(unsigned short characterId, unsigned short level);
    /**
    * @brief Same as addNewEntry(characterId, level), but builds the record with the game's own FUN_004dafc0 (0x004dafc0).
    * Reference for the port FUN_004dafc0_buildCharacter.
    */
    static DisaPartyCharacterInfo* addNewEntryOriginal(unsigned short characterId, unsigned short level);
    static int16_t getSize();
    static DisaPartyCharacterInfo& getEntry(unsigned int index);

    static DisaPartyCharacterInfo* begin();
    static DisaPartyCharacterInfo* end();

};

/**
* @brief From Char.dat
*/
struct DisaDataCharacterInfo : public PG_DisaDataCharacter { //size 216
    /**
    * @brief Copies original data into our managed memory and swap all pointers to our data
    * Must be called before other functions
    */
    static void steal();
    static DisaDataCharacterInfo& addNewEntry();
    static unsigned int getSize();
    static DisaDataCharacterInfo& getEntry(unsigned int index);
    /**
    * @brief Index of the first entry with the character id, the same search the game does (for example in 0x004dafc0).
    * @return std::nullopt when no entry has the id
    */
    static std::optional<unsigned int> getIndexById(unsigned short characterId);

    static std::vector<DisaDataCharacterInfo>::iterator begin();
    static std::vector<DisaDataCharacterInfo>::iterator end();

    /**
    * @brief Convertrs the curret characters table to a string
    */
    static std::string globalToString();
};

struct DisaDataMagicInfo : public PG_DisaDataMagic {

    /**
    * @brief Copies original data into our managed memory and swap all pointers to our data
    * Must be called before other functions
    */
    static void steal();
    static DisaDataMagicInfo& addNewEntry();
    static unsigned int getSize();
    static DisaDataMagicInfo& getEntry(unsigned int index);

    static std::vector<DisaDataMagicInfo>::iterator begin();
    static std::vector<DisaDataMagicInfo>::iterator end();

    /**
    * @brief Convertrs the curret magic table to a string
    */
    static std::string globalToString();
};

//render status screen
void __fastcall FUN_0047f080_ProccessStatusMenu(unsigned int i);

/// Copies a shiftJis string from source to dist, about the same as std::strcpy
char* __fastcall FUN_004e3530_shiftJisCpy(char* dist, char* source);
/// Length of a shiftJis string, about the same as std::strlen
unsigned int __fastcall FUN_004e37b0_shiftJisLen(unsigned short* str);

void __fastcall FUN_004b5490(unsigned int portraitImageId, unsigned int portraitColor, int param_3, int param_4, int param_5, int param_6, int param_7);

void FUN_004b5490_NoneStd(int param_3, int param_4, int param_5, int param_6, int param_7);

//is called after characters where loaded
void __stdcall FUN_004cf3c0(); //called once the game has set up its data tables

/**
* @brief Writes the stored names and titles again in the current text style, so they match the loaded text banks.
* Covers the 128 party slots, the three units at 0x0065E468 and the senators. Called once at the end of loading a save.
* Original function: FUN_004cd1b0, called at 0x004CB5B3 by FUN_004cb380.
* @param textStyle DisaSettings::field_0x30, only stored into DisaSenatorEntry::nameTextStyle. The copy itself reads the setting.
* @warning Like the original, an unknown characterId reads the entry before the character table.
*/
void __fastcall FUN_004cd1b0_refreshNameTexts(uint32_t textStyle);

/**
* @brief Builds a new unit from the character data: clears the record, rolls the stats, picks the name and portrait.
* Original function: FUN_004dafc0 (__fastcall, ECX = character, EDX = characterId, stack: level, alliance, hasCustomName, caller cleans).
* The random calls stay the same: the inline generator on 0x0088AB98, FUN_0046e1a0 and FUN_004dadd0 (random name).
* FUN_0046dc60 (portrait) and FUN_004db610 (stat recalculation) are called too.
* @param characterId Searched in the character table, entry 0 is used when it is missing.
* @param alliance Stored to 0x692 (PG_DisaPartyCharacter::alliance) and 0x693, passed to FUN_004db610. 0 player, the map loader passes the alliance of the MPD actor (FUN_004d30e0 -> FUN_004d3150).
* @param hasCustomName Stored to 0x6b0 (only the low byte).
*/
void FUN_004dafc0_buildCharacter(DisaPartyCharacterInfo* character, int characterId, int level, uint8_t alliance, uint32_t hasCustomName);

/**
* @brief An action of a unit (attack, skill, throw ...), entries of 0x388 bytes at 0x005DB920, the current one is DAT_005d7c8c.
* FUN_0046fdc0 fills amount and statusChanges per target, FUN_0046f510 clears it. Skill scripts reach it through DisaScriptMemory 0x50.
*/
struct DisaBattleAction {
    uint32_t field0x0;                                     // 0x000
    std::array<int32_t, 32> amount;                        // 0x004 - damage per target, negative heals
    std::array<int16_t, 8> attackers;                      // 0x084 - unit indices, [0] acts, the rest are team attack helpers
    std::array<int16_t, 64> targets;                       // 0x094 - unit indices
    std::array<int16_t, 32> hitFlags;                      // 0x114 - 1 when the target is hit
    int16_t field0x154;                                    // 0x154
    int16_t targetCount;                                   // 0x156
    int16_t skillId;                                       // 0x158 - MAGIC.DAT id, 0 for the normal attack
    uint8_t field0x15a[0x22];                              // 0x15a
    std::array<std::array<int8_t, 0x10>, 32> statusChanges; // 0x17c - per target, added to the character bytes 0x304 to 0x30f
    int8_t drainPercent;                                   // 0x37c - effect 0x66, heals the attacker by this part of the damage
    uint8_t field0x37d[3];                                 // 0x37d
    int8_t helperCount;                                    // 0x380 - team attack helpers in attackers[1...], 0 or less acts alone
    uint8_t field0x381[7];                                 // 0x381
};
static_assert(sizeof(DisaBattleAction) == 0x388);
static_assert(offsetof(DisaBattleAction, attackers) == 0x84);
static_assert(offsetof(DisaBattleAction, hitFlags) == 0x114);
static_assert(offsetof(DisaBattleAction, statusChanges) == 0x17c);
static_assert(offsetof(DisaBattleAction, helperCount) == 0x380);

/**
* @brief Applies the hit of action to the victim: HP, ailments and stat changes, and on a kill the rewards (HL, mana, experience),
* the item world and Dark Assembly bookkeeping. Then levels up the attacker (also without a kill) and clamps the victim HP.
* Original function: FUN_00476160 (__fastcall, ECX = attacker, EDX = victim, stack: action, targetIndex, force, caller cleans).
* Heals are a negative amount, they never kill and so give no experience.
* @param attacker nullptr for damage without a source (geo panels, poison, self damage).
* @param targetIndex Index into DisaBattleAction::amount and statusChanges.
* @param force Not 0 applies the damage also on an Invincible geo panel.
* @return 1 when the victim died by this hit, the callers seen ignore it.
*/
int __fastcall FUN_00476160_applyHit(DisaMapUnit* attacker, DisaMapUnit* victim, DisaBattleAction* action, int targetIndex, int force);

/// FUN_00476160_applyHit for the call sites of the game, which clean the stack themselves.
int FUN_00476160_applyHit_NoneStd(DisaBattleAction* action, int targetIndex, int force);
