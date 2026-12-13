#include "DisaCustomModificationsManager.h"
#include <Managers/DisaCustomBaseModManager.h>
#include <Disa/modifications/PG_DisaModSpritesModel.h>
#include <Disa/modifications/PG_DisaModFacesModel.h>
#include <Disa/modifications/PG_DisaModMagicModel.h>
#include <Disa/modifications/PG_DisaModCharactersModel.h>
#include <DisaDataFunctions.h>
#include <DisaDarkAssembly.h>
#include "FunctionPatcher.h"
#include <Util/PG_Dir.h>
#include <Util/Debug/PG_DebugOut.h>
#include <Util/PG_StringUtil.h>
#include <Scene/Gui/Validator/PG_GuiTextValidators.h>
#include <Stream/PG_StreamInOutByteArray.h>
#include <Stream/PG_StreamInByteFile.h>
#include <Stream/PG_StreamInOutByteVector.h>
#include <Disa/fileformats/PG_ZIPUtil.h>
#include <zip.h>
#include <optional>
#include <nlohmann/json.hpp>


static inline std::vector<char> buildSpriteData(PG::STREAM::In* reader, unsigned int spriteId) {
	constexpr unsigned int rawDataHeaderSize = sizeof(unsigned int) * 2 + sizeof(short);
	std::vector<char> data;
	unsigned int fileSize = reader->size();
	data.resize(sizeof(DisaSpriteLoaderInfo) + rawDataHeaderSize + fileSize + 0x1200); //0x1200 is size of processed data

	DisaSpriteLoaderInfo& loader = *(DisaSpriteLoaderInfo*)data.data();
	memset(&loader, 0, sizeof(DisaSpriteLoaderInfo));

	PG::STREAM::InOutByteArray anmData(data.data() + sizeof(DisaSpriteLoaderInfo), rawDataHeaderSize);
	anmData.writeInt(1); //size
	anmData.writeInt(sizeof(int) * 2 + sizeof(short)); //address
	anmData.writeShort(spriteId);//id

	reader->read(const_cast<char*>(anmData.getDataAt()), fileSize);

	loader.anmData = (DisaSpriteOffsetListArchiveData*)anmData.getData();
	loader.data = (char*)(anmData.getDataAt() + fileSize);
	loader.FUN_004de780_processANM(1);
	if (!loader.initialized) {
		data.clear();
		data.shrink_to_fit();
	}
	return data;
}

char* DisaCustomModificationsManager::getSpriteData(unsigned int spriteId){
	//do we have data loaded?
	if (auto findSpriteIt = m_spriteData.find(spriteId); findSpriteIt != m_spriteData.end()) {
		if (findSpriteIt->second.size() < sizeof(DisaSpriteLoaderInfo)) return nullptr;
		DisaSpriteLoaderInfo& loader = *(DisaSpriteLoaderInfo*)findSpriteIt->second.data();
		return loader.data;
	}

	std::vector<char> data;
	auto [reader, info] = getSpritesModel()->createSpriteReader(DisaCustomBaseModManager::exePath(), spriteId);

	if (!reader) {
		m_spriteData[spriteId] = std::move(data);
		return nullptr;
	}

	data = buildSpriteData(reader, spriteId);
	delete reader;

	if (data.empty()) {
		m_spriteData[spriteId] = std::move(data);
		return nullptr;
	}

	DisaSpriteLoaderInfo& loader = *(DisaSpriteLoaderInfo*)data.data();
	m_spriteData[spriteId] = std::move(data);
	return loader.data;
}

static inline std::vector<char> buildFaceData(PG::STREAM::In* reader, unsigned int faceId, const PG_DisaModFacesModel::FaceInfo& info, bool isHD) {
	constexpr unsigned int rawDataHeaderSize = sizeof(unsigned int) * 2 + sizeof(short);
	std::vector<char> data;
	unsigned int fileSize = reader->size();
	data.resize(sizeof(DisaCustomModificationsManager::FaceHeader) + fileSize);

	DisaCustomModificationsManager::FaceHeader& loader = *(DisaCustomModificationsManager::FaceHeader*)data.data();
	memset(&loader, 0, sizeof(DisaCustomModificationsManager::FaceHeader));
	if (info.fileHD.isEmpty()) loader.isHD = false;
	if (info.fileSD.isEmpty()) loader.isHD = true;
	else loader.isHD = isHD;
	loader.isOnlyOneImage = info.fileHD.isEmpty() || info.fileSD.isEmpty();

	char*& target = *((char**)&loader.header[12 * 4]);
	target = data.data() + sizeof(DisaCustomModificationsManager::FaceHeader);
	reader->read(target, fileSize);


	FP::callFastFarA<void>(0x004e2810, loader.header.data());

	return data;
}


DisaCustomModificationsManager::FaceHeader* DisaCustomModificationsManager::getFaceData(unsigned int faceId, bool isHD) {
	//do we have data loaded?
	if (auto findIt = m_faceData.find(faceId); findIt != m_faceData.end()) {
		if (findIt->second.size() < sizeof(FaceHeader)) return nullptr;
		auto* loader = (FaceHeader*)findIt->second.data();
		if (loader->isOnlyOneImage || loader->isHD == isHD) return loader;
	}

	std::vector<char> data;
	auto [reader, info] = getFacesModel()->createFaceReader(DisaCustomBaseModManager::exePath(), faceId, isHD);

	if (!reader) {
		m_faceData[faceId] = std::move(data);
		return nullptr;
	}

	data = buildFaceData(reader, faceId, info, isHD);
	delete reader;

	if (data.empty()) {
		m_faceData[faceId] = std::move(data);
		return nullptr;
	}

	FaceHeader* loader = (FaceHeader*)data.data();
	m_faceData[faceId] = std::move(data);
	return loader;

}

namespace {
	/**
	* @brief Sanity check after DisaPartyCharacterInfo::addNewEntry(characterId, level), which builds the unit from the game's character table.
	* @details Not a full check, only values the game copies directly from the table entry, so a unit built from the wrong entry
	* (for example the fallback to entry 0 of 0x004dafc0) or a custom entry that was not written gets noticed.
	* @returns true when everything matches.
	*/
	bool warnIfUnitDoesNotMatchData(const DisaPartyCharacterInfo& unit, const DisaDataCharacterInfo& data, unsigned short dataIndex,
		unsigned short level, const PG_DisaIdentifier& identifier) {
		bool isMatching = true;
		auto check = [&](const char* name, auto unitValue, auto expectedValue) {
			if (static_cast<long long>(unitValue) == static_cast<long long>(expectedValue)) return;
			OUT_WARNING("New unit of \"" << identifier.getIdentifier() << "\" has " << name << " " << static_cast<long long>(unitValue)
				<< " but the character data has " << static_cast<long long>(expectedValue) << "!");
			isMatching = false;
		};

		check("characterId", unit.characterId, data.characterId);
		check("charDatIndex", unit.charDatIndex, dataIndex);
		check("spriteId", unit.spriteId, data.spriteId);
		check("paletteIndex", unit.paletteIndex, data.paletteIndex);
		check("level", unit.level, level);
		check("jumpingPowerBase", unit.jumpingPowerBase, data.jumpPower);
		check("movementBase", unit.movementBase, static_cast<unsigned char>(data.movement)); //the game copies only the low byte
		check("counterBase", unit.counterBase, static_cast<unsigned char>(data.counter)); //the game copies only the low byte
		return isMatching;
	}
}

void DisaCustomModificationsManager::addCharacterToParty(const PG_DisaIdentifier& identifier, unsigned short level, int8_t mentorIndex) const{
	if (!identifier.isValid()) return;
	level = glm::clamp<unsigned short>(level, 1, 9999);

	//custom id (registeredIndex + PG_DisaIdentifier::customIdStart) or the original id for "disa" identifiers
	const unsigned int characterId = getCharactersModel()->getCharacterId(identifier);
	if (characterId == 0) {
		OUT_ERROR("Failed to find character with identifier \"" << identifier.getIdentifier() << "\"!");
		return;
	}

	//0x004dafc0 searches the same table by id and silently uses entry 0 when the id is missing, so check it first
	const std::optional<unsigned int> charDataIndex = DisaDataCharacterInfo::getIndexById(static_cast<unsigned short>(characterId));
	if (!charDataIndex) {
		OUT_ERROR("Failed to find character with identifier \"" << identifier.getIdentifier() << "\" (id " << characterId << ") in the character data!");
		return;
	}
	const DisaDataCharacterInfo& newCharData = DisaDataCharacterInfo::getEntry(*charDataIndex);

	//nullptr for original characters that no mod changes
	const PG_DisaModCharactersModel::CharacterInfo* modCharacter = getCharactersModel()->findCharacter(identifier);

	if (mentorIndex > -1) {
		if (mentorIndex >= DisaPartyCharacterInfo::getSize()) {
			OUT_ERROR("Mentor index " << mentorIndex << " is out of bounds! Player party size is: " << DisaPartyCharacterInfo::getSize());
			return;
		}
		OUT_INFO("Adding character \"" << newCharData.getName() << "\" with identifier \"" << identifier.getIdentifier() << "\" at level " << level << " and \"" << DisaPartyCharacterInfo::getEntry(mentorIndex).getName() << "\" as mentor.");
	}
	else {
		mentorIndex = -1;
		OUT_INFO("Adding character \"" << newCharData.getName() << "\" with identifier \"" << identifier.getIdentifier() << "\" at level " << level << " and no mentor.");
	}

	//0x004dafc0 clears the whole record (memset at 0x004db007) and fills it from the character data,
	//so there is nothing to set up before, only the values below need to be changed afterwards
	DisaPartyCharacterInfo* newCharPtr = DisaPartyCharacterInfo::addNewEntry(static_cast<unsigned short>(characterId), level);
	if (!newCharPtr) {
		OUT_ERROR("Failed to add character \"" << identifier.getIdentifier() << "\"! The party is full.");
		return;
	}
	auto& newChar = *newCharPtr;
	//TODO: sanity check, can be removed later
	warnIfUnitDoesNotMatchData(newChar, newCharData, static_cast<unsigned short>(*charDataIndex), level, identifier);

	if (identifier.isCustom() && modCharacter) {
		//FUN_004d3f10 sets hasCustomName only for the original id ranges of generics, monsters and prinnies, so never for custom ids.
		//Those ranges are the characters the Dark Assembly creates, and it always passes 1 to 0x004dafc0 (FUN_0048dfd0).
		//So every custom character that can be recruited there keeps its name on a language change, the others follow the language.
		newChar.hasCustomName = modCharacter->recruitmentType != PG_DisaModCharactersModel::CharacterInfo::RecruitmentType_None ? 1 : 0;
	}

	//0x004dafc0 already picked the original portrait by the sprite id (FUN_0046dc60), only a face of the mod character changes it
	if (modCharacter) {
		newChar.setPortraitFromFaceId(getFacesModel()->getFaceId(modCharacter->faceIdentifier));
	}

	newChar.mentorIndex = mentorIndex;
}

void DisaCustomModificationsManager::recordEnemyKilled(DisaPartyCharacterInfo* characterInfo) {
	if (!characterInfo || !PG_DisaIdentifier::isCustomId(characterInfo->characterId)) return;

	const auto* character = getCharactersModel()->findCharacter(characterInfo->characterId);
	if (!character) {
		assert(false);
		return;
	}

	//can unit even be recruited
	using CharacterInfo = PG_DisaModCharactersModel::CharacterInfo;
	if (character->recruitmentType == CharacterInfo::RecruitmentType_None ||
		character->recruitmentType == CharacterInfo::RecruitmentType_Normal) return;

	//add to history
	auto [it, idAdded] = m_assemblyHistory.try_emplace(character->identifier);
	if (idAdded) it->second.clear(); //needed as we cant use construct
	it->second.characterId = characterInfo->characterId;
	if (it->second.killCount != std::numeric_limits<unsigned short>::max()) {
		++it->second.killCount;
	}
	it->second.killCountLevelSum = std::min(it->second.killCountLevelSum + characterInfo->level, DisaCustomModificationsManager::maxKillLevelSum);
	m_isHistoryChanged = true;
}

void DisaCustomModificationsManager::loadModifications() {
	PG_DisaCustomModificationsModel::loadModifications(DisaCustomBaseModManager::exePath());
}

void DisaCustomModificationsManager::loadIntoMemory() {
	loadMagicIntoMemory();
	loadCharactersIntoMemory();
	loadDatTablesIntoMemory();
	m_isHistoryChanged = true;
}

void DisaCustomModificationsManager::waitForModThread() {
	std::unique_lock<std::mutex> lock(m_mtx);
	m_cv.wait(lock, [this] { return !m_paused; });
}

void DisaCustomModificationsManager::wakeUp() {
	std::unique_lock<std::mutex> lock(m_mtx);
	m_paused = false;
	m_cv.notify_all();
}

void DisaCustomModificationsManager::loadMagicIntoMemory() {
	DisaDataMagicInfo::steal();
	PG_DisaModMagicModel& magicModel = *getMagicModel();
	for (auto& m : magicModel) {
		if (!m.identifier) continue;

		if (unsigned int id = magicModel.getMagicId(m.identifier)) {
			m.magicData.id = id;
		}
		else if (m.identifier.getNamespace() == "disa") {
			m.magicData.id = m.identifier.getNameAsNumber();
		}

		if (PG_DisaIdentifier::isCustomMagicId(m.magicData.id)) {
			reinterpret_cast<PG_DisaDataMagic&>(DisaDataMagicInfo::addNewEntry()) = m.magicData;
		}
		else if (auto findIt = std::ranges::find(DisaDataMagicInfo::begin(), DisaDataMagicInfo::end(), m.magicData.id, &PG_DisaDataMagic::id);
			findIt != DisaDataMagicInfo::end()) {
			reinterpret_cast<PG_DisaDataMagic&>(*findIt) = m.magicData;
		} else {
			OUT_ERROR("Failed to replace magic/skill with identifier \""<< m.identifier <<"\"! Entry not found!");
			m.scriptIdentifier.clear();
		}
	}
}

void DisaCustomModificationsManager::loadCharactersIntoMemory() {
	PG_DisaModCharactersModel& charactersModel = *getCharactersModel();
	const auto registrations = charactersModel.resolve(getModifications(), *getSpritesModel(), *getMagicModel());

	DisaDataCharacterInfo::steal();
	const unsigned int originalCharactersSize = DisaDataCharacterInfo::getSize();

	for (const auto& registration : registrations) {
		auto& c = charactersModel.getCharacters()[registration.characterIndex];

		if (c.identifier.isCustom()) {
			if (!registration.registeredIndex) {
				OUT_ERROR("Custom character \"" << c.identifier << "\" has no registered index! Skipped.");
				continue;
			}
			//the registered index decides the id and the slot behind the original characters
			const unsigned int targetIndex = originalCharactersSize + *registration.registeredIndex;
			if (registration.added) {
				if (targetIndex != DisaDataCharacterInfo::getSize()) {
					OUT_WARNING("Custom character \"" << c.identifier << "\" is registered for index " << targetIndex << " of the character data, but the next free index is "
						<< DisaDataCharacterInfo::getSize() << "! Appended at the next free index.");
				}
				c.charDataIndex = DisaDataCharacterInfo::getSize();
				DisaDataCharacterInfo::addNewEntry();
			}
			else if (targetIndex < DisaDataCharacterInfo::getSize() && DisaDataCharacterInfo::getEntry(targetIndex).characterId == c.charData.characterId) {
				c.charDataIndex = targetIndex;
			}
			else if (auto index = DisaDataCharacterInfo::getIndexById(c.charData.characterId)) {
				OUT_WARNING("Custom character \"" << c.identifier << "\" is registered for index " << targetIndex << " of the character data, but its id "
					<< c.charData.characterId << " is at index " << *index << "! That entry is replaced.");
				c.charDataIndex = *index;
			}
			else {
				OUT_ERROR("Failed to replace custom character with identifier \"" << c.identifier << "\"! Entry not found!");
				continue;
			}
		}
		else if (auto index = DisaDataCharacterInfo::getIndexById(c.charData.characterId)) {
			c.charDataIndex = *index;
		}
		else {
			OUT_ERROR("Failed to replace character with identifier \"" << c.identifier << "\"! Entry not found!");
			continue;
		}

		reinterpret_cast<PG_DisaDataCharacter&>(DisaDataCharacterInfo::getEntry(c.charDataIndex)) = c.charData;
	}
}


void DisaCustomModificationsManager::loadDatTablesIntoMemory() {
	//Table needs a static fileName and overrideFromFile(std::span<const char> file, const std::string& sourceName)
	const auto loadDatTable = []<typename Table>(const std::optional<DataFile>& dataFile) {
		if (!dataFile) return;
		auto handle = dataFile->modInfo->open(dataFile->pathInZip);
		if (!handle) {
			OUT_ERROR("Failed to read '" << dataFile->pathInZip << "' from zip '" << dataFile->modInfo->zipFile << "'! The original "
				<< Table::fileName << " is kept.");
			return;
		}
		Table::overrideFromFile(handle.readAll(), dataFile->modInfo->name + "::" + dataFile->pathInZip);
	};

	loadDatTable.operator()<DisaWish>(getWishFile());
}


DisaCustomModificationsManager* DisaCustomModificationsManager::get() {
	static DisaCustomModificationsManager manager(DisaCustomBaseModManager::get()->getScriptsModel(), DisaCustomBaseModManager::get()->getTranslationModel());
	return &manager;
}
