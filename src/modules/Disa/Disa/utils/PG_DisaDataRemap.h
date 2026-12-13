#pragma once
#include <vector>
#include <cstdint>

/**
* @brief Moves one of the game's static data tables into memory we own, so it can grow.
*
* The game keeps several data tables (characters, magic, ...) as a fixed array inside the
* executable, plus a global entry count next to it. The array can't be resized in place,
* so to add custom entries the table is copied ("stolen") into a std::vector and the game's
* pointer and count are redirected to that vector. From then on the game reads our copy.
*
* Usage:
* @code
* static PG_DisaDataRemap<DisaDataCharacterInfo, FP, 0x005d9cdc, 0x00663ff8> gCharacterRemap;
* gCharacterRemap.performSteal();              // once the game loaded its table
* auto& entry = gCharacterRemap.addNewEntry(); // fill in the new entry
* @endcode
*
* @tparam T              Entry type of the table, must match the game's memory layout exactly.
* @tparam Accessor       Resolves a virtual game address to memory. Must provide
*                        `template<typename U> static U& getData(unsigned int address)`,
*                        e.g. FunctionPatcher (FP) of DisaReverseEngineering.
* @tparam AddressOrgData Virtual address of the game's pointer to the first table entry (T*).
* @tparam AddressOrgSize Virtual address of the game's entry count (uint32_t).
*
* @warning addNewEntry() may reallocate customData, which invalidates every pointer and
*          reference into the table, including those the game itself may still hold.
*          Add entries before the game caches any of them.
*/
template<typename T, typename Accessor, uint32_t AddressOrgData, uint32_t AddressOrgSize>
struct PG_DisaDataRemap {
	/// Our copy of the table, the game's pointer points to its data() after performSteal().
	std::vector<T> customData;
	/// The game's original table, captured on the first performSteal(), null before.
	T* originalPtr = nullptr;
	/// Entry count of the game's original table.
	uint32_t originalSize = 0;

	/**
	* @brief Copies the game's original table into customData and redirects the game to it.
	* Can be called again to reset: the copy is rebuilt from the original table, so
	* entries added by an earlier call to addNewEntry() are dropped.
	*/
	void performSteal() {
		if (!originalPtr) {
			originalPtr = Accessor::template getData<T*>(AddressOrgData);
			originalSize = Accessor::template getData<uint32_t>(AddressOrgSize);
		}
		customData.clear();
		customData.reserve(originalSize + 10);
		customData.insert(customData.end(), originalPtr, originalPtr + originalSize);
		Accessor::template getData<T*>(AddressOrgData) = customData.data();
		Accessor::template getData<uint32_t>(AddressOrgSize) = originalSize;
	}

	/**
	* @brief Appends a default constructed entry and updates the game's pointer and count.
	* Only valid after performSteal().
	* @return The new entry, valid until the next addNewEntry() or performSteal().
	*/
	T& addNewEntry() {
		T& back = customData.emplace_back();
		Accessor::template getData<T*>(AddressOrgData) = customData.data();
		Accessor::template getData<uint32_t>(AddressOrgSize) = static_cast<uint32_t>(customData.size());
		return back;
	}

	/**
	* @brief Replaces every entry of the table and updates the game's pointer and count.
	* Only valid after performSteal(), which restores the original table again.
	*/
	void replaceAll(std::vector<T> entries) {
		customData = std::move(entries);
		Accessor::template getData<T*>(AddressOrgData) = customData.data();
		Accessor::template getData<uint32_t>(AddressOrgSize) = static_cast<uint32_t>(customData.size());
	}
};
