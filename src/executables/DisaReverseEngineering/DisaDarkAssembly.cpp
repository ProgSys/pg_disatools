#include "DisaDarkAssembly.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <sstream>
#include "FunctionPatcher.h"
#include <Util/Debug/PG_DebugOut.h>
#include <Disa/fileformats/PG_ShiftJisEncoder.h>
#include <Disa/utils/PG_DisaDataRemap.h>
#include <Disa/modifications/PG_DisaModCharactersModel.h>
#include <DisaCharacterFunctions.h>
#include <DisaDataFunctions.h>
#include <DisaMapFunctions.h>
#include <Managers/DisaCustomModificationsManager.h>

static PG_DisaDataRemap<DisaWish, FP, 0x0066400c, 0x00664010> gDisaWishRemap;

std::string DisaWish::getName() const {
    return shiftJisToString(toShiftJisString(name));
}

std::string DisaWish::getDescription() const {
    return shiftJisToString(toShiftJisString(description));
}

unsigned int DisaWish::getEffectiveCost() const {
    switch (id) {
    case 1: return FP::getData<int8_t>(0x0065db3c) * 20 + 10; //shop rank
    case 2:
    case 4: return 10;
    case 3: return (FP::getData<int8_t>(0x0065db3d) + 2) * 50; //enemy level
    default: return manaCost;
    }
}

bool DisaWish::isKnownId() const {
    return (id >= 1 && id <= 7) || id == 20 || id == 21 || (id >= 50 && id <= 60) || (id >= 101 && id <= 105);
}

std::string DisaWish::toString() const {
    std::stringstream stream;
    stream << "id " << static_cast<int>(id) << ", cost " << manaCost;
    if (const unsigned int cost = getEffectiveCost(); cost != manaCost) stream << " (now " << cost << ")";
    stream << ", rank " << static_cast<int>(requiredRank) << ", disposition " << static_cast<int>(disposition);
    if (unknown0x04 != 0) stream << ", unknown0x04 " << static_cast<int>(unknown0x04);
    stream << ": \"" << getName() << "\" - " << getDescription();
    return stream.str();
}

unsigned int DisaWish::getSize() {
    return FP::getData<uint32_t>(0x00664010);
}

DisaWish& DisaWish::getEntry(unsigned int index) {
    return begin()[index];
}

DisaWish* DisaWish::begin() {
    return FP::getData<DisaWish*>(0x0066400c);
}

DisaWish* DisaWish::end() {
    return begin() + getSize();
}

std::expected<void, std::string> DisaWish::checkFile(std::span<const char> file) {
    constexpr size_t headerSize = sizeof(uint32_t) * 2;
    if (file.size() < headerSize) return std::unexpected("File is too small for the header (" + std::to_string(file.size()) + " bytes)!");

    uint32_t count = 0;
    std::memcpy(&count, file.data(), sizeof(count));
    if (count == 0) return std::unexpected("File has no entries!");
    if (count > maxEntries) {
        return std::unexpected("File has " + std::to_string(count) + " entries, but the game can only list " + std::to_string(maxEntries) + "!");
    }

    const size_t expectedSize = headerSize + count * sizeof(DisaWish);
    if (file.size() < expectedSize) {
        return std::unexpected("File has " + std::to_string(count) + " entries and needs at least " + std::to_string(expectedSize)
            + " bytes, but has only " + std::to_string(file.size()) + "!");
    }

    const auto* rows = reinterpret_cast<const DisaWish*>(file.data() + headerSize);
    for (const DisaWish& row : std::span(rows, count)) {
        const auto index = std::to_string(&row - rows);
        if (!std::ranges::contains(row.name, '\0')) return std::unexpected("Name of entry " + index + " is not zero terminated!");
        if (!std::ranges::contains(row.description, '\0')) return std::unexpected("Description of entry " + index + " is not zero terminated!");
    }
    return {};
}

bool DisaWish::overrideFromFile(std::span<const char> file, const std::string& sourceName) {
    if (auto result = checkFile(file); !result) {
        OUT_ERROR("Invalid " << fileName << " \"" << sourceName << "\"! " << result.error() << " The original is kept.");
        return false;
    }

    uint32_t count = 0;
    std::memcpy(&count, file.data(), sizeof(count));
    std::vector<DisaWish> entries(count);
    std::memcpy(entries.data(), file.data() + sizeof(uint32_t) * 2, count * sizeof(DisaWish));


    gDisaWishRemap.performSteal();
    gDisaWishRemap.replaceAll(std::move(entries));
    OUT_INFO("Loaded " << fileName << " \"" << sourceName << "\" with " << count << " entries.");
    return true;
}

std::string DisaWish::globalToString() {
    std::stringstream stream;
    stream << " == Dark Assembly wishes with " << getSize() << " entries == \n";
    for (unsigned int i = 0; i < getSize(); ++i) {
        stream << " - [" << i << "] " << getEntry(i).toString() << "\n";
    }
    return stream.str();
}

static std::string toCsvField(const std::string& str) {
    if (str.find_first_of(";\"\n") == std::string::npos) return str;
    std::string quoted = "\"";
    for (char c : str) {
        if (c == '"') quoted.push_back('"');
        quoted.push_back(c);
    }
    quoted.push_back('"');
    return quoted;
}

std::string DisaWish::globalToCsv() {
    std::stringstream stream;
    stream << "index;id;manaCost;effectiveCost;requiredRank;desposition;title;description\n";
    for (unsigned int i = 0; i < getSize(); ++i) {
        const DisaWish& entry = getEntry(i);
        stream << i << ';' << static_cast<int>(entry.id) << ';' << entry.manaCost << ';' << entry.getEffectiveCost() << ';'
            << static_cast<int>(entry.requiredRank) << ';' << static_cast<int>(entry.disposition) << ';'
            << toCsvField(entry.getName()) << ';' << toCsvField(entry.getDescription()) << '\n';
    }
    return stream.str();
}

namespace {
    int64_t FUN_00523f900_floatToInt64Truncated(float param_1) {
        if (FP::getData<unsigned int>(0x005b3160) != 0) {
            // Fast path: uses truncating float-to-int conversion
            return static_cast<int64_t>(static_cast<int32_t>(param_1));
        }

        // Slow path: emulate truncating behavior carefully
        double fval = static_cast<double>(param_1);

        // Convert to int64 using rounding (based on FPU)
        int64_t rounded = static_cast<int64_t>(std::nearbyint(fval));
        double back = static_cast<double>(rounded);

        // Check if original float was not a perfect integer
        if (rounded != 0) {
            double diff = back - fval;

            if (diff == 0.0)  return rounded;

            if (fval < 0.0) {
                // Correct rounding toward zero for negatives
                if (rounded > std::numeric_limits<int64_t>::min())
                    rounded += 1;
            }
            else {
                // Correct rounding toward zero for positives
                if (rounded > std::numeric_limits<int64_t>::min())
                    rounded -= 1;
            }

        }

        return rounded;
    }

    inline int positiveMod(int a, int mod) {
        if (mod <= 0) return 0;
        a %= mod;
        if (a < 0) a += mod;
        return a;
    }
}

void __fastcall FUN_004d63b0_EnemyUnitKilled(DisaPartyCharacterInfo* character) {
    auto characterId = character->characterId;
    //BEGIN custom
    if (PG_DisaIdentifier::isCustomId(characterId)) {
        DisaCustomModificationsManager::get()->recordEnemyKilled(character);
        return;
    }
    //END custom
    if (((2210 < characterId && characterId < 2215) || (characterId - 2000 < 200)) && characterId != 2140) {
        int asseblyIndex = FP::callFastFarA<int>(0x004d6250, characterId);
        if (asseblyIndex < 0) return;
        auto& assemblyUnitInfos = FP::getData<std::array<DisaAssemblyUnitInfo, 288>>(aAssemblyUnitInfos);
        auto& item = assemblyUnitInfos[asseblyIndex];
        if (item.killCount != std::numeric_limits<unsigned short>::max()) {
            ++item.killCount;
        }
        item.killCountLevelSum = std::min(item.killCountLevelSum + character->level, DisaCustomModificationsManager::maxKillLevelSum);
    }
}

void FUN_0048cd40_BuildAssemblyUnitInfosLookup() {
    unsigned short& assemblyUnitInfosLookupSize = FP::getData<unsigned short>(aAssemblyUnitInfosLookupSize);
    assemblyUnitInfosLookupSize = 0;
    const auto& assemblyUnitInfos = FP::getData<std::array<DisaAssemblyUnitInfo, 288>>(aAssemblyUnitInfos);
    auto& assemblyUnitInfosLookup = FP::getData<std::array<unsigned short, 288>>(aAssemblyUnitInfosLookup);

    //build lookup table for every set character
    for (unsigned short i = 0; i < assemblyUnitInfos.size(); ++i) {
        if (assemblyUnitInfos[i].characterId == 0) continue;
        assemblyUnitInfosLookup[assemblyUnitInfosLookupSize++] = i;
    }
}

struct DisaAssemblyInfo {
    const int& unitCount;
    const unsigned short* unitVarianceCount;
    const DisaAssemblyUnitInfo* assemblyUnitInfos; //288
    const unsigned short* assemblyUnitInfosLookup;


    static inline bool isCustomDisplay = false;
    static inline int customUnitCount = 0;
    static inline std::vector<unsigned short> customUnitVarianceCount; //how many units are in one column
    static inline std::vector<DisaAssemblyUnitInfo> customAssemblyUnitInfos;
    static inline std::vector<unsigned short> customAssemblyUnitInfosLookup;
    static inline std::vector<unsigned int> customAssemblyLookUp; 

    static void buildCustom() {
        DisaCustomModificationsManager& manager = *DisaCustomModificationsManager::get();

        if (!manager.isUpdatedNeededForAssemblyHistory()) return;

        std::map<std::string, std::vector<DisaAssemblyUnitInfo>> groups; //id monster
        DisaAssemblyUnitInfo unitInfo;
        const PG_DisaModCharactersModel& charactersModel = *manager.getCharactersModel();
        for (unsigned int characterIndex : charactersModel.getIndicesInOrder(manager.getModifications())) {
            const auto& modChar = charactersModel.getCharacters()[characterIndex];
            if (!modChar.identifier) continue;

            //stated as game thinks every* ID over 1999 is a monster thus having special mana cost scaling 
            unitInfo.killCount = 30;
            unitInfo.characterId = modChar.charData.characterId;
            unitInfo.killCountLevelSum = 0;

            switch (modChar.recruitmentType) {
            case PG_DisaModCharactersModel::CharacterInfo::RecruitmentType_None: continue;
            case PG_DisaModCharactersModel::CharacterInfo::RecruitmentType_Defeated : {
                if (auto findIt = manager.getAssemblyHistory().find(modChar.identifier); 
                    findIt != manager.getAssemblyHistory().end()) {
                    unitInfo.killCountLevelSum = findIt->second.killCountLevelSum;
                    if(findIt->second.killCount > 0) break;
                }
                continue;
            }
            case PG_DisaModCharactersModel::CharacterInfo::RecruitmentType_Monster: {
                if (auto findIt = manager.getAssemblyHistory().find(modChar.identifier);
                    findIt != manager.getAssemblyHistory().end() && findIt->second.killCount > 0) {
                    unitInfo.killCount = findIt->second.killCount; //used to scale mana cost
                    unitInfo.killCountLevelSum = findIt->second.killCountLevelSum;
                    break;
                }
                continue;
            }
            default: break;
            }

            if (modChar.recruitGroupName.empty()) {
                groups[modChar.recruitGroupName].emplace_back(unitInfo);
            }
            else {
                groups[modChar.modInfo->namespaceMod + modChar.recruitGroupName].emplace_back(unitInfo);
            }
        }

        customUnitVarianceCount.clear();
        customAssemblyLookUp.clear();
        customAssemblyUnitInfosLookup.clear();
        customAssemblyUnitInfos.clear();
        customUnitCount = 0;

        //add all untis that belong to a group
        for (const auto& [name, infos] : groups) {
            if (name.empty()) continue;

            customUnitVarianceCount.push_back(infos.size());
            customAssemblyLookUp.push_back(customAssemblyUnitInfos.size());
            for (auto info : infos) {
                customAssemblyUnitInfosLookup.push_back(customAssemblyUnitInfos.size());
                customAssemblyUnitInfos.emplace_back(info);
            }
            ++customUnitCount;
        }

        //add all units that have no group
        if (auto it = groups.find(std::string()); it != groups.end()) {
            for (auto info : it->second) {
                customUnitVarianceCount.push_back(1);
                customAssemblyLookUp.push_back(customAssemblyUnitInfos.size());
                customAssemblyUnitInfosLookup.push_back(customAssemblyUnitInfos.size());
                customAssemblyUnitInfos.emplace_back(info);
                ++customUnitCount;
            }
        }

    }


    static DisaAssemblyInfo getFromDisa() {
        return { .unitCount = FP::getData<int>(0x0088bd54),
                .unitVarianceCount = &FP::getData<std::array<unsigned short, 64>>(0x0088c060).front(),
                .assemblyUnitInfos = &FP::getData<std::array<DisaAssemblyUnitInfo, 288>>(aAssemblyUnitInfos).front(),
                .assemblyUnitInfosLookup = &FP::getData<std::array<unsigned short, 288>>(aAssemblyUnitInfosLookup).front()
        };
    }

    static DisaAssemblyInfo getFromCustom() {
        return { .unitCount = customUnitCount,
                .unitVarianceCount = customUnitVarianceCount.data(),
                .assemblyUnitInfos = customAssemblyUnitInfos.data(),
                .assemblyUnitInfosLookup = customAssemblyUnitInfosLookup.data(),
        };
    }

    static DisaAssemblyInfo get() {
        return isCustomDisplay ? getFromCustom() : getFromDisa();
    }

    static unsigned short getLookUpIndex(unsigned short unitIndex, unsigned short unitVarianceIndex) {
        if (isCustomDisplay) {
            return customAssemblyLookUp[unitIndex] + unitVarianceIndex;
        }
        return (&FP::getData<unsigned short>(0x0088bd60))[unitVarianceIndex + unitIndex * 6];
    }
};

void FUN_0048dfd0_ProccessAssemblyMenu() {
    //FP::callFarA<void>(0x0048dfd0);//render status screen
    //return;

    char* pcVar1;
    char cVar2;
    int iVar6;
    int iVar7;
    char* pcVar8;
    unsigned int uVar10;
    int iVar11;
    int local_44;


    DisaKeyStates& keyStates = FP::getData<DisaKeyStates>(0x00778d98);
    int& unitIndex = FP::getData<int>(0x0088adbc);
    int& unitVarianceIndex = FP::getData<int>(0x0088adc4);
    DisaTransform transform;
    DisaCameraInfo& cameraInfo = FP::getData<DisaCameraInfo>(0x00703280);
    const DisaSettings* settings = FP::getData<DisaSettings*>(0x005d7c40);
    auto& creationCharacter = FP::getData<DisaPartyCharacterInfo>(0x0088ae40); //target data of the new char

    DisaAssemblyInfo::buildCustom();
    const auto& [unitCount, unitVarianceCount, assemblyUnitInfos, assemblyUnitInfosLookup] = DisaAssemblyInfo::get();
    unitIndex = std::min(unitIndex, unitCount - 1);

    int& movement = FP::getData<int>(0x0088adc0); //on pressing W or S, is negative when going back
    if (movement == 0) {
        int btnState = FP::getData<int>(0x00778d64);
        short joystickState = FP::getData<short>(0x00778d62); //maybe
        if ((btnState & 0x10) || joystickState < -0x46) {
            movement = 4;
        }

        if ((btnState & 0x40) || !(joystickState < 0x47)) {
            movement = -4;
        }

        //on first transition pause before continuing to next unit
        //this prevents a "unit skip" if player holds the button longer then 4 frames
        int& pauseCounter = FP::getData<int>(0x0088c630);
        constexpr int pauseTicks = 19;
        if (movement == 0) {
            pauseCounter = 0;
        }
        else {
            ++pauseCounter;
            if ((pauseCounter == 1) || (pauseCounter > pauseTicks)) {
                FP::callFastFarA<void>(fPlaySound, 3, FP::getData<int>(0x00677274), 0, 0, 0);
                pauseCounter = std::min(pauseCounter, pauseTicks); //I guess they are afraid that player holds the button longer then INT_MAX :P
            }
            else {
                movement = 0; //pause transision
            }
        }

    }
    else if (movement < 0) {
        ++movement;
        if (movement % 4 == 0) {
            --unitIndex;
            if (unitIndex < 0) {
                unitIndex = unitCount - 1; //loop around
            }
        }
    }
    else if (movement > 0) {
        --movement;
        if (movement % 4 == 0) {
            ++unitIndex;
            if (unitIndex >= unitCount) {
                unitIndex = 0; // loop around
            }
        }
    }

    if (keyStates.isKeyPressed(DisaKeyStates::Left) && unitVarianceIndex > 0) {
        --unitVarianceIndex;
        FP::callFastFarA<void>(fPlaySound, 3, FP::getData<int>(0x00677274), 0, 0, 0);
    }
    else if (keyStates.isKeyPressed(DisaKeyStates::Right) && unitVarianceIndex < static_cast<int>(unitVarianceCount[unitIndex])) {
        ++unitVarianceIndex;
        FP::callFastFarA<void>(fPlaySound, 3, FP::getData<int>(0x00677274), 0, 0, 0);
    }
    unitVarianceIndex = glm::clamp(unitVarianceIndex, 0, static_cast<int>(unitVarianceCount[unitIndex]) - 1);
    iVar11 = unitVarianceIndex;

    unsigned int selectedUnitLookupIndex = DisaAssemblyInfo::getLookUpIndex(unitIndex, unitVarianceIndex);
    const DisaAssemblyUnitInfo& selectedUnitInfo = assemblyUnitInfos[assemblyUnitInfosLookup[selectedUnitLookupIndex]];

    FP::callFastFarA<void>(0x004dafc0, &creationCharacter, selectedUnitInfo.characterId, 1, 0, 0); //load char info

    cameraInfo.move(glm::vec3(unitVarianceIndex * 21.f, 0.f, 0.f), 5.f);

    int counter = 0;
    float xOffset = -75.f;
    constexpr int unitRows = 5; //5
    constexpr int unitRowOffset = 3; //3
    for (int unitOffsetIndex = 0; unitOffsetIndex <= unitRows; ++unitOffsetIndex) {

        int currentUnitIndex = unitIndex + unitOffsetIndex - unitRowOffset;
        currentUnitIndex %= unitCount;
        if (currentUnitIndex < 0) currentUnitIndex += unitCount; //loop around

        unsigned short unitLookupIndex = DisaAssemblyInfo::getLookUpIndex(currentUnitIndex, 0);
        for (int variantIndex = 0; variantIndex < unitVarianceCount[currentUnitIndex]; ++variantIndex) {
            unsigned int unitLookUpSpriteIdIndex = assemblyUnitInfosLookup[unitLookupIndex]; //lookup table for unit index
            unsigned int characterId = assemblyUnitInfos[unitLookUpSpriteIdIndex].characterId;
            unsigned int* unitMemory = (unsigned int*)(&FP::getData<unsigned char>(0x00738718) + counter * 0x10b);
            FP::callThisFarA<void>(0x0046b1e0, unitMemory + -2, characterId); //load unit into memory

            //retrives some unknown data
            unsigned int spriteId = *(short*)(unitMemory + 0x8a);
            unsigned int someMemory = (unsigned int)FUN_004de880_getSpriteData(spriteId);
            unitMemory[-2] = someMemory;
            if (someMemory != 0) {
                unsigned int someSize = *(short*)(someMemory + 4);
                uVar10 = someSize;
                short* someValue = (short*)(*(int*)(someMemory + 0x1c) + 2);
                int foundIndex = 0;
                for (; foundIndex < someSize; ++foundIndex) {
                    if (*someValue == 1) goto LAB_FoundValue; //found
                    someValue += 2;
                }
                foundIndex = 0;//not found
            LAB_FoundValue:
                unsigned int someAddress = *(int*)(someMemory + 0x2c) + *(short*)(*(int*)(someMemory + 0x1c) + foundIndex * 4) * 8;
                unitMemory[-1] = someAddress;
                unitMemory[1] = 1;
                unitMemory[2] = unitLookUpSpriteIdIndex;
                unitMemory[3] = 0;
            }


            unitMemory[0x54] = 0;
            unitMemory[0x6b] = 0;
            *(unsigned char*)((int)unitMemory + 0x261) = 0;
            *(unsigned short*)((int)unitMemory + 0x236) = 0xffa6;
            *(unsigned short*)((int)unitMemory + 0x232) = 0xffa6;


            float animatedXOffset = 0.f;
            //use movement value to create a transition scroll animation between units
            const int absMovement = abs(movement / 5) + 1;
            if (movement > 0) {
                animatedXOffset = static_cast<float>((movement + absMovement * -5) * 5);
            }
            else if (movement < 0) {
                animatedXOffset = static_cast<float>((movement + absMovement * 5) * 5);
            }
            animatedXOffset += xOffset;

            ((float*)unitMemory)[0x55] = animatedXOffset; //x
            ((float*)unitMemory)[0x53] = float(variantIndex) * 21.f; //z
            unitMemory[0x70] = 0xff00ff; //color
            unitMemory[0x6f] = 0xff00ff; //color
            if (*unitMemory != 0) { //Custom memory check
                FP::callStdFastFarA<int, unsigned int*, unsigned int&>(0x0046c830, unitMemory - 2, uVar10, &cameraInfo, 0); //setup sprite?
                FP::callStdFastFarA<void>(0x0046cf80, unitMemory - 2, uVar10, &cameraInfo, 0, 0, '\0', 41000, '\0'); //render sprite
            }

            ++unitLookupIndex;
            ++counter;
        }

        xOffset += 25.f;
    }



    { //render ground cicle
        transform.position.x = (float)(unitVarianceIndex * 21);
        unsigned int& anim = FP::getData<unsigned int>(0x0088c0e0);
        FP::callThisFarA<void>(fRender3DObject, &FP::getData<unsigned int>(0x007492f8), (float)anim, &cameraInfo, &transform, (float*)0x0, (float*)0x0, 0, 0, 0);
        ++anim;
        if (anim >= FP::getData<unsigned int>(0x00749330)) anim = 0;
    }

    { //render selection prisim
        transform.position.x -= 1.0;
        transform.position.y = -17.0;
        transform.position.z = -3.0;
        unsigned int& anim = FP::getData<unsigned int>(0x0088bd58);
        FP::callThisFarA<void>(fRender3DObject, &FP::getData<unsigned int>(0x007493e0), (float)anim, &cameraInfo, &transform, (float*)0x0, (float*)0x0, 45000.f, 0x50, 0);
        ++anim;
        if (anim >= FP::getData<unsigned int>(0x00749418)) anim = 0;
    }

    { //find full character info to display them
        DisaDataCharacterInfo* characterInfo = nullptr;
        const unsigned int characterInfoSize = FP::getData<unsigned int>(0x00663ff8);
        auto* beginIt = FP::getData<DisaDataCharacterInfo*>(0x005d9cdc);
        auto characterInfos = std::ranges::subrange(beginIt, beginIt + characterInfoSize);
        if (auto findIt = std::ranges::find(characterInfos, selectedUnitInfo.characterId, &DisaDataCharacterInfo::characterId); findIt != characterInfos.end()) {
            characterInfo = findIt;
        }
        //render all on top stats and character infos
        FP::callFastFarA<void>(0x0048dba0, characterInfo, &selectedUnitInfo);
    }

    //BEGIN custom code
    //render menu item to switch to modded characters
    if (DisaAssemblyInfo::customUnitCount > 0) {
        auto customCharsStr = DisaAssemblyInfo::isCustomDisplay ? stringToShiftJis("Default Characters") : stringToShiftJis("Modded Characters");
        bool isHover = false;
        const bool isSelected = processSingleLineTextBox(settings, glm::ivec2(32, 164), customCharsStr, isHover, DisaSettings::GeoEffectVisibility, 141);
        renderSingleLineTextBox(settings, glm::ivec2(32, 164), customCharsStr, isHover, DisaSettings::GeoEffectVisibility, 141);
        if (isSelected) {
            FP::callFastFarA<void>(fPlaySound, 1, FP::getData<int>(0x00677274), 0, 0, 0);
            static int prevUnitIndex = 0;
            static int prevtVarianceIndex = 0;
            std::swap(unitIndex, prevUnitIndex);
            std::swap(unitVarianceIndex, prevtVarianceIndex);

            DisaAssemblyInfo::isCustomDisplay = !DisaAssemblyInfo::isCustomDisplay;
            return;
        }
    }
    //END custom code

    bool isMouseInsideRootTile = false;

    if (settings->isMouseActive) {
        transform.clear();
        glm::vec3 hoverWorldPos = glm::vec3(0.f);
        FUN_004d1070_screenToWorld(&hoverWorldPos, FP::getData<int>(0x00701c80), FP::getData<int>(0x00701c84), 0.f, true);

        /* ORIGINAL
        //wtf is this code bro. Its the most ugliest thing I have ever seen :(
        const float maxDepth = unitVarianceIndex * 21;
        const bool isInXRange = (maxDepth - 10.5f < hoverWorldPos.x) && (hoverWorldPos.x < maxDepth + 10.f);
        const bool isInZRange = (-5.f < hoverWorldPos.z) && (hoverWorldPos.z < 15.f);
        const bool isMouseClicked = FP::callFastFarA<bool>(fIsLeftMouseBtnClicked, false);
        isMouseInsideRootTile = isInXRange && isInZRange;
        if (isMouseClicked && !isMouseInsideRootTile) {

            int xGridIndex = FUN_00523f900_floatToInt64Truncated(hoverWorldPos.x / 21.f); //variance

            if (xGridIndex >= 0 && xGridIndex < unitVarianceCount[unitIndex]) {

                int zInt = FUN_00523f900_floatToInt64Truncated(hoverWorldPos.z); //unit row
                if (zInt < 0) zInt -= 10;
                movement = (zInt / 21) * 4;
                unitVarianceIndex = xGridIndex;
                FP::callFastFarA<void>(fPlaySound, 3, FP::getData<int>(0x00677274), 0, 0, 0);
            }
        }
        */

        //BEGIN custom code
        glm::vec3 clickAtWorld = glm::vec3(0.f);
        FUN_004d1070_screenToWorld(&clickAtWorld, FP::getData<int>(0x00701c80), FP::getData<int>(0x00701c84), 0.f, true);

        constexpr float tileSize = 21.f;
        glm::ivec2 hoverTile = glm::floor((glm::vec2(clickAtWorld.x, clickAtWorld.z) + glm::vec2(tileSize / 2.f, 0.f)) / tileSize);
        //find the minimal unit variance from current and target. Yes, you need to do two clicks to move from a lower to higher variance size, 
        //as scroll animation would need to be rewritten too, too bad :(
        const int minUnitVarianceCount = std::min<int>(unitVarianceCount[unitIndex] - 1, unitVarianceCount[positiveMod(unitIndex + hoverTile.y, unitCount - 1)]);
        hoverTile.x = glm::clamp<int>(hoverTile.x, 0, minUnitVarianceCount);

        isMouseInsideRootTile = hoverTile.x == unitVarianceIndex && hoverTile.y == 0; //is used later too
        if (!isMouseInsideRootTile) {
            //player hovers a diffrent unit then selected
            if (FP::callFastFarA<bool>(fIsLeftMouseBtnClicked, false)) {
                //player selected a unit
                FP::callFastFarA<void>(fPlaySound, 3, FP::getData<int>(0x00677274), 0, 0, 0);
                unitVarianceIndex = hoverTile.x;
                movement = hoverTile.y * 4;
            }

            //render hover indicator
            unsigned int& anim = FP::getData<unsigned int>(0x0088c0e0);
            transform.position.x = hoverTile.x * tileSize;
            transform.position.z = hoverTile.y * (tileSize + 3.f);
            transform.scale = glm::vec4(glm::vec3(0.7f), 1.f);
            FP::callThisFarA<void>(fRender3DObject, &FP::getData<unsigned int>(0x007492f8), (float)anim, &cameraInfo, &transform, (float*)nullptr, (float*)nullptr, 0x0, 0x0, 0x0);
            transform.position.z = 0.f;
            transform.scale = glm::vec4(glm::vec3(1.0f), 1.f);
        }

        //END custom code
    }

    auto* assemblyParentUnit = FP::getData<DisaPartyCharacterInfo*>(0x0088ae34); //the unit who creates the new character
    if (keyStates.isKeyPressed(DisaKeyStates::Select) || (isMouseInsideRootTile && FP::callFastFarA<bool>(fIsLeftMouseBtnClicked, false))) {
        keyStates.clear();

        if (assemblyParentUnit->mana == 0) {
            FP::callFastFarA<void>(fPlaySound, 4, FP::getData<int>(0x00677274), 0, 0, 0);
        }
        else {
            FP::callFastFarA<void>(fPlaySound, 1, FP::getData<int>(0x00677274), 0, 0, 0);

            FP::getData<const DisaAssemblyUnitInfo*>(0x0088b4f8) = &selectedUnitInfo;
            FP::callFastFarA<void>(0x004dafc0, &creationCharacter, selectedUnitInfo.characterId, 1, 0, 0);//load char info

            //BEGIN custom code
            if (PG_DisaIdentifier::isCustomId(selectedUnitInfo.characterId)) {
                const PG_DisaIdentifier identifier = DisaCustomModificationsManager::get()->getCharactersModel()->getCharacterIdentifier(selectedUnitInfo.characterId);
                auto displayInfo = DisaCustomModificationsManager::get()->getDisplayInfo(identifier);
                creationCharacter.setPortraitFromFaceId(displayInfo.faceId);
            }
            //END custom code

            FP::getData<unsigned int>(0x0088add8) = 0;
            FP::getData<unsigned int>(0x0088ada4) = 10;

            int strType = assemblyParentUnit->hasCustomName == 0 ? settings->field_0x30 : assemblyParentUnit->nameTextStyle;

            if (*(char*)(FP::getData<unsigned int>(0x0088c624) + 2) == '8') {
                //code block used for debugging?
                //this will create the same unit as assemblyParentUnit
                //also why is the if statment different then the bottom one !?
                if (strType != settings->field_0x30 || strType == 0 || strType == 1) {
                    std::strcpy(creationCharacter.charName.data(), assemblyParentUnit->charName.data());
                    std::strcpy(&FP::getData<char>(0x0088b500), assemblyParentUnit->charName.data());
                    std::strcpy(&FP::getData<char>(0x0088b540), assemblyParentUnit->charName.data());
                    FP::getData<unsigned int>(0x0088adb8) = std::strlen(&FP::getData<char>(0x0088b500)) / 2;
                }
                else {
                    FUN_004e3530_shiftJisCpy(creationCharacter.charName.data(), assemblyParentUnit->charName.data());
                    FUN_004e3530_shiftJisCpy(&FP::getData<char>(0x0088b500), assemblyParentUnit->charName.data());
                    FUN_004e3530_shiftJisCpy(&FP::getData<char>(0x0088b540), assemblyParentUnit->charName.data());
                    FP::getData<unsigned int>(0x0088adb8) = FUN_004e37b0_shiftJisLen(&FP::getData<unsigned short>(0x0088b500)) / 2;
                }

                creationCharacter.nameTextStyle = strType;
                creationCharacter.rosterIndex = assemblyParentUnit->rosterIndex;
                creationCharacter.mentorIndex = assemblyParentUnit->mentorIndex;
                creationCharacter.transmigrationCount = assemblyParentUnit->transmigrationCount;
                creationCharacter.totalLevel = assemblyParentUnit->totalLevel;

            }
            else {
                //copy default randome name
                if (strType == 0 || strType == 1) {
                    std::strcpy(&FP::getData<char>(0x0088b540), creationCharacter.charName.data());
                }
                else {
                    FUN_004e3530_shiftJisCpy(&FP::getData<char>(0x0088b540), creationCharacter.charName.data());
                }
                creationCharacter.nameTextStyle = settings->field_0x30;
                creationCharacter.mentorIndex = (int8_t)FP::getData<unsigned int>(0x0088ae18);
                //next function will be FUN_0048ebb0
            }
        }
    }

    if (keyStates.isKeyPressed(DisaKeyStates::Cancel) || FP::callFastFarA<bool>(fIsExitPressed, 0)) {
        keyStates.clear();

        assemblyParentUnit->mana = assemblyParentUnit->mana + FP::getData<unsigned int>(0x0088ae2c);
        FP::getData<unsigned int>(0x0088ada4) = 0x1f;
        FP::callFastFarA<void>(fPlaySound, 7, FP::getData<unsigned int>(0x00677274), 0, 0, 0);
    }
}
