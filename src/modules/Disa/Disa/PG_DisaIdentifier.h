#pragma once

#include <string>
#include <vector>

struct PG_DisaIdentifier {
	constexpr static unsigned int customIdStart = 10001;
	constexpr static unsigned int customMagicIdStart = 5000;
	constexpr static unsigned int customScriptIdStart = 9000000;

	enum EScriptType : uint8_t {
		ScriptType_None = 0,
		ScriptType_Magic = 2,
		ScriptType_Custom = 9,
	};

	PG_DisaIdentifier() = default;
	PG_DisaIdentifier(std::string&& v) : value(std::move(v)) {
		build({});
	}

	PG_DisaIdentifier(const std::string& v) : value(v) {
		build({});
	}
	PG_DisaIdentifier(const std::string& v, const std::string& baseNamespace) : value(v) {
		build(baseNamespace);
	}

	std::string getNamespace() const {
		if (!isValid()) return {};
		return std::string(value.begin(), value.begin() + splitAt - 2);
	}

	std::string getName() const {
		if (!isValid()) return {};
		return std::string(value.begin() + splitAt, value.end());
	}
	/**
	* @brief Used for talk scripts
	* Pattern <id>::<dungeonId>::<flag>
	*/
	std::vector<int> getIds() const;
	int toNumber() const;

	bool isCustom() const {
		return getNamespace() != "disa";
	}

	unsigned int getNameAsNumber() const;

	inline const std::string& getIdentifier() const {
		return value;
	}

	inline bool isValid() const noexcept {
		return splitAt > 3;
	}

	inline operator bool() const { return isValid(); }
	inline operator const std::string&() const { return getIdentifier(); }

	bool operator==(const PG_DisaIdentifier& other) const { return getIdentifier() == other.getIdentifier(); }
	bool operator!=(const PG_DisaIdentifier& other) const { return getIdentifier() != other.getIdentifier(); }

	void operator=(std::string&& v) {
		value = std::move(v);
		build({});
	}
	void operator=(const std::string& v) {
		value = v;
		build({});
	}

	bool build(const std::string& baseNamespace);

	void clear() {
		splitAt = 0;
		value.clear();
	}


	static PG_DisaIdentifier disaIdentifierFromIds(unsigned int id);
	static PG_DisaIdentifier disaIdentifierFromIds(unsigned int a, unsigned int b, unsigned int c);

	static inline bool isCustomId(unsigned int id) { return id >= customIdStart; }
	static inline bool isCustomMagicId(unsigned int id) { return id >= customMagicIdStart; }

	static std::pair<uint8_t, uint32_t> splitScriptId(unsigned int id); //to type and id
	/// Magic script ids (type 2) are built in FUN_004680c1 as 2000000 + [50000 variant] + direction(0-3) * 10000 + magicId,
	/// with the fallbacks 2050000 + magicId, 2150000 and 2100000. Returns the magicId, or -1 if the value isn't such a magic script.
	static int getMagicIdFromScriptId(std::pair<uint8_t, uint32_t> value);
	static bool isCustomScriptId(std::pair<uint8_t, uint32_t> value); //to type and id
	static inline bool isCustomScriptId(unsigned int id) { return isCustomScriptId(splitScriptId(id)); }

	std::string value;
	unsigned int splitAt = 0;
};

// Define hash specialization in std namespace
namespace std {
	template <>
	struct hash<PG_DisaIdentifier> {
		std::size_t operator()(const PG_DisaIdentifier& k) const noexcept {
			return std::hash<std::string>{}(k.getIdentifier());
		}
	};
}