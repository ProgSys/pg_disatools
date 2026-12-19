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

#include <cstdint>
#include <vector>

#include "DisaRendering.h"

/**
* @brief The game's image: a parsed TX2 file and the texture made from it.
* Constructed by FUN_004426a0 (all zero), set up by FUN_004e2810, destroyed by FUN_004427f0.
* The portrait array at 0x00664098 and many statics (0x00702740, 0x0074bfd0, ...) are of this type.
* Size: 0x88
*/
struct DisaGameImage {
    uint8_t field0x00[0x2c];       // 0x00 - unknown, zeroed by the constructor
    void* fileRequest;             // 0x2c - ref counted file request, released by destroy
    char* tx2;                     // 0x30 - raw TX2 file, set by the caller before setup. Never freed by the game
    char* tx2Header;               // 0x34
    uint8_t* colorTables;          // 0x38 - tx2 + 0x10, converted in place by FUN_004e2b30
    uint8_t* pixels;               // 0x3c - behind the colour tables, the texture keeps pointing here
    uint8_t field0x40[8];          // 0x40
    uint8_t log2Width;             // 0x48
    uint8_t log2Height;            // 0x49
    uint16_t colorTableSize;       // 0x4a
    uint16_t colorTableCount;      // 0x4c
    uint16_t width;                // 0x4e
    uint16_t height;               // 0x50
    uint16_t potWidth;             // 0x52 - power of two size of the texture
    uint16_t potHeight;            // 0x54
    uint16_t type;                 // 0x56 - TX2 type
    float aspect;                  // 0x58 - width / height
    float invWidth;                // 0x5c
    float invHeight;               // 0x60
    int32_t format;                // 0x64 - image format code (3, 4, 5, 8, 9, 10), not the renderer's
    uint8_t field0x68[8];          // 0x68
    int32_t potArea;               // 0x70
    uint8_t tx2Byte0x0c;           // 0x74 - copy of TX2 + 0x0c, meaning unknown
    uint8_t field0x75;             // 0x75
    uint8_t tx2Flags;              // 0x76 - TX2 + 0x0e, bit 0 marks the colour tables as PC format
    uint8_t isColorTableConverted; // 0x77
    uint8_t bppCode;               // 0x78 - type >> 3
    uint8_t field0x79[3];          // 0x79
    DisaTextureSPtr* texture;      // 0x7c
    DisaTextureSPtr* normalMap;    // 0x80 - only map models have one
    uint8_t field0x84;             // 0x84
    uint8_t padding0x85[3];        // 0x85
};
static_assert(sizeof(DisaGameImage) == 0x88);

/**
* @brief Owns a DisaGameImage and the TX2 bytes it was made from.
* The texture reads the pixels straight from those bytes, so they live exactly as long as the image.
* Not movable, the address is handed to the game.
*/
class DisaImage {
public:
    DisaImage() = default;
    ~DisaImage();
    DisaImage(const DisaImage&) = delete;
    DisaImage& operator=(const DisaImage&) = delete;
    DisaImage(DisaImage&&) = delete;
    DisaImage& operator=(DisaImage&&) = delete;

    /**
    * @brief Parses the TX2 file and creates its texture. A previous image is destroyed first.
    * The colour tables of the bytes can be converted in place.
    * @return false when the file is too small to hold its own header, tables and pixels.
    */
    bool create(std::vector<char> tx2);
    /**
    * @brief Releases the texture and the TX2 bytes. Safe to call on an image that was never created.
    */
    void destroy();

    bool isValid() const { return !m_tx2.empty(); }
    uint16_t getWidth() const { return m_image.width; }
    uint16_t getHeight() const { return m_image.height; }

    /// What the game's image functions (like the draw FUN_0050eb30) take
    DisaGameImage* getGameImage() { return &m_image; }

private:
    DisaGameImage m_image{}; //zero is the constructed state of FUN_004426a0
    std::vector<char> m_tx2; //must not be resized while the image exists
};
