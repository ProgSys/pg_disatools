#include "DisaCharacterFunctions.h"

#include <sstream>
#include <iomanip>
#include <ranges>
#include <span>
#include <cstring>
#include <cmath>
#include <cstddef>
#include <algorithm>
#include <bit>
#include <tuple>
#include "FunctionPatcher.h"
#include <Util/Debug/PG_DebugOut.h>
#include <Util/PG_StringUtil.h>
#include <Disa/fileformats/PG_ShiftJisEncoder.h>
#include <Disa/fileformats/PG_JsonUtil.h>
#include <Disa/utils/PG_DisaDataRemap.h>
#include <DisaDataFunctions.h>
#include <DisaMapFunctions.h>
#include <Stream/PG_StreamInByteFile.h>
#include <Managers/DisaCustomModificationsManager.h>
#include <Disa/modifications/PG_DisaModCharactersModel.h>
#include <Resources/PG_ResourceManager.h>

using namespace PG_JsonUtil;

static PG_DisaDataRemap<DisaDataCharacterInfo, FP, 0x005d9cdc, 0x00663ff8> gDisaDataCharacterRemap;
static PG_DisaDataRemap<DisaDataMagicInfo, FP, 0x0066402c, 0x00664030> gDisaDataMagicRemap;


void DisaDataCharacterInfo::steal() {
    gDisaDataCharacterRemap.performSteal();
}

DisaDataCharacterInfo& DisaDataCharacterInfo::addNewEntry() {
    return gDisaDataCharacterRemap.addNewEntry();
}

unsigned int DisaDataCharacterInfo::getSize() {
    return gDisaDataCharacterRemap.customData.size(); //FP::getData<unsigned int>(0x00663ff8);
}

DisaDataCharacterInfo& DisaDataCharacterInfo::getEntry(unsigned int index) {
    return gDisaDataCharacterRemap.customData[index];
}

std::optional<unsigned int> DisaDataCharacterInfo::getIndexById(unsigned short characterId) {
    const auto& characters = gDisaDataCharacterRemap.customData;
    auto findIt = std::ranges::find(characters, characterId, &DisaDataCharacterInfo::characterId);
    if (findIt == characters.end()) return std::nullopt;
    return static_cast<unsigned int>(std::distance(characters.begin(), findIt));
}

std::vector<DisaDataCharacterInfo>::iterator DisaDataCharacterInfo::begin() {
    return gDisaDataCharacterRemap.customData.begin();
}
std::vector<DisaDataCharacterInfo>::iterator DisaDataCharacterInfo::end() {
    return gDisaDataCharacterRemap.customData.end();
}

/**
* @brief Convertrs the curret characters table to a string
*/
std::string DisaDataCharacterInfo::globalToString() {
    std::stringstream stream;

    stream << " == Global characters with " << DisaDataCharacterInfo::getSize() << " entries == \n";
    for (const DisaDataCharacterInfo& info : std::ranges::subrange(DisaDataCharacterInfo::begin(), DisaDataCharacterInfo::end())) {
        stream << " - 0x" << std::hex << &info << std::dec << ": " << info.toString() << "\n";
    }

    return stream.str();
}

void DisaDataMagicInfo::steal() {
    gDisaDataMagicRemap.performSteal();
}

DisaDataMagicInfo& DisaDataMagicInfo::addNewEntry() {
    return gDisaDataMagicRemap.addNewEntry();
}
unsigned int DisaDataMagicInfo::getSize() {
    return gDisaDataMagicRemap.customData.size();
}

DisaDataMagicInfo& DisaDataMagicInfo::getEntry(unsigned int index) {
    return gDisaDataMagicRemap.customData[index];
}

std::vector<DisaDataMagicInfo>::iterator DisaDataMagicInfo::begin() {
    return gDisaDataMagicRemap.customData.begin();
}
std::vector<DisaDataMagicInfo>::iterator DisaDataMagicInfo::end() {
    return gDisaDataMagicRemap.customData.end();
}

std::string DisaDataMagicInfo::globalToString() {
    std::stringstream stream;

    stream << " == Global magic/skills with " << DisaDataMagicInfo::getSize() << " items == \n";
    for (DisaDataMagicInfo& info : std::ranges::subrange(DisaDataMagicInfo::begin(), DisaDataMagicInfo::end())) {
        stream << " - 0x" << std::hex << &info << std::dec << ": " << info.toString() << "\n";
    }

    return stream.str();
}


std::string DisaPartyCharacterInfo::playerPartyToString() {
    std::stringstream stream;
    const unsigned int unitsOwnedSize = FP::getData<unsigned short>(aUnitsOwned);
    stream << " == Player Party with " << unitsOwnedSize << " units == \n";
    const auto* info = &FP::getData<DisaPartyCharacterInfo>(0x0061a45c - 0x171 * 4);
    for (int i = 0; i < unitsOwnedSize; ++i) {
        stream << " - 0x" << std::hex << info << std::dec << ": " << info->toString() << "\n";
        ++info;
    }

    return stream.str();
}

std::string DisaPartyCharacterInfo::playerPartyToJson() {
    nlohmann::json j;
    j["version"] = 1;
    j["buildDate"] = std::string(__DATE__);
    const unsigned int unitsOwnedSize = FP::getData<unsigned short>(aUnitsOwned);
    if (unitsOwnedSize == 0) return j.dump(4);

    nlohmann::json& charcters = j["characters"];
    DisaPartyCharacterInfo* info = &FP::getData<DisaPartyCharacterInfo>(0x0061a45c - 0x171 * 4);
    for (int i = 0; i < unitsOwnedSize; ++i) {
        charcters.push_back(info->toJson());
        ++info;
    }

    return j.dump(4);
}

DisaPartyCharacterInfo* DisaPartyCharacterInfo::addNewEntry() {
    unsigned short& unitsOwnedSize = FP::getData<unsigned short>(aUnitsOwned);
    //same full check as FUN_004d3f10, the reserve sits at the end of the same 128 records
    if (unitsOwnedSize + FP::getData<int16_t>(aUnitsReserve) >= static_cast<int>(partyCapacity)) return nullptr;

    DisaPartyCharacterInfo* ret = begin() + unitsOwnedSize;
    memset((char*)ret, 0, sizeof(DisaPartyCharacterInfo));
    ret->mentorIndex = -1;
    ret->rosterIndex = static_cast<unsigned char>(unitsOwnedSize); //party index, the game sets it on every new unit
    ++unitsOwnedSize;
    return ret;
}

namespace {
    /**
    * @brief Kinds of characters the player names or that get a random name (generics, monsters, prinnies, 2900-2912).
    * Becomes hasCustomName (0x6b0) via FUN_004dafc0, so a language change (FUN_004cd1b0) keeps their name.
    * Inlined in FUN_004d3f10 at 0x004D3F38 - 0x004D3F79. Signed compares, except the last range, which is unsigned like the original.
    */
    constexpr bool hasCustomNameById(int characterId) {
        return (characterId >= 0x3e8 && characterId < 0x85c)               // 1000 - 2139
            || (characterId >= 0x866 && characterId < 0x898)               // 2150 - 2199
            || (characterId >= 0x8a2 && characterId < 0x8a8)               // 2210 - 2215
            || !(0xcu < static_cast<unsigned int>(characterId) - 0xb54u);   // 2900 - 2912
    }
    static_assert(!hasCustomNameById(999) && hasCustomNameById(1000) && hasCustomNameById(2139) && !hasCustomNameById(2140));
    static_assert(hasCustomNameById(2150) && hasCustomNameById(2199) && !hasCustomNameById(2200));
    static_assert(hasCustomNameById(2210) && hasCustomNameById(2215) && !hasCustomNameById(2216));
    static_assert(!hasCustomNameById(2899) && hasCustomNameById(2900) && hasCustomNameById(2912) && !hasCustomNameById(2913));
    static_assert(!hasCustomNameById(-1) && !hasCustomNameById(1));
}

namespace {
    /**
    * @brief FUN_004d3f10 around the function that builds the record, shared by addNewEntry and addNewEntryOriginal.
    * @param buildCharacter Called like FUN_004dafc0(record, characterId, level, alliance, hasCustomName).
    */
    template<typename BuildFunc>
    DisaPartyCharacterInfo* FUN_004d3f10_addCharacterToParty(unsigned short characterId, unsigned short level, BuildFunc&& buildCharacter) {
        //Original function: FUN_004d3f10 (__fastcall, ECX = characterId, EDX = level)
        int16_t& unitsOwned = FP::getData<int16_t>(aUnitsOwned);
        //reserve is read first like the original, the sum is done in int (movsx both, cmp 0x80)
        if (static_cast<int>(FP::getData<int16_t>(aUnitsReserve)) + static_cast<int>(unitsOwned) >= static_cast<int>(partyCapacity)) {
            return nullptr;
        }

        const std::span<DisaPartyCharacterInfo, partyCapacity> party(DisaPartyCharacterInfo::begin(), partyCapacity);
        DisaPartyCharacterInfo* const character = &party[static_cast<int>(unitsOwned)];
        const int id = static_cast<int>(characterId); //the original works on the full 32 bit ECX

        //FUN_004dafc0(record, characterId, level, alliance -> 0x692/0x693, hasCustomName -> 0x6b0)
        buildCharacter(character, id, static_cast<int>(level), uint8_t{ 0 }, hasCustomNameById(id) ? 1u : 0u);

        //Party index: the low byte of aUnitsOwned, read again after the call like the original (mov cl, byte ptr [0x65db10])
        character->rosterIndex = FP::getData<uint8_t>(aUnitsOwned);
        ++unitsOwned; //inc word ptr [0x65db10], wraps as int16
        return character;
    }

    /// Unbounded like the original, a long text runs over the end of the target field (the shift-JIS copy stops after 256 bytes)
    void FUN_004dafc0_copyText(char* target, const char* source, bool isOldTextStyle) {
        if (isOldTextStyle) std::strcpy(target, source);
        else copyShiftJis(source, target, 256); //FUN_004dafc0
    }

    /**
    * @brief Portrait of character 0xb66, the one of the prinny 0x8a2. Inlined in FUN_004dafc0 at 0x004DB2E1.
    * @return The face index and portrait color, both 0 when the prinny or its face is not found.
    */
    std::pair<int, int> FUN_004dafc0_findPrinnyPortrait() {
        const auto* characters = FP::getData<const DisaDataCharacterInfo*>(0x005d9cdc);
        const auto characterRange = std::span(characters, std::max(FP::getData<int32_t>(0x00663ff8), 0));
        const auto prinnyIt = std::ranges::find(characterRange, uint16_t{ 0x8a2 }, &DisaDataCharacterInfo::characterId);
        if (prinnyIt == characterRange.end()) return { 0, 0 };

        const int spriteId = static_cast<int16_t>(prinnyIt->spriteId);
        const int color = static_cast<int8_t>(prinnyIt->paletteIndex);
        const auto* faceSpriteIds = FP::getData<const int16_t*>(0x00663ff0);
        const auto faceRange = std::span(faceSpriteIds, std::max(FP::getData<int32_t>(0x00663ff4), 0));
        const auto faceIt = std::ranges::find(faceRange, spriteId, [](int16_t faceSpriteId) { return static_cast<int>(faceSpriteId); });
        if (faceIt == faceRange.end()) return { 0, 0 };
        return { static_cast<int>(std::distance(faceRange.begin(), faceIt)), color };
    }
}

void FUN_004dafc0_buildCharacter(DisaPartyCharacterInfo* character, int characterId, int level, uint8_t alliance, uint32_t hasCustomName) {

    //find the character data, the first entry with the id, entry 0 when there is none
    const auto* characters = FP::getData<const DisaDataCharacterInfo*>(0x005d9cdc);
    const auto characterRange = std::span(characters, std::max(FP::getData<int32_t>(0x00663ff8), 0));
    const auto findIt = std::ranges::find(characterRange, characterId, [](const DisaDataCharacterInfo& c) { return static_cast<int>(static_cast<int16_t>(c.characterId)); });
    const int dataIndex = findIt != characterRange.end() ? static_cast<int>(std::distance(characterRange.begin(), findIt)) : 0;

    std::memset(character, 0, sizeof(DisaPartyCharacterInfo));
    character->alliance = alliance;
    character->mapAlliance = alliance;
    character->charDatIndex = static_cast<uint16_t>(dataIndex);
    const DisaDataCharacterInfo& data = FP::getData<const DisaDataCharacterInfo*>(0x005d9cdc)[dataIndex];
    character->level = static_cast<uint16_t>(level); //only the low word of level is written

    //roll the 8 stats: (random % 7 + 47) * baseStat * (level + 1) / 100, all 32 bit
    {
        uint64_t& randomState = FP::getData<uint64_t>(0x0088ab98);
        const auto baseStats = std::bit_cast<std::array<uint16_t, 8>>(data.baseStats);
        std::array<uint32_t, 8> rolledStats{};
        for (std::size_t i = 0; i < rolledStats.size(); ++i) {
            randomState = randomState * 0x36d + 0xe021; //__allmul + adc, the same generator as the original
            const uint32_t roll = static_cast<uint32_t>(randomState % 7) + 0x2f;
            uint32_t value = roll * static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(baseStats[i])));
            value *= static_cast<uint32_t>(level + 1);
            rolledStats[i] = value / 100;
        }
        character->activeStats = std::bit_cast<PG_DisaStats>(rolledStats);
    }

    character->field_0x66a = data.unknownValue0x5a;
    character->field_0x66c = data.unknownValue0x5c;
    character->immunity = data.immunity; 
    character->learnSpeed = data.learnSpeed;
    character->jumpingPower = data.jumpPower;
    character->jumpingPowerBase = data.jumpPower;
    character->movement = static_cast<uint8_t>(data.movement);
    character->movementBase = static_cast<uint8_t>(data.movement);
    character->characterId = data.characterId;
    character->counter = static_cast<uint8_t>(data.counter);
    character->counterBase = static_cast<uint8_t>(data.counter);
    character->creationQuality = 0x02; //average, mov word ptr [edi + 0x68f], 0xff02 also writes the mentorIndex
    character->mentorIndex = -1;
    character->rosterIndex = 0xff;
    character->mana = 0;

    //base resistances fire, wind and ice: three different random values -1, 0 or 1, times 50
    std::array<int8_t, 3> baseRes{}; //0 like after the memset, FUN_0046e1a0 doesn't read the record
    for (std::size_t count = 0; count < baseRes.size();) {
        const int value = static_cast<int>(FP::callFastFarA<uint32_t>(0x0046e1a0, 3)) - 1;
        const bool isUsed = std::ranges::any_of(std::span(baseRes).first(count), [value](int8_t res) { return res == value; }); //TODO could be contains
        if (isUsed) continue;
        baseRes[count++] = static_cast<int8_t>(value);
    }
    for (int8_t& res : baseRes) res = static_cast<int8_t>(res * 0x32); //8 bit imul

    const int16_t recordId = static_cast<int16_t>(character->characterId);
    if (recordId < 1000 || recordId == 0x898) {
        baseRes = { 0, 0, 0 };
    }

    switch (recordId) {
    case 1100: case 1110:
        baseRes = { 50, 0, -50 };
        break;
    case 1101: case 1111:
        baseRes[1] = 50;
        if (FP::callFastFarA<uint32_t>(0x0046e1a0, 100) < 0x32u) {
            baseRes[0] = -50; baseRes[2] = 0;
        }
        else {
            baseRes[0] = 0; baseRes[2] = -50;
        }
        break;
    case 1102: case 1112:
        baseRes = { -50, 0, 50 };
        break;
    default: break;
    }
    character->baseResFire = baseRes[0];
    character->baseResWind = baseRes[1];
    character->baseResIce = baseRes[2];

    //name kind from the gender: 0 = name from the data, otherwise the name group for FUN_004dadd0 plus 1
    int nameKind = static_cast<int8_t>(data.gender);
    int8_t& genderByte = character->gender;
    if (characterId == 0xb66) { // 2918
        genderByte = 0;
        nameKind = 0;
    }
    else if (static_cast<uint32_t>(nameKind) <= 0xd) {
        switch (nameKind) {
        case 0: case 1: case 2:
            genderByte = static_cast<int8_t>(nameKind);
            nameKind = 0;
            break;
        case 11: case 12:
            nameKind -= 10;
            genderByte = static_cast<int8_t>(nameKind);
            break;
        case 13: {
            const int8_t randomGender = FP::callFastFarA<uint32_t>(0x0046e1a0, 100) < 0x32u ? 2 : 1;
            genderByte = randomGender;
            nameKind = randomGender + 2;
            break;
        }
        default: break; //3 - 10 keep the gender as name kind
        }
    }

    character->movementType = static_cast<uint8_t>(data.movementType);
    character->attackRange = static_cast<uint8_t>(data.unknownValue0x78);
    character->itemWorldResidentIndex = -1; //mov word ptr [edi + 0x684], 0xffff
    character->field_0x685 = 0xff;

    //portrait
    {
        int faceIndex = 0;
        int faceColor = 0;
        if (characterId == 0xb66) {
            std::tie(faceIndex, faceColor) = FUN_004dafc0_findPrinnyPortrait();
        }
        else {
            FP::callFastFarA<int>(0x0046dc60, characterId, &faceIndex, &faceColor);
        }
        character->portraitImageId = static_cast<uint8_t>(faceIndex);
        character->portraitColor = static_cast<uint8_t>(faceColor);
    }

    character->spriteId = data.spriteId;
    character->paletteIndex = data.paletteIndex;
    {
        const auto baseStats = std::bit_cast<std::array<uint16_t, 8>>(data.baseStats);
        auto activeStats = std::bit_cast<std::array<uint32_t, 8>>(character->activeStats);
        auto stats = std::bit_cast<std::array<uint32_t, 8>>(character->stats);

        for (std::size_t i = 0; i < 7; ++i) { //only 7, the 8th weapon mastery stays 0
            character->weaponMasteryBaseStats[i] = data.weaponMasteryBaseStats[i];
            character->statGrowth[i] = static_cast<uint8_t>(baseStats[i]);
            stats[i] = activeStats[i];
        }
        character->statGrowth[7] = static_cast<uint8_t>(baseStats[7]);
        stats[7] = activeStats[7];
        character->stats = std::bit_cast<PG_DisaStats>(stats);
    }

    //experience for the level, the scale of the data entry found above
    if (level == 1) {
        character->experience = 0;
    }
    else {
        const int16_t experienceScale = static_cast<int16_t>(FP::getData<const DisaDataCharacterInfo*>(0x005d9cdc)[static_cast<int16_t>(character->charDatIndex)].experienceScale);
        const uint64_t levelExperience = (&FP::getData<uint64_t>(0x005e9b20))[level];
        character->experience = static_cast<uint64_t>(static_cast<int64_t>(experienceScale)) * levelExperience;
    }

    //name: from the data, or a random one (FUN_004dadd0 also sets the text bank group and index)
    uint16_t nameResult = 0;
    if (nameKind == 0) {
        const uint32_t textStyle = FP::getData<DisaSettings*>(0x005d7c40)->field_0x30;
        FUN_004dafc0_copyText(character->charName.data(), data.name.data(), textStyle == 0 || textStyle == 1);
        character->nameTextGroup = -1;
        character->nameTextIndex = -1;
    }
    else {
        nameResult = static_cast<uint16_t>(FP::callFastFarA<uint32_t>(0x004dadd0, nameKind - 1, character->charName.data(), &character->nameTextGroup, &character->nameTextIndex));
    }
    character->randomNameOffset = nameResult;

    const DisaSettings* settings = FP::getData<DisaSettings*>(0x005d7c40);
    character->nameTextStyle = settings->field_0x30;
    character->hasCustomName = static_cast<uint8_t>(hasCustomName);
    FUN_004dafc0_copyText(character->charTitle.data(), data.title.data(), settings->field_0x30 == 0 || settings->field_0x30 == 1);

    FP::callFastFarA<void>(0x004db610, character, static_cast<uint32_t>(character->alliance)); //recalculates the stats
    character->currentHP = character->activeStats.hp;
    character->currentSP = character->activeStats.sp;
}

DisaPartyCharacterInfo* DisaPartyCharacterInfo::addNewEntry(unsigned short characterId, unsigned short level) {
    return FUN_004d3f10_addCharacterToParty(characterId, level, &FUN_004dafc0_buildCharacter);
}

DisaPartyCharacterInfo* DisaPartyCharacterInfo::addNewEntryOriginal(unsigned short characterId, unsigned short level) {
    return FUN_004d3f10_addCharacterToParty(characterId, level, [](DisaPartyCharacterInfo* character, int id, int lvl, uint8_t alliance, uint32_t hasCustomName) {
        //the game's FUN_004dafc0, caller cleans 0xc bytes
        FP::callFastFarA<void>(0x004dafc0, character, id, lvl, static_cast<int>(alliance), static_cast<int>(hasCustomName));
    });
}

int16_t DisaPartyCharacterInfo::getSize() {
    return FP::getData<int16_t>(aUnitsOwned);
}
DisaPartyCharacterInfo& DisaPartyCharacterInfo::getEntry(unsigned int index) {
    return *(&FP::getData<DisaPartyCharacterInfo>(0x0061a45c - 0x171 * 4) + index);
}

DisaPartyCharacterInfo* DisaPartyCharacterInfo::begin() {
    return &FP::getData<DisaPartyCharacterInfo>(0x0061a45c - 0x171 * 4);
}

DisaPartyCharacterInfo* DisaPartyCharacterInfo::end() {
    return (&FP::getData<DisaPartyCharacterInfo>(0x0061a45c - 0x171 * 4) + getSize());
}

void __fastcall FUN_0047f080_ProccessStatusMenu(unsigned int param_1) {
    constexpr unsigned int aStatusMenuCursorIndex = 0x0088ad2c;
    constexpr unsigned int aStatusMenuScrollOffset = 0x0088ad30;

    int& cursorIndex = FP::getData<int>(aStatusMenuCursorIndex); //cursor index
    const int oldCursorIndex = cursorIndex; //used to check chenged
    int& scrollOffset = FP::getData<int>(aStatusMenuScrollOffset);

    constexpr unsigned int menuEntries = 8u;
    const unsigned int unitsOwnedSize = FP::getData<unsigned short>(aUnitsOwned);
    const unsigned int numberOfDisplayEntries = std::min(menuEntries, unitsOwnedSize);


    DisaKeyStates& keyStates = FP::getData<DisaKeyStates>(0x00778d98);
    //EXIT
    if (keyStates.isKeyPressed(DisaKeyStates::Cancel) || FP::callFastFarA<bool>(fIsExitPressed, 0)) {

        *(int*)(FP::getData<unsigned int>(0x005d7c70) + 0x30543c) = 0;
        int iVar1 = FP::getData<int>(0x00677274);
        keyStates.clear();
        FP::callFastFarA<void>(fPlaySound, 7, iVar1, 0, param_1, 0);
        FP::getData<int>(0x0088ace0) = 0;
    }

    //ENTER details for unit
    if (keyStates.isKeyPressed(DisaKeyStates::Select) ||
        (FP::callFastFarA<bool>(fIsMouseCursorInAABB, 0x20, 0x16, 0x13e, (numberOfDisplayEntries + 1) * 0x16, '\0') && FP::callFastFarA<bool>(fIsLeftMouseBtnClicked, false)) ||
        (*(char*)(FP::getData<unsigned int>(0x005d7c70) + 0x305438) == '\0' && *(char*)(FP::getData<unsigned int>(0x005d7c70) + 0x30543a) != '\0' && ((FP::getData<unsigned int>(0x00701c58) & 0x2000000) != 0))) {

        *(int*)(FP::getData<unsigned int>(0x005d7c70) + 0x30543c) = 0;
        int iVar2 = FP::getData<int>(0x00677274);
        int iVar1 = FP::getData<int>(0x005d7c70);
        keyStates.clear();
        FP::callFastFarA<void>(fPlaySound, 1, iVar2, 0, iVar1, 0);

        FP::getData<int>(0x0088ace0) = FP::getData<int>(0x0088ace4); //set menu to open (6)
        FP::getData<int>(0x0088ad34) = scrollOffset + cursorIndex; //selected unit index


        FP::getData<int>(0x0088ace8) = 0;
        FP::getData<int>(0x0088ad10) = 0;
        FP::getData<int>(0x0088acfc) = 0;
        FP::getData<int>(0x0088acf4) = 0;
        FP::getData<int>(0x0088ad00) = 0;
        FP::getData<int>(0x0088acf8) = 0;
        FP::getData<int>(0x0088ad38) = 0;
    }


    FP::callFastFarA<void>(0x0050fb90, 0x20, 0x16, 0x11e, 0x16, numberOfDisplayEntries, &cursorIndex, '\0'); //hand cursor position
    FP::callFastFarA<void>(0x0050fc10, 0x20, 0x16, 0x11e, 0x16, numberOfDisplayEntries, &cursorIndex, scrollOffset, (int)FP::getData<short>(0x0065db10));
    const bool hoverChanged = oldCursorIndex != cursorIndex;

    if (hoverChanged) {
        FP::callFastFarA<void>(fPlaySound, 3, FP::getData<int>(0x00677274), 0, 0, 0);
    }

    if (unitsOwnedSize > 0) {
        const int endScrollIndex = unitsOwnedSize <= menuEntries ? 0 : unitsOwnedSize - menuEntries;
        const unsigned char selectionChangedByte = hoverChanged ? 2 : 0;

        //HoverIndex, EntriesScrollOffset, numberOfDisplayEntries, endScrollIndex, selectionChangedByte
        FP::callFastFarA(fHandleListScrolling, &cursorIndex, &scrollOffset, numberOfDisplayEntries, endScrollIndex, selectionChangedByte); //handle scrolling
    }
    else {
        scrollOffset = 0;
        cursorIndex = 0;
    }

    FP::callFastFarA<void>(0x0047ac30, 0);//render status screen
}

/**
* @brief Copy a shiftJis string from source to dist
* About the same as std::strcpy
*/
char* __fastcall FUN_004e3530_shiftJisCpy(char* dist, char* source) {

    if (!dist || !source) return nullptr;
    copyShiftJis(source, dist, 256); //the original loops while len <= 255, in steps of 2
    return dist;
}

/**
* @brief Compulte length of a shiftJis string
* About the same as std::strlen
*/
unsigned int __fastcall FUN_004e37b0_shiftJisLen(unsigned short* str) {
    if (!str) return 0;

    unsigned int len = 0;
    while (unsigned short v = *str) {
        if (v == 0 || v == 0x20 || v == 0x3000 || (0xff00 < v && v < 0xff5e) || v == 0x2018 || v == 0x2019 || v == 0x201c || v == 0x201d || v == 0x2461) {
            ++len;
        }
        else {
            len += 2;
        }
        ++str;
    }
    return len;
}

namespace {
    /// DAT_00664070 holds per group a table of 16 bit offsets into DAT_00664068. FUN_00489b60 loads both per text style.
    const char* DAT_00664068_getBankText(int group, int index) {
        const uint16_t* offsets = (&FP::getData<const uint16_t*>(0x00664070))[group];
        return FP::getData<const char*>(0x00664068) + offsets[index];
    }

    /**
    * @brief Finds the character in DAT_005d9cdc the way FUN_004cd1b0 does, the first entry with the id.
    * Returns the entry before the table when the id is unknown, the original reads it without a check.
    */
    const DisaDataCharacterInfo* DAT_005d9cdc_findCharacterOrBefore(unsigned short characterId) {
        const auto* characters = FP::getData<const DisaDataCharacterInfo*>(0x005d9cdc);
        const auto range = std::ranges::subrange(characters, characters + std::max(FP::getData<int32_t>(0x00663ff8), 0));
        if (auto findIt = std::ranges::find(range, characterId, &DisaDataCharacterInfo::characterId); findIt != range.end()) return findIt;
        return nullptr;  //BEGIN-END custom code 
        //BUG kept from the original: table[-1], can be unmapped once PG_DisaDataRemap moved the table into a std::vector
        //return reinterpret_cast<const DisaDataCharacterInfo*>(reinterpret_cast<uintptr_t>(characters) - sizeof(DisaDataCharacterInfo));
    }

    /// Unbounded like the original, a long source runs over the end of target.
    void copyNameText(char* target, const char* source, bool isOldTextStyle) {
        if (isOldTextStyle) std::strcpy(target, source);
        else FUN_004e3530_shiftJisCpy(target, const_cast<char*>(source));
    }
}

void __fastcall FUN_004cd1b0_refreshNameTexts(uint32_t textStyle) {

    const uint32_t currentStyle = FP::getData<DisaSettings*>(0x005d7c40)->field_0x30;
    const bool isOldTextStyle = currentStyle == 0 || currentStyle == 1;

    for (DisaPartyCharacterInfo& unit : std::span(DisaPartyCharacterInfo::begin(), 128)) {
        const DisaDataCharacterInfo* character = DAT_005d9cdc_findCharacterOrBefore(unit.characterId);
        if (!character) continue; //BEGIN-END custom code 
        if (unit.hasCustomName == 0 && unit.nameTextGroup == -1 && unit.nameTextIndex == -1) {
            copyNameText(unit.charName.data(), character->name.data(), isOldTextStyle);
        }
        copyNameText(unit.charTitle.data(), character->title.data(), isOldTextStyle);
    }

    for (DisaPartyCharacterInfo& unit : std::span(&FP::getData<DisaPartyCharacterInfo>(0x0065e468), 3)) {
        const DisaDataCharacterInfo* character = DAT_005d9cdc_findCharacterOrBefore(unit.characterId);
        if (!character) continue; //BEGIN-END custom code 
        const bool isBankName = unit.nameTextGroup != -1 || unit.nameTextIndex != -1;
        const char* name = isBankName ? DAT_00664068_getBankText(unit.nameTextGroup, unit.nameTextIndex) : character->name.data();
        copyNameText(unit.charName.data(), name, isOldTextStyle);
        copyNameText(unit.charTitle.data(), character->title.data(), isOldTextStyle);
    }

    //in order, a long name can run into the group and index of the next senator
    for (DisaSenatorEntry& senator : FP::getData<std::array<DisaSenatorEntry, 0x200>>(0x0064fa98)) {
        copyNameText(senator.name.data(), DAT_00664068_getBankText(senator.nameTextGroup, senator.nameTextIndex), isOldTextStyle);
        senator.nameTextStyle = static_cast<uint8_t>(textStyle);
    }
}

void __fastcall FUN_004b5490(unsigned int portraitImageId, unsigned int portraitColor, int param_3, int param_4, int param_5, int param_6, int param_7) {
    const DisaSettings* settings = FP::getData<DisaSettings*>(0x005d7c40);

    //CUSTOM CODE START
    if (portraitColor & 0x80) { //indicator that custom
        portraitColor = portraitColor & ~0x80;//remove indicator bit
        unsigned short id = portraitImageId | portraitColor << 8;
        if (DisaCustomModificationsManager::FaceData* face = DisaCustomModificationsManager::get()->getFaceData(id, settings->field_0x21)) {
            const unsigned int imgSize = face->isHD ? 160 : 40;
            FP::callFastFarA<void>(0x0050eb30, face->image.getGameImage(), (float*)&FP::getData<float>(0x005ad534), (float)param_3, (float)param_4, param_5, param_6, param_7, 0, 0, imgSize, imgSize, portraitColor);
        }
        return;
    }
    //CUSTOM CODE END

    unsigned int imageOffset = portraitImageId;
    unsigned int imgSize = settings->field_0x21 ? 160 : 40;

    if (portraitColor != 0 && settings->field_0x21 != 0) {
        //they hard coded the locations of all the portrait files when coloring is involved
        if (portraitImageId < 10) {
            imageOffset = (portraitImageId + 14) * 5;
        }
        else if (portraitImageId < 24) {
            imageOffset = portraitImageId * 5 + 71;
        }
        else if (portraitImageId < 58) {
            imageOffset = portraitImageId * 5 + 72;
        }
        else {
            imageOffset = portraitImageId * 5 + 74;
        }
        imageOffset += portraitColor;
    }
    char* imgHeader;
    //CUSTOM CODE START
    if (DisaCustomModificationsManager::FaceData* face = DisaCustomModificationsManager::get()->getFaceData(imageOffset, settings->field_0x21)) {
        imgHeader = (char*)face->image.getGameImage();
        imgSize = face->isHD ? 160 : 40;
    }
    else { //CUSTOM CODE END
        imgHeader = FP::getData<char*>(0x00664098) + imageOffset * 0x88;//PortraitImageHeaders
    }


    FP::callFastFarA<void>(0x0050eb30, imgHeader, (float*)&FP::getData<float>(0x005ad534), (float)param_3, (float)param_4, param_5, param_6, param_7, 0, 0, imgSize, imgSize, portraitColor);
}

__declspec(naked) void FUN_004b5490_NoneStd(int param_3, int param_4, int param_5, int param_6, int param_7) {
    //for some reason the original assebly expects __fastcall to NOT destroy the stack
    __asm {
        push [esp + 20]
        push [esp + 20]
        push [esp + 20]
        push [esp + 20]
        push [esp + 20]

        call FUN_004b5490
        ret
    }
}

void __stdcall FUN_004cf3c0() {
    FP::callStdFarA<void>(0x004cf3c0); //builds face index list
    //the game has just set up its character and magic tables, the mods were loaded on the first frame before
    DisaCustomModificationsManager::get()->loadIntoMemory();
}
namespace {
    /// Original function: FUN_00477550, a message window for frames. x and y -1 center it.
    void FUN_00477550_showMessage(int y, int lineCount, const void* color, const void* line1, const void* line2) {
        FP::callFastFarA<void>(0x00477550, -1, y, -1, lineCount, 0x5a, color, line1, line2, 0, 0, 0, 0, 0, 0);
    }

    /// Original function: FUN_004db610, recomputes the stats and applies the level ups of the experience.
    void FUN_004db610_updateStats(DisaPartyCharacterInfo* character, int alliance) {
        FP::callFastFarA<void>(0x004db610, character, alliance);
    }

    /// Runs FUN_004db610 and adds the gained levels to DisaMapUnit::levelsGained.
    void levelUp(DisaMapUnit* unit) {
        const int16_t oldLevel = static_cast<int16_t>(unit->character->level);
        FUN_004db610_updateStats(unit->character, unit->alliance);
        const int16_t newLevel = static_cast<int16_t>(unit->character->level);
        if (oldLevel < newLevel) unit->levelsGained = static_cast<int16_t>(unit->levelsGained + (newLevel - oldLevel));
    }

    /// A slain innocent of the item world: marks its resident in the floor item and shows the message.
    void subdueResident(DisaPartyCharacterInfo* victimCharacter, bool isOldTextStyle, std::array<uint8_t, 0x100>& buffer) {
        uint16_t& residentLevel = FP::getData<uint16_t>(0x00653fa0 + victimCharacter->itemWorldResidentIndex * 4);
        residentLevel = static_cast<uint16_t>(residentLevel % 10000 + 10000);

        const void* text = FP::getData<const void* const*>(aSystemTexts)[0x920 / 4];
        if (!isOldTextStyle) {
            FP::callCdeclFarA<void>(0x004e42c0, buffer.data(), text);
            text = buffer.data();
        }
        FUN_00477550_showMessage(0x3a, 1, &FP::getData<uint8_t>(0x005ad538), text, nullptr);
    }

    /// Puts the item into the first free slot of the bag, then of the warehouse. false when both are full.
    bool storeItem(const PG_DisaEquippedItem& item) {
        const auto tryStore = [&item](unsigned int address, std::size_t count) {
            std::span<PG_DisaEquippedItem> slots(&FP::getData<PG_DisaEquippedItem>(address), count);
            auto freeIt = std::ranges::find(slots, 0, &PG_DisaEquippedItem::id);
            if (freeIt == slots.end()) return false;
            *freeIt = item;
            FP::callStdFastFarA<void>(0x00504600, &item);
            return true;
        };
        return tryStore(0x006541e0, 16) || tryStore(0x00654ae0, 256);
    }

    /// The 100th item general (title 0x86) of the item world gives the item 0x4b7 once, flag 4 of DAT_006194cd.
    void giveItemGeneralReward(bool isOldTextStyle, int messageY, std::array<uint8_t, 0x100>& buffer1,
        std::array<uint8_t, 0x100>& buffer2) {
        uint8_t& rewardFlags = FP::getData<uint8_t>(0x006194cd);
        if ((rewardFlags & 4) != 0 || FP::getData<int32_t>(0x006772bc) < 0x63) return;

        PG_DisaEquippedItem item{};
        FP::callFastFarA<void>(0x004d4270, &item, 0x4b7, 5, 0);
        if (item.id != 0 && storeItem(item)) rewardFlags |= 4;

        const bool isStored = (rewardFlags & 4) != 0;
        const void* const* systemTexts = FP::getData<const void* const*>(aSystemTexts);
        if (isOldTextStyle) {
            if (isStored) FUN_00477550_showMessage(messageY, 1, &FP::getData<uint8_t>(0x005ad538), systemTexts[0x954 / 4], nullptr);
            else FUN_00477550_showMessage(messageY, 2, &FP::getData<uint8_t>(0x005ae3ec), systemTexts[0x860 / 4], systemTexts[0x958 / 4]);
            return;
        }
        if (isStored) {
            FP::callCdeclFarA<void>(0x004e42c0, buffer1.data(), systemTexts[0x954 / 4]);
            FUN_00477550_showMessage(messageY, 1, &FP::getData<uint8_t>(0x005ad538), buffer1.data(), nullptr);
            return;
        }
        FP::callCdeclFarA<void>(0x004e42c0, buffer1.data(), systemTexts[0x860 / 4]);
        FP::callCdeclFarA<void>(0x004e42c0, buffer2.data(), systemTexts[0x958 / 4]);
        FUN_00477550_showMessage(messageY, 2, &FP::getData<uint8_t>(0x005ae3ec), buffer1.data(), buffer2.data());
    }

    /// The kill counters and titles of the item world, mode 3.
    void LAB_004767be_itemWorldKill(DisaMapUnit* attacker, DisaMapUnit* victim) {
        if (victim->alliance != 0) FP::getData<uint32_t>(0x006772b4) += victim->isGeoSymbol == 0 ? 1 : 0;

        const uint32_t textStyle = FP::getData<DisaSettings*>(0x005d7c40)->field_0x30;
        const bool isOldTextStyle = textStyle == 1 || textStyle == 0;
        std::array<uint8_t, 0x100> buffer1{};
        std::array<uint8_t, 0x100> buffer2{};

        int messageCount = 0;
        if (attacker && attacker->alliance == 0 && victim->character->itemWorldResidentIndex >= 0) {
            subdueResident(victim->character, isOldTextStyle, buffer1);
            messageCount = 1;
        }

        switch (static_cast<uint8_t>(victim->itemWorldTitle)) {
        case 0x83:
            ++FP::getData<uint32_t>(0x006772a4);
            break;
        case 0x84:
            ++FP::getData<uint32_t>(0x006772a8);
            break;
        case 0x85:
            ++FP::getData<uint32_t>(0x006772ac);
            FP::getData<uint8_t>(0x0061942b) |= 0x10;
            break;
        case 0x86:
            ++FP::getData<uint32_t>(0x006772ac);
            ++FP::getData<uint32_t>(0x006772b0);
            FP::getData<uint8_t>(0x0061942b) |= 0x10;
            giveItemGeneralReward(isOldTextStyle, messageCount * 0x18 + 0x3a, buffer1, buffer2);
            break;
        default:
            break;
        }
    }

    /// Dark Assembly, mode 4: the killed senator likes the player less and counts the kill.
    void LAB_00476721_senatorKill(DisaMapUnit* victim) {
        auto* senator = static_cast<DisaSenatorEntry*>(victim->senatorInfo);
        if (!senator) return;
        const int roll = static_cast<int>(FP::callStdFastFarA<uint64_t>(0x0046e1a0, 5));
        senator->favor = static_cast<int8_t>(std::max(senator->favor - roll - 1, -99));
        if (senator->killCount < 9999) ++senator->killCount;
    }

    /// The rewards of a kill: counters, HL, mana and experience. Ends at LAB_00476703 like the original.
    void LAB_00476337_rewardKill(DisaMapUnit* attacker, DisaMapUnit* victim, DisaBattleAction* action) {
        const auto incrementCapped = [](uint32_t& counter, uint32_t limit) { counter = std::min(counter + 1, limit); };
        const int8_t gameMode = FP::getData<int8_t>(aGameMode);
        int64_t experienceDivisor = 1;
        if (attacker && attacker->alliance == 0 && victim->alliance == 0) {
            if (gameMode != 5) {
                int32_t& kills = FP::getData<int32_t>(0x0065dafc);
                if (kills < 1000000000) ++kills;
                uint8_t& titleFlags = FP::getData<uint8_t>(0x0061942b);
                if (kills >= 50) titleFlags |= 4; //0x32
                if (kills >= 100) titleFlags |= 8;
                FP::getData<uint8_t>(0x0061942c) |= 1;
                incrementCapped(FP::getData<uint32_t>(0x0065e0ec), 9999);
                incrementCapped(FP::getData<uint32_t>(0x0065e0f0), 9999);
            }
            experienceDivisor = 4;
        }
        DisaPartyCharacterInfo* victimCharacter = victim->character;
        if (victimCharacter->isClone != 0) experienceDivisor = 4;
        victim->removeFramesLeft = 20; //0x14
        victimCharacter->currentHP = 0;
        if (gameMode == 5) return;

        if (victim->alliance != 0) {
            if (!attacker) return;
            if (attacker->character && attacker->alliance == 0) {
                int64_t money = FP::callStdFastFarA<int64_t>(0x0046da60, victimCharacter);
                money = money * ((FP::getData<uint8_t>(aGeoEffectMoney + victim->geoPanelColor * 0x20) + 2) * 50) / 100;
                money = money * (attacker->character->specialistBonus[DisaPartyCharacterInfo::Specialist_BonusHL] + 100) / 100;
                FP::getData<int64_t>(0x00619580) += money;
                incrementCapped(FP::getData<uint32_t>(0x0065e0f4), 1000000);
                incrementCapped(FP::getData<uint32_t>(0x0065e0f8), 1000000);
                FP::getData<uint32_t>(0x0065e114) |= FP::callStdFastFarA<uint32_t>(0x00504ac0, victim);
                FUN_004d63b0_EnemyUnitKilled(victimCharacter);
            }
        }

        if (!attacker || !attacker->character) return;
        DisaPartyCharacterInfo* attackerCharacter = attacker->character;
        if (!attackerCharacter->isDepraved()) {
            const int64_t victimLevel = static_cast<int16_t>(victimCharacter->level);
            const int64_t manaGain = victimLevel * (attackerCharacter->specialistBonus[DisaPartyCharacterInfo::Specialist_BonusMana] + 100) / 100;
            const int64_t mana = std::min<int64_t>(manaGain + attackerCharacter->mana, 9999999);
            attackerCharacter->mana = static_cast<uint32_t>(mana);
        }

        int64_t experience = FP::callStdFastFarA<int64_t>(0x0046d9c0, victimCharacter);
        const int geoExperienceBonus = FP::getData<uint8_t>(aGeoEffectExperience + victim->geoPanelColor * 0x20);
        experience = experience * ((geoExperienceBonus + 2) * 50) / 100 / experienceDivisor;
        if (uint8_t& rewardFlags = FP::getData<uint8_t>(0x006194cd); (rewardFlags & 0x40) != 0) {
            rewardFlags &= 0xbf;
            experience *= 3;
        }

        if (action->helperCount < 1) {
            if (!attackerCharacter->isDepraved()) {
                attackerCharacter->experience += experience * (attackerCharacter->specialistBonus[DisaPartyCharacterInfo::Specialist_BonusEXP] + 100) / 100;
            }
            return;
        }
        //no helper, so split experience between all
        const int64_t share = std::max<int64_t>(experience / (action->helperCount + 1), 1);
        for (int i = 0; i < action->helperCount + 1; ++i) {
            DisaPartyCharacterInfo* helper = DisaMapUnit::get(action->attackers[i])->character;
            if (!helper || helper->isDepraved()) continue;
            helper->experience += share * (helper->specialistBonus[DisaPartyCharacterInfo::Specialist_BonusEXP] + 100) / 100;
        }
    }
}

int __fastcall FUN_00476160_applyHit(DisaMapUnit* attacker, DisaMapUnit* victim, DisaBattleAction* action, int targetIndex, int force) {
    //return FP::callFastFarA<int>(0x00476160, attacker, victim, action, targetIndex, force);
    DisaPartyCharacterInfo* victimCharacter = victim->character;
    if (!victimCharacter) return 0;
    const int32_t oldHp = static_cast<int32_t>(victimCharacter->currentHP);
    if (oldHp <= 0) return 0;

    const int32_t amount = action->amount[targetIndex];
    const bool isInvincible = FP::getData<uint8_t>(aGeoEffectInvincible + victim->geoPanelColor * 0x20) != 0;
    if (!isInvincible || force != 0 || amount < 0) {
        victimCharacter->currentHP = static_cast<uint32_t>(oldHp) - static_cast<uint32_t>(amount);
    }

    //an Invincible panel blocks new ailments (the first 6) and stat losses (the rest)
    const std::array<int8_t, 0x10>& changes = action->statusChanges[targetIndex];
    std::span<int8_t, 12> statuses = victimCharacter->getStatusBytes();
    for (int i = 0; i < 12; ++i) {
        if (isInvincible && (i < 6 ? changes[i] > 0 : changes[i] < 0)) continue;
        const int value = changes[i] + statuses[i];
        statuses[i] = static_cast<int8_t>(std::clamp(value, i < 6 ? 0 : -50, 100));
    }

    const int8_t gameMode = FP::getData<int8_t>(aGameMode);
    if (gameMode == 4 && victim->alliance == 2 && victim->modelType == 0) {
        victim->alliance = 1;
        victim->aiMode = 2;
        victim->isSenator = false;
        if (static_cast<int32_t>(victimCharacter->currentHP) <= 0) victimCharacter->currentHP = 0;
        FP::callStdFastFarA<void>(0x0046b170, victim, 0, static_cast<int32_t>(victimCharacter->currentHP), 0);
    }

    int hasDied = 0;
    if (static_cast<int32_t>(victimCharacter->currentHP) <= 0) {
        hasDied = 1;
        LAB_00476337_rewardKill(attacker, victim, action);

        switch (FP::getData<int8_t>(aGameMode)) {
        case 1:
            if (DisaDungeon& dungeon = FP::getData<DisaDungeon>(0x00653a98); victim->alliance == 1 && dungeon.sx2 < 65000) {
                ++dungeon.sx2;
            }
            break;
        case 3:
            LAB_004767be_itemWorldKill(attacker, victim);
            break;
        case 4:
            LAB_00476721_senatorKill(victim);
            break;
        default:
            break;
        }

        FP::callStdFastFarA<uint32_t>(0x00475ab0, static_cast<int>(victim->index));
        FP::callFarA<void>(0x004d2960);
        for (DisaMapUnit& unit : std::ranges::subrange(DisaMapUnit::begin(), DisaMapUnit::end())) {
            FP::callStdFastFarA<int>(0x004da100, &unit);
        }
    }

    //BEGIN custom code
    //a heal gives the caster experience while a mod has a "healExp" block, only for HP the target really got back
    if (const auto& healExp = DisaCustomModificationsManager::get()->getHealExp();
        healExp && amount < 0 && attacker && attacker->character && !attacker->character->isDepraved()) {
        const int32_t maxHp = static_cast<int32_t>(victimCharacter->activeStats.hp);
        const int32_t healed = std::min(static_cast<int32_t>(victimCharacter->currentHP), maxHp) - oldHp;
        if (healed > 0) {
            DisaPartyCharacterInfo* caster = attacker->character;
            //the restored HP turn into experience, baseExp per 100 HP
            double experience = healed * (static_cast<double>(healExp->baseExp) / 100.0) * healExp->scale;
            //a bonus that rises with the caster's level and saturates at levelBonus, only while both values are set
            if (healExp->levelBonus && healExp->levelBonusSoftness) {
                const auto saturate = [](double x, double maxValue, double softness) {
                    const double t = x / softness;
                    return maxValue * t / (1.0 + std::abs(t));
                };
                const int level = static_cast<int16_t>(caster->level);
                experience *= 1.0 + saturate(level, *healExp->levelBonus, *healExp->levelBonusSoftness);
            }
            const int64_t bonus = caster->specialistBonus[DisaPartyCharacterInfo::Specialist_BonusEXP] + 100;
            caster->experience += static_cast<int64_t>(experience) * bonus / 100;
        }
    }
    //END custom code

    //reached with and without a kill, heals included
    if (attacker && attacker->character) {
        if (action->helperCount < 1) levelUp(attacker);
        else {
            for (int i = 0; i < action->helperCount + 1; ++i) {
                DisaMapUnit* helper = DisaMapUnit::get(action->attackers[i]);
                if (helper->character) levelUp(helper);
            }
        }
    }

    victimCharacter = victim->character;
    if (!victimCharacter) return hasDied;
    if (static_cast<int32_t>(victimCharacter->currentHP) > static_cast<int32_t>(victimCharacter->activeStats.hp)) {
        victimCharacter->currentHP = victimCharacter->activeStats.hp;
    }
    if (action->amount[targetIndex] != 0) {
        victim->hpBarMax = static_cast<int32_t>(victimCharacter->activeStats.hp);
        victim->hpBarFrom = static_cast<int32_t>(victimCharacter->currentHP);
        victim->hpBarTo = oldHp;
        victim->hpBarFrame = 0;
        victim->hpBarFrames = 60; //0x3c
        victim->hpBarColor = victim->alliance;
    }
    FUN_004db610_updateStats(victimCharacter, victim->alliance);
    return hasDied;
}

__declspec(naked) int FUN_00476160_applyHit_NoneStd(DisaBattleAction* action, int targetIndex, int force) {
    //attacker and victim stay in ECX and EDX, the stack arguments are pushed again for the fastcall to pop
    __asm {
        push [esp + 12]
        push [esp + 12]
        push [esp + 12]
        call FUN_00476160_applyHit
        ret
    }
}
