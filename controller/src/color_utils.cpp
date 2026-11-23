#include "color_utils.h"

namespace
{
    inline uint8_t clamp8(int v)
    {
        if (v < 0)
        {
            return 0;
        }
        if (v > 255)
        {
            return 255;
        }
        return static_cast<uint8_t>(v);
    }
}

uint16_t saturate565(uint16_t color, uint8_t saturationPercent)
{
    const uint8_t r5 = static_cast<uint8_t>((color >> 11) & 0x1F);
    const uint8_t g6 = static_cast<uint8_t>((color >> 5) & 0x3F);
    const uint8_t b5 = static_cast<uint8_t>(color & 0x1F);

    int r = (r5 * 255) / 31;
    int g = (g6 * 255) / 63;
    int b = (b5 * 255) / 31;

    const int gray = (77 * r + 150 * g + 29 * b) / 256;
    const int sat = saturationPercent;

    r = gray + ((r - gray) * sat) / 100;
    g = gray + ((g - gray) * sat) / 100;
    b = gray + ((b - gray) * sat) / 100;

    const uint8_t rOut = static_cast<uint8_t>((clamp8(r) * 31) / 255);
    const uint8_t gOut = static_cast<uint8_t>((clamp8(g) * 63) / 255);
    const uint8_t bOut = static_cast<uint8_t>((clamp8(b) * 31) / 255);

    return static_cast<uint16_t>((rOut << 11) | (gOut << 5) | bOut);
}
