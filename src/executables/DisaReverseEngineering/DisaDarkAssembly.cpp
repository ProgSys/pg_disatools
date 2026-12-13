#include "DisaDarkAssembly.h"

#include <algorithm>
#include <cstring>
#include <sstream>
#include "FunctionPatcher.h"
#include <Util/Debug/PG_DebugOut.h>
#include <Disa/fileformats/PG_ShiftJisEncoder.h>
#include <Disa/utils/PG_DisaDataRemap.h>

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
    stream << "index;id;manaCost;effectiveCost;requiredRank;unknown0x04;disposition;name;description\n";
    for (unsigned int i = 0; i < getSize(); ++i) {
        const DisaWish& entry = getEntry(i);
        stream << i << ';' << static_cast<int>(entry.id) << ';' << entry.manaCost << ';' << entry.getEffectiveCost() << ';'
            << static_cast<int>(entry.requiredRank) << ';' << static_cast<int>(entry.unknown0x04) << ';' << static_cast<int>(entry.disposition) << ';'
            << toCsvField(entry.getName()) << ';' << toCsvField(entry.getDescription()) << '\n';
    }
    return stream.str();
}
