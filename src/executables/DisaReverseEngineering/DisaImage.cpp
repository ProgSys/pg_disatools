#include "DisaImage.h"

#include <cstring>

#include <FunctionPatcher.h>

namespace {
    /// Bytes of pixel data a TX2 of this type and size holds, 0 for unknown types
    uint32_t getPixelBytes(uint16_t type, uint32_t width, uint32_t height) {
        switch (type) {
        case 0: return width * height / 2;        //DXT1
        case 1: case 2: return width * height;    //DXT4, DXT5
        case 3: return width * height * 4;        //BGRA
        case 16: case 17: return width * height / 2;
        case 256: case 257: return width * height;
        default: return 0;
        }
    }
}

DisaImage::~DisaImage() {
    destroy();
}

bool DisaImage::create(std::vector<char> tx2) {
    destroy();
    if (tx2.size() < 0x10) return false;

    uint16_t width, height, type, colorTableSize, colorTableCount;
    std::memcpy(&width, tx2.data() + 0x0, 2);
    std::memcpy(&height, tx2.data() + 0x2, 2);
    std::memcpy(&type, tx2.data() + 0x4, 2);
    std::memcpy(&colorTableSize, tx2.data() + 0x8, 2);
    std::memcpy(&colorTableCount, tx2.data() + 0xa, 2);

    const uint32_t colorTableBytes = uint32_t(colorTableSize) * colorTableCount * 4;
    const uint32_t pixelBytes = getPixelBytes(type, width, height);
    if (width == 0 || height == 0 || pixelBytes == 0 || tx2.size() < 0x10 + colorTableBytes + pixelBytes) return false;

    //FUN_004e2b30 loops colorTableBytes / 4 times with a do while, so without tables it must not convert
    if (colorTableBytes == 0) tx2[0xe] |= 1;

    m_tx2 = std::move(tx2);
    m_image.tx2 = m_tx2.data();
    FP::callFastFarA<void>(0x004e2810, &m_image);
    return true;
}

void DisaImage::destroy() {
    if (!isValid()) return;
    FP::callFastFarA<void>(0x004427f0, &m_image);
    m_image = {};
    //only after the texture is released, it reads the pixels from here
    m_tx2.clear();
    m_tx2.shrink_to_fit();
}
