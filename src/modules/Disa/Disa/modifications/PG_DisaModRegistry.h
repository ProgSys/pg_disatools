/*
 * GNU Lesser General Public License (LGPL-3.0)
 *
 * Copyright (c) 2024 ProgSys
 *
 * This code is part of a free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation, version 3 of the License.
 * This code is distributed in the hope that it will be useful, without any
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program.  If not, see http://www.gnu.org/licenses/
 * or https://www.gnu.org/licenses/lgpl-3.0.md
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#pragma once

#include <Disa/PG_DisaIdentifier.h>
#include <map>
#include <optional>
#include <string>
#include <vector>

/**
* @brief Table of mod entries that can be found by identifier or by id.
* @details Only custom entries (namespace other than "disa") get a custom index, in the order they are first added.
* Their id is the custom index plus idStart, so the custom ids follow each other without gaps.
* A "disa" entry replaces an original, it is stored and can be found by identifier, but keeps its original id
* (the name of the identifier as number) and takes no custom index.
* An entry added with an identifier that is already present replaces the old one and keeps its place, so the last loaded mod wins.
* @tparam TEntry Needs a default constructor and a PG_DisaIdentifier member named identifier.
*/
template<typename TEntry>
class PG_DisaModRegistry {
public:
	explicit PG_DisaModRegistry(unsigned int idStart) : m_idStart(idStart) {}

	struct AddResult {
		bool added = false; //false when it replaced an entry with the same identifier or the identifier is invalid
		std::optional<unsigned int> customIndex; //id = customIndex + idStart, empty for "disa" entries and invalid identifiers
		TEntry* entry = nullptr; //the stored entry, nullptr when the identifier is invalid. Valid until the next add or clear.
	};

	AddResult add(TEntry entry) {
		if (!entry.identifier) return {};
		std::string key = entry.identifier.getIdentifier();
		if (auto findIt = m_mapper.find(key); findIt != m_mapper.end()) {
			TEntry& stored = m_entries[findIt->second.entryIndex];
			stored = std::move(entry);
			return { false, findIt->second.customIndex, &stored };
		}

		Location location{ static_cast<unsigned int>(m_entries.size()), std::nullopt };
		if (entry.identifier.isCustom()) {
			location.customIndex = static_cast<unsigned int>(m_customEntries.size());
			m_customEntries.push_back(location.entryIndex);
		}
		m_mapper.emplace(std::move(key), location);
		m_entries.push_back(std::move(entry));
		return { true, location.customIndex, &m_entries.back() };
	}

	/// @returns An empty entry when the id is no known custom id
	const TEntry& getById(unsigned int id) const {
		if (!containsId(id)) return getEmpty();
		return m_entries[m_customEntries[id - m_idStart]];
	}

	/// @returns nullptr when unknown, also finds "disa" entries
	const TEntry* find(const PG_DisaIdentifier& identifier) const {
		if (!identifier) return nullptr;
		auto findIt = m_mapper.find(identifier.getIdentifier());
		return findIt != m_mapper.end() ? &m_entries[findIt->second.entryIndex] : nullptr;
	}

	/**
	* @returns The custom id for a custom identifier, 0 when it is unknown.
	* For a "disa" identifier the original id (name as number), whether a mod replaces it or not.
	*/
	unsigned int getId(const PG_DisaIdentifier& identifier) const {
		if (!identifier) return 0;
		if (!identifier.isCustom()) return identifier.getNameAsNumber();
		auto findIt = m_mapper.find(identifier.getIdentifier());
		if (findIt == m_mapper.end() || !findIt->second.customIndex) return 0;
		return *findIt->second.customIndex + m_idStart;
	}

	/// @returns true for a known custom id
	bool containsId(unsigned int id) const { return id >= m_idStart && id - m_idStart < m_customEntries.size(); }

	void clear() {
		m_entries.clear();
		m_mapper.clear();
		m_customEntries.clear();
	}

	/// Number of all entries, "disa" ones included
	std::size_t size() const { return m_entries.size(); }
	bool empty() const { return m_entries.empty(); }

	/// All entries in the order they were first added, "disa" ones included. Entries may be changed, but never their identifier.
	auto begin() { return m_entries.begin(); }
	auto end() { return m_entries.end(); }
	auto begin() const { return m_entries.begin(); }
	auto end() const { return m_entries.end(); }

private:
	struct Location {
		unsigned int entryIndex = 0; //into m_entries
		std::optional<unsigned int> customIndex; //into m_customEntries, only custom entries
	};

	static const TEntry& getEmpty() {
		static const TEntry empty{};
		return empty;
	}

	std::vector<TEntry> m_entries;
	std::map<std::string, Location> m_mapper;
	std::vector<unsigned int> m_customEntries; //custom index -> index into m_entries
	unsigned int m_idStart;
};
