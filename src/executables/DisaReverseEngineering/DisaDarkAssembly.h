/*
 * GNU Lesser General Public License (LGPL-3.0)
 *
 * Copyright (c) 2026 ProgSys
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

#include <array>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

struct DisaPartyCharacterInfo;

/**
* @brief A bill ("wish") of the Dark Assembly, one row of WISH.DAT.
* @details WISH.DAT is entry 55 of START.DAT. The file is a uint32 count, a second uint32 the game never reads,
* then count rows. The game keeps the row pointer at 0x0066400c and the count at 0x00664010 (set by FUN_00489b60).
* All behaviour (availability, cost override, effect) is a switch on id, so a new id costs mana, holds a vote and does nothing.
* See reverse/WISH_DAT.md.
*/
struct DisaWish { //0xA4
    uint16_t manaCost; //0x00 also the net yes level needed to pass, ids 1 to 4 are overridden in code, see getEffectiveCost()
    uint8_t id; //0x02
    uint8_t requiredRank; //0x03 listed only if requiredRank <= senate rank of the proposer (DisaPartyCharacterInfo 0x68d)
    uint8_t unknown0x04; //0x04 never read
    int8_t disposition; //0x05 added to the attitude of each senator in the vote
    std::array<char, 45> name; //0x06 shiftJis encoded
    std::array<char, 113> description; //0x33 shiftJis encoded

    /// The visible list of the game (0x0088c520) is short[64] and filled without a bounds check
    static constexpr uint32_t maxEntries = 64;
    static constexpr std::string_view fileName = "WISH.DAT";

    std::string getName() const;
    std::string getDescription() const;
    /**
    * @brief The cost the game uses right now, the same switch as FUN_00497c40.
    * Id 1 is shopRank * 20 + 10, ids 2 and 4 are 10, id 3 is (enemyLevel + 2) * 50, everything else is manaCost.
    */
    unsigned int getEffectiveCost() const;
    /// @returns True for the ids the game has code for
    bool isKnownId() const;
    std::string toString() const;

    /// Reads the game's count and row pointer, so the original table until overrideFromFile() replaced it
    static unsigned int getSize();
    static DisaWish& getEntry(unsigned int index);

    static DisaWish* begin();
    static DisaWish* end();

    /**
    * @brief Sanity check of a WISH.DAT file.
    * Checks the size, a count from 1 to maxEntries and that every name and description is zero terminated.
    * @return The reason as error when the file is invalid.
    */
    static std::expected<void, std::string> checkFile(std::span<const char> file);
    /**
    * @brief Replaces the whole table with the rows of a WISH.DAT file, after checkFile().
    * The game pointers are moved to our managed memory only when the file is valid.
    * Ids without code in the game are warned about but still loaded.
    * @param sourceName Only used for the log.
    * @return False when the file is invalid, the table is unchanged then.
    */
    static bool overrideFromFile(std::span<const char> file, const std::string& sourceName);

    /**
    * @brief Converts the current table to a string
    */
    static std::string globalToString();
    /**
    * @brief Converts the current table to csv, separated by ';'
    */
    static std::string globalToCsv();
};
static_assert(sizeof(DisaWish) == 0xA4);

struct DisaAssemblyUnitInfo {
    unsigned short killCount; //used to scale mana cost applied to character ids over 2000. Inversed, staring from 29 to 0
    unsigned short characterId;
    unsigned int killCountLevelSum; //the level sum of all units killed

    void clear() {
        killCount = 0;
        characterId = 0;
        killCountLevelSum = 0;
    }
};

/**
* @brief A senator of the Dark Assembly.
* Located at 0x0064FA98, 0x200 entries, the number in use is DAT_0065db14. Filled by FUN_004d36b0.
*/
struct DisaSenatorEntry { //32 unsigned char
    unsigned short level; //0x00
    unsigned short characterId; //0x02
    unsigned short attendance; //0x04
    unsigned short killCount; //0x06 how often the player killed the senator
    uint8_t nameTextGroup; //0x08 text bank group of the name
    uint8_t nameTextIndex; //0x09 text bank index of the name
    uint8_t unknown0x0a; //0x0a
    uint8_t unknown0x0b; //0x0b random 0 to 255 from FUN_004d36b0
    uint8_t unknown0x0c; //0x0c set to 1 by FUN_004d36b0
    std::array<char, 17> name; //0x0d shiftJis encoded
    int8_t favor; //0x1e opinion of the player, shown from "Loathe" to "Love" by FUN_0049c600. Starts at -20 to 10
    uint8_t nameTextStyle; //0x1f the text style (DisaSettings::field_0x30) the name is written in
};
static_assert(sizeof(DisaSenatorEntry) == 0x20);

//to create new character Proccess: FUN_0048dfd0
//to create new character Render: FUN_0048dba0

void __fastcall FUN_004d63b0_EnemyUnitKilled(DisaPartyCharacterInfo* character);

void FUN_0048cd40_BuildAssemblyUnitInfosLookup();

void FUN_0048dfd0_ProccessAssemblyMenu();
