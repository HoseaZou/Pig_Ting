#pragma once
#include <M5Unified.h>
#include <stdint.h>

// These values are saved IDs, not positions in the wardrobe carousel.
// Keep an existing value stable when adding or reordering scenery.
// ID 20 (the retired florist) stays unused; old saves fall back to the courtyard.
enum HomeSceneId : uint8_t {
    HOME_SCENE_CLASSIC = 0,
    HOME_SCENE_FARM = 10,
    HOME_SCENE_COAST = 30,
    HOME_SCENE_SNOW = 40,
    HOME_SCENE_MEADOW = 50,
    HOME_SCENE_CANYON = 60,
    HOME_SCENE_SAKURA = 70,
    HOME_SCENE_AURORA = 80,
    HOME_SCENE_HILLTOWN = 90,
    HOME_SCENE_SHANGHAI = 100
};
constexpr uint8_t HOME_SCENE_COUNT = 10;

inline uint8_t homeSceneIdAt(uint8_t index) {
    static const uint8_t ids[HOME_SCENE_COUNT] = {
        HOME_SCENE_CLASSIC, HOME_SCENE_FARM, HOME_SCENE_COAST,
        HOME_SCENE_SNOW, HOME_SCENE_MEADOW, HOME_SCENE_CANYON,
        HOME_SCENE_SAKURA, HOME_SCENE_AURORA, HOME_SCENE_HILLTOWN,
        HOME_SCENE_SHANGHAI
    };
    return index < HOME_SCENE_COUNT ? ids[index] : static_cast<uint8_t>(HOME_SCENE_CLASSIC);
}

inline uint8_t homeSceneIndex(uint8_t id) {
    for (uint8_t i = 0; i < HOME_SCENE_COUNT; ++i)
        if (homeSceneIdAt(i) == id) return i;
    return 0;
}

inline const char* homeSceneName(uint8_t id) {
    switch (id) {
        case HOME_SCENE_FARM: return "晨光农庄";
        case HOME_SCENE_COAST: return "星夜海岸";
        case HOME_SCENE_SNOW: return "冰雪松林";
        case HOME_SCENE_MEADOW: return "晴天草原";
        case HOME_SCENE_CANYON: return "赤岩峡谷";
        case HOME_SCENE_SAKURA: return "樱花溪桥";
        case HOME_SCENE_AURORA: return "极光山湖";
        case HOME_SCENE_HILLTOWN: return "灯火山城";
        case HOME_SCENE_SHANGHAI: return "上海外滩";
        default: return "晴日庭院";
    }
}

namespace home_scene_detail {

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Only these glass pixels may depend on the selected saved scene. Window trim,
// curtains, furniture and the full wooden floor are identical for all selectable
// IDs. The simulator can compare every pixel outside this rectangle.
constexpr int WINDOW_GLASS_X = 96, WINDOW_GLASS_Y = 34;
constexpr int WINDOW_GLASS_W = 112, WINDOW_GLASS_H = 70;

// A clipped integer transform, not another sprite/framebuffer. The same 320x200
// landscape supplies a 112x70 window and a uniformly scaled 128x80 postcard.
class Painter {
    M5Canvas& canvas;
    int originX, originY, numerator, denominator, clipWidth, clipHeight;
public:
    Painter(M5Canvas& c, int x, int y, int n, int d, int w, int h)
        : canvas(c), originX(x), originY(y), numerator(n), denominator(d),
          clipWidth(w), clipHeight(h) {}

    void rect(int x, int y, int w, int h, uint16_t color) {
        if (w <= 0 || h <= 0) return;
        int left = x < 0 ? 0 : x;
        int top = y < 0 ? 0 : y;
        int right = x + w > 320 ? 320 : x + w;
        int bottom = y + h > 200 ? 200 : y + h;
        if (left >= right || top >= bottom) return;

        left = left * numerator / denominator;
        top = top * numerator / denominator;
        right = right * numerator / denominator;
        bottom = bottom * numerator / denominator;
        // Keep a small window mullion or a distant star in the thumbnail.
        if (right == left) ++right;
        if (bottom == top) ++bottom;
        if (right > clipWidth) right = clipWidth;
        if (bottom > clipHeight) bottom = clipHeight;
        if (left < right && top < bottom)
            canvas.fillRect(originX + left, originY + top, right - left, bottom - top, color);
    }
};

inline void cloud(Painter& p, int x, int y, int width, uint16_t light, uint16_t shade) {
    p.rect(x + 10, y, width - 20, 4, light);
    p.rect(x + 5, y + 4, width - 10, 4, light);
    p.rect(x, y + 8, width, 7, shade);
    p.rect(x + 4, y + 8, width - 8, 3, light);
}

inline void disc(Painter& p, int x, int y, uint16_t color) {
    p.rect(x - 7, y - 12, 14, 3, color);
    p.rect(x - 10, y - 9, 20, 4, color);
    p.rect(x - 12, y - 5, 24, 10, color);
    p.rect(x - 10, y + 5, 20, 4, color);
    p.rect(x - 7, y + 9, 14, 3, color);
}

// Night details are actual geometry, not a tint over the daytime postcard.
// Keep the sparse points broad enough to survive both integer scales.
inline void moonAndStars(Painter& p, int x, int y, uint16_t sky) {
    const uint16_t silver = rgb(211, 225, 219);
    static const uint16_t points[][2] = {
        {14, 8}, {46, 23}, {65, 9}, {117, 12}, {145, 30},
        {174, 8}, {205, 19}, {231, 5}, {304, 25}
    };
    for (const auto& point : points) p.rect(point[0], point[1], 2, 2, silver);
    p.rect(203, 18, 6, 2, silver);
    p.rect(205, 16, 2, 6, silver);
    disc(p, x, y, rgb(239, 234, 201));
    disc(p, x + 6, y - 5, sky);
}

// Shanghai shares this clipped Painter and the same day/night input as every
// other window view. The included file deliberately lives in this namespace.
#include "bund_scene.h"

inline void farm(Painter& p, bool night) {
    const uint16_t sky = night ? rgb(22, 31, 57) : rgb(243, 207, 165);
    const uint16_t cream = night ? rgb(161, 177, 172) : rgb(255, 236, 190);
    const uint16_t hill = night ? rgb(58, 80, 82) : rgb(155, 173, 128);
    const uint16_t hedge = night ? rgb(35, 61, 62) : rgb(104, 135, 99);
    const uint16_t ink = night ? rgb(28, 36, 46) : rgb(77, 62, 57);
    const uint16_t roof = night ? rgb(73, 53, 65) : rgb(134, 72, 62);
    const uint16_t red = night ? rgb(102, 65, 66) : rgb(185, 102, 75);
    const uint16_t soil = night ? rgb(34, 59, 53) : rgb(81, 105, 67);
    const uint16_t path = night ? rgb(100, 108, 94) : rgb(211, 181, 121);

    // Apricot morning, with a low sun outside the central title/pig silhouette.
    p.rect(0, 0, 320, 200, sky);
    p.rect(0, 29, 320, 29, night ? rgb(31, 44, 67) : rgb(249, 221, 176));
    p.rect(0, 58, 320, 33, night ? rgb(47, 61, 76) : rgb(246, 232, 189));
    if (night) {
        moonAndStars(p, 278, 16, sky);
    } else {
        disc(p, 278, 16, rgb(246, 190, 116));
        disc(p, 278, 14, rgb(255, 239, 180));
        cloud(p, 15, 5, 47, rgb(255, 240, 210), rgb(234, 206, 173));
        cloud(p, 207, 29, 41, cream, rgb(236, 212, 174));
        p.rect(116, 17, 29, 3, rgb(238, 196, 160));
        p.rect(139, 21, 24, 3, rgb(238, 196, 160));
    }

    // Broad stepped hills, rather than smooth/vector curves.
    p.rect(0, 62, 320, 34, hill);
    p.rect(0, 58, 29, 10, hill);
    p.rect(29, 53, 35, 15, hill);
    p.rect(64, 57, 34, 11, hill);
    p.rect(180, 58, 46, 12, hill);
    p.rect(226, 53, 39, 17, hill);
    p.rect(265, 57, 33, 13, hill);
    p.rect(298, 61, 22, 9, hill);
    p.rect(0, 78, 320, 23, hedge);
    for (int x = 3; x < 320; x += 23) {
        p.rect(x, 74 + (x / 23 % 3) * 2, 16, 7, hedge);
        p.rect(x + 4, 76, 8, 3, night ? rgb(55, 81, 66) : rgb(126, 151, 105));
    }

    // Ploughed green rows on the left; ripe ochre rows on the right.
    p.rect(0, 94, 320, 106, soil);
    p.rect(210, 90, 110, 110, night ? rgb(76, 80, 51) : rgb(170, 145, 71));
    for (int y = 100; y < 200; y += 12) {
        p.rect(0, y, 122, 3, night ? rgb(24, 43, 44) : rgb(54, 83, 57));
        p.rect(0, y + 3, 122, 2, night ? rgb(63, 85, 62) : rgb(132, 153, 86));
        p.rect(212, y - 5, 108, 3, night ? rgb(113, 116, 72) : rgb(220, 188, 98));
        p.rect(219, y - 2, 101, 2, night ? rgb(55, 65, 47) : rgb(138, 125, 64));
    }
    for (int y = 91; y < 200; y += 3) {
        const int half = 12 + (y - 91) * 3 / 5;
        p.rect(151 - half, y, half * 2, 3, night ? rgb(64, 77, 72) : rgb(162, 147, 99));
        p.rect(154 - half, y, half * 2 - 6, 3, path);
    }
    for (int i = 0; i < 6; ++i)
        p.rect(142 + (i % 3) * 12 - i * 3, 118 + i * 13, 6 + i, 2,
               night ? rgb(79, 91, 80) : rgb(186, 160, 110));

    // The barn sits in x61..115, between the shortcuts and the pig, not under a card.
    p.rect(66, 51, 44, 43, ink);
    p.rect(69, 54, 29, 37, red);
    p.rect(98, 54, 9, 37, night ? rgb(73, 49, 57) : rgb(149, 82, 67));
    for (int x = 71; x < 98; x += 7)
        p.rect(x, 56, 2, 35, night ? rgb(123, 79, 73) : rgb(202, 119, 85));
    for (int row = 0; row < 6; ++row)
        p.rect(81 - row * 4, 35 + row * 3, 14 + row * 8, 3, roof);
    p.rect(81, 35, 14, 2, night ? rgb(119, 88, 79) : rgb(194, 120, 82));
    p.rect(73, 41, 7, 3, night ? rgb(96, 65, 65) : rgb(174, 94, 69));
    p.rect(65, 47, 7, 3, night ? rgb(96, 65, 65) : rgb(174, 94, 69));
    p.rect(61, 53, 54, 3, ink);
    p.rect(65, 53, 46, 2, cream);
    p.rect(80, 59, 12, 9, cream);
    p.rect(82, 61, 8, 5, night ? rgb(255, 207, 124) : rgb(83, 86, 69));
    p.rect(85, 61, 2, 5, night ? rgb(105, 79, 67) : rgb(222, 205, 159));
    p.rect(78, 74, 23, 20, cream);
    p.rect(81, 77, 17, 17, night ? rgb(64, 48, 49) : rgb(120, 79, 61));
    for (int i = 0; i < 6; ++i) {
        p.rect(81 + i * 3, 77 + i * 3, 3, 2, cream);
        p.rect(96 - i * 3, 77 + i * 3, 3, 2, cream);
    }
    p.rect(88, 76, 2, 18, cream);
    p.rect(91, 84, 2, 2, ink);
    p.rect(65, 94, 48, 3, night ? rgb(49, 64, 54) : rgb(112, 113, 75));

    // A small orchard and a pale fence finish the postcard's two sides.
    p.rect(28, 42, 4, 44, night ? rgb(53, 54, 47) : rgb(110, 92, 64));
    p.rect(12, 35, 35, 15, night ? rgb(43, 68, 56) : rgb(118, 146, 91));
    p.rect(18, 28, 23, 26, night ? rgb(59, 82, 64) : rgb(144, 163, 103));
    p.rect(24, 25, 12, 8, night ? rgb(77, 99, 76) : rgb(159, 175, 111));
    p.rect(16, 42, 5, 4, night ? rgb(137, 91, 58) : rgb(215, 144, 83));
    p.rect(35, 35, 4, 4, night ? rgb(137, 91, 58) : rgb(215, 144, 83));
    for (int x = 184; x < 250; x += 20) {
        p.rect(x, 91, 4, 17, night ? rgb(97, 113, 100) : rgb(187, 180, 133));
        p.rect(x, 89, 4, 3, cream);
    }
    p.rect(184, 95, 64, 3, cream);
    p.rect(184, 103, 64, 3, night ? rgb(126, 141, 117) : rgb(219, 205, 153));
    for (int x = 65; x < 108; x += 17) {
        p.rect(x, 112, 2, 6, night ? rgb(79, 99, 66) : rgb(175, 181, 106));
        p.rect(x - 2, 114, 6, 2, night ? rgb(66, 86, 59) : rgb(151, 166, 94));
    }
    if (night) {
        // One working barn and a fence lantern, with fireflies over the rows.
        p.rect(207, 83, 2, 13, ink);
        p.rect(203, 87, 10, 10, roof);
        p.rect(205, 89, 6, 6, rgb(250, 201, 116));
        p.rect(199, 109, 21, 2, rgb(141, 130, 78));
        p.rect(42, 109, 3, 3, rgb(216, 228, 130));
        p.rect(102, 132, 3, 3, rgb(216, 228, 130));
        p.rect(242, 155, 3, 3, rgb(216, 228, 130));
    }
}

inline void coast(Painter& p, bool night) {
    const uint16_t sky = night ? rgb(24, 31, 61) : rgb(108, 187, 219);
    const uint16_t ink = night ? rgb(20, 33, 48) : rgb(65, 85, 94);
    const uint16_t star = rgb(205, 220, 202);
    const uint16_t wave = night ? rgb(72, 123, 137) : rgb(173, 224, 218);
    const uint16_t ivory = night ? rgb(204, 217, 201) : rgb(249, 243, 212);

    p.rect(0, 0, 320, 200, sky);
    p.rect(0, 38, 320, 30, night ? rgb(32, 44, 75) : rgb(153, 210, 229));
    p.rect(0, 68, 320, 17, night ? rgb(47, 64, 87) : rgb(202, 230, 224));
    static const uint16_t stars[][2] = {
        {12, 7}, {39, 25}, {69, 12}, {96, 29}, {117, 6}, {184, 10},
        {211, 28}, {235, 5}, {252, 36}, {306, 8}, {293, 44}, {168, 27},
        {73, 34}, {19, 46}, {229, 51}
    };
    if (night) {
        for (const auto& point : stars) p.rect(point[0], point[1], 2, 2, star);
        p.rect(69, 9, 2, 8, rgb(222, 232, 206));
        p.rect(66, 12, 8, 2, rgb(222, 232, 206));
        p.rect(184, 7, 2, 8, rgb(162, 190, 194));
        p.rect(181, 10, 8, 2, rgb(162, 190, 194));
        disc(p, 276, 18, rgb(239, 232, 189));
        disc(p, 283, 13, sky);

        // The beacon is lit only at night; no light cone or glowing glass by day.
        for (int y = 29; y < 69; y += 3) {
            const int distance = y < 49 ? 49 - y : y - 49;
            const int left = 89 + distance * 6;
            p.rect(left, y, 215 - left, 3, rgb(53, 66, 94));
        }
    } else {
        disc(p, 276, 18, rgb(255, 235, 164));
        cloud(p, 15, 7, 52, rgb(251, 248, 226), rgb(215, 234, 231));
        cloud(p, 155, 30, 54, rgb(251, 248, 226), rgb(215, 234, 231));
        // A daylight gull replaces the star field above the open sea.
        p.rect(226, 15, 6, 2, rgb(69, 114, 141));
        p.rect(232, 17, 4, 2, rgb(69, 114, 141));
        p.rect(236, 15, 6, 2, rgb(69, 114, 141));
    }
    const uint16_t headland = night ? rgb(29, 48, 64) : rgb(93, 145, 137);
    p.rect(245, 70, 75, 17, headland);
    p.rect(258, 65, 36, 8, headland);
    p.rect(271, 61, 15, 5, headland);
    p.rect(0, 80, 320, 120, night ? rgb(32, 65, 86) : rgb(58, 148, 177));
    p.rect(0, 80, 320, 2, night ? rgb(94, 130, 141) : rgb(190, 226, 220));
    p.rect(0, 86, 320, 29, night ? rgb(37, 76, 97) : rgb(66, 165, 186));
    p.rect(0, 115, 320, 85, night ? rgb(39, 82, 100) : rgb(60, 157, 172));
    for (int row = 0; row < 9; ++row) {
        const int y = 86 + row * 13;
        for (int col = 0; col < 8; ++col) {
            const int x = (col * 43 + row * 17) % 320;
            p.rect(x, y, 8 + (col + row) % 4 * 3, 2,
                   (col + row) % 3 == 0 ? wave :
                       (night ? rgb(48, 98, 117) : rgb(109, 193, 199)));
        }
    }
    p.rect(265, 86, 23, 2, night ? rgb(157, 173, 151) : rgb(235, 237, 191));
    p.rect(257, 95, 35, 2, night ? rgb(119, 151, 144) : rgb(219, 235, 191));
    p.rect(271, 104, 25, 2, night ? rgb(146, 166, 146) : rgb(230, 237, 196));
    p.rect(252, 116, 39, 2, night ? rgb(101, 143, 142) : rgb(188, 224, 201));
    p.rect(263, 128, 28, 2, night ? rgb(111, 152, 147) : rgb(203, 231, 203));
    p.rect(248, 144, 48, 2, night ? rgb(84, 131, 137) : rgb(160, 215, 199));
    p.rect(266, 159, 31, 2, night ? rgb(87, 134, 137) : rgb(170, 221, 204));

    // The lighthouse is kept entirely in the narrow scenery area left of the pig.
    const uint16_t cliff = night ? rgb(39, 48, 58) : rgb(107, 111, 105);
    const uint16_t cliffMark = night ? rgb(56, 65, 69) : rgb(139, 139, 122);
    p.rect(0, 101, 26, 99, cliff);
    p.rect(26, 105, 37, 95, cliff);
    p.rect(63, 110, 26, 90, cliff);
    p.rect(89, 119, 22, 81, cliff);
    p.rect(0, 99, 29, 4, night ? rgb(82, 103, 92) : rgb(143, 167, 115));
    p.rect(29, 103, 35, 4, night ? rgb(80, 105, 93) : rgb(133, 163, 111));
    p.rect(64, 108, 26, 4, night ? rgb(80, 105, 93) : rgb(133, 163, 111));
    p.rect(90, 117, 20, 4, night ? rgb(75, 98, 88) : rgb(123, 153, 106));
    p.rect(12, 120, 27, 4, night ? rgb(55, 61, 66) : rgb(133, 135, 117));
    p.rect(45, 137, 21, 3, cliffMark);
    p.rect(68, 121, 14, 3, night ? rgb(66, 73, 73) : rgb(154, 150, 129));
    p.rect(78, 160, 27, 4, cliffMark);
    p.rect(23, 178, 28, 3, cliffMark);
    p.rect(67, 100, 34, 5, night ? rgb(132, 137, 117) : rgb(184, 185, 148));
    p.rect(75, 51, 20, 49, ink);
    p.rect(78, 54, 14, 44, ivory);
    p.rect(88, 54, 4, 44, night ? rgb(141, 169, 166) : rgb(196, 214, 204));
    p.rect(76, 75, 18, 8, night ? rgb(170, 106, 104) : rgb(204, 117, 103));
    p.rect(88, 75, 4, 8, night ? rgb(123, 82, 89) : rgb(164, 93, 89));
    p.rect(81, 60, 5, 8, rgb(45, 73, 91));
    p.rect(82, 61, 2, 3, rgb(113, 151, 156));
    p.rect(82, 91, 5, 9, rgb(45, 64, 75));
    p.rect(73, 98, 24, 3, ivory);
    p.rect(75, 45, 20, 9, ink);
    p.rect(78, 47, 14, 5, night ? rgb(247, 210, 139) : rgb(101, 148, 166));
    p.rect(83, 46, 2, 7, rgb(90, 96, 88));
    p.rect(77, 39, 16, 3, rgb(138, 85, 91));
    p.rect(73, 42, 24, 3, ink);
    p.rect(79, 38, 12, 2, rgb(176, 111, 106));
    p.rect(83, 34, 3, 4, ink);
    p.rect(72, 54, 26, 2, rgb(160, 182, 171));
    p.rect(72, 56, 2, 3, rgb(119, 145, 145));
    p.rect(96, 56, 2, 3, rgb(119, 145, 145));

    // A tiny passing sail and reed tips give scale without competing with the pet.
    p.rect(200, 70, 2, 20, night ? rgb(151, 164, 159) : rgb(126, 122, 97));
    for (int row = 0; row < 5; ++row)
        p.rect(198 - row * 2, 72 + row * 3, 2 + row * 2, 3,
               night ? rgb(167, 191, 183) : rgb(250, 239, 203));
    p.rect(188, 90, 28, 3, night ? rgb(153, 106, 100) : rgb(193, 113, 88));
    p.rect(192, 93, 20, 3, night ? rgb(68, 69, 79) : rgb(109, 103, 98));
    p.rect(188, 98, 31, 2, wave);
    for (int x = 38; x < 106; x += 24) {
        p.rect(x, 102 + (x / 24) * 4, 2, 9, rgb(121, 141, 115));
        p.rect(x - 3, 105 + (x / 24) * 4, 3, 2, rgb(121, 141, 115));
    }
}

inline void snowFir(Painter& p, int x, int y, int scale, bool night) {
    const uint16_t needles = night ? rgb(26, 55, 77) : rgb(39, 91, 103);
    const uint16_t shade = night ? rgb(20, 40, 62) : rgb(32, 70, 86);
    const uint16_t snow = night ? rgb(156, 190, 213) : rgb(236, 249, 243);

    p.rect(x - scale, y + 15 * scale, 3 * scale, 17 * scale,
           night ? rgb(45, 65, 83) : rgb(80, 99, 107));
    p.rect(x + scale, y + 26 * scale, scale, 6 * scale, shade);
    // Three overlapping, stepped boughs keep their silhouette at 40% scale.
    for (int tier = 0; tier < 3; ++tier) {
        const int top = y + tier * 8 * scale;
        const int half = (2 + tier * 2) * scale;
        p.rect(x - half, top, half * 2, 3 * scale, needles);
        p.rect(x - half - 2 * scale, top + 3 * scale, half * 2 + 4 * scale, 3 * scale, needles);
        p.rect(x - half - 4 * scale, top + 6 * scale, half * 2 + 8 * scale, 3 * scale, shade);
        p.rect(x - half, top, half * 2 - scale, 2 * scale, snow);
        p.rect(x - half - 2 * scale, top + 3 * scale, half + 3 * scale, 2 * scale,
               night ? rgb(116, 154, 186) : rgb(193, 222, 225));
        p.rect(x - half + scale, top + 6 * scale, half, scale,
               night ? rgb(50, 86, 113) : rgb(76, 134, 141));
    }
}

inline void snow(Painter& p, bool night) {
    const uint16_t sky = night ? rgb(23, 35, 66) : rgb(151, 192, 217);
    const uint16_t powder = night ? rgb(135, 169, 200) : rgb(226, 241, 241);
    const uint16_t ice = night ? rgb(89, 127, 169) : rgb(178, 212, 227);

    p.rect(0, 0, 320, 200, sky);
    p.rect(0, 29, 320, 30, night ? rgb(34, 51, 86) : rgb(179, 211, 228));
    p.rect(0, 59, 320, 38, night ? rgb(60, 83, 117) : rgb(206, 228, 235));
    if (night) {
        moonAndStars(p, 277, 15, sky);
    } else {
        disc(p, 277, 17, rgb(224, 235, 226));
        disc(p, 277, 15, rgb(255, 244, 202));
        cloud(p, 15, 8, 47, rgb(231, 241, 241), rgb(194, 218, 231));
        cloud(p, 196, 24, 41, rgb(228, 239, 240), rgb(194, 218, 231));
    }

    // Blue-grey peaks sit behind a lower tree line, leaving the pig's sky quiet.
    static const int peaks[][3] = {{29, 41, 42}, {156, 28, 55}, {260, 36, 48}};
    p.rect(0, 81, 320, 23, night ? rgb(62, 91, 129) : rgb(137, 175, 198));
    for (const auto& peak : peaks) {
        for (int row = 0; row < peak[2]; row += 5) {
            const int half = 5 + row * 6 / 5;
            p.rect(peak[0] - half, peak[1] + row, half * 2, 5,
                   night ? rgb(73, 104, 144) : rgb(146, 182, 205));
        }
        p.rect(peak[0] - 5, peak[1], 10, 5, powder);
        p.rect(peak[0] - 11, peak[1] + 5, 22, 5, powder);
        p.rect(peak[0] - 16, peak[1] + 10, 15, 4,
               night ? rgb(121, 159, 194) : rgb(210, 230, 236));
        p.rect(peak[0] + 1, peak[1] + 10, 14, 7, ice);
    }
    for (int i = 0; i < 10; ++i) {
        const int x = 7 + i * 34;
        const int y = 67 + i % 3 * 3;
        p.rect(x - 3, y, 6, 6, night ? rgb(43, 79, 107) : rgb(113, 159, 177));
        p.rect(x - 7, y + 6, 14, 7, night ? rgb(43, 79, 107) : rgb(113, 159, 177));
        p.rect(x - 11, y + 13, 22, 8, night ? rgb(36, 68, 96) : rgb(104, 149, 166));
    }

    p.rect(0, 94, 320, 106, powder);
    p.rect(0, 91, 68, 8, powder);
    p.rect(58, 96, 117, 9, night ? rgb(108, 147, 183) : rgb(205, 227, 234));
    p.rect(191, 90, 129, 11, powder);
    p.rect(232, 87, 64, 5, powder);
    p.rect(0, 110, 320, 90, night ? rgb(163, 190, 211) : rgb(238, 247, 244));
    // An icy winding track only opens up in the postcard's extra foreground.
    for (int y = 104; y < 200; y += 6) {
        const int bend = (y - 104) / 3;
        const int half = 5 + (y - 104) / 5;
        p.rect(170 - bend - half, y, half * 2, 6,
               night ? rgb(82, 124, 166) : rgb(182, 214, 227));
        p.rect(173 - bend - half, y, half * 2 - 3, 3,
               night ? rgb(123, 161, 194) : rgb(208, 232, 237));
    }

    snowFir(p, 20, 39, 2, night);
    snowFir(p, 286, 46, 2, night);
    // The lit boughs at x65..105 remain exposed between shortcuts and the pig.
    snowFir(p, 108, 59, 1, night);
    p.rect(62, 103, 53, 4, night ? rgb(87, 125, 162) : rgb(181, 211, 223));
    snowFir(p, 85, 32, 2, night);
    p.rect(79, 96, 17, 3, powder);
    p.rect(67, 102, 36, 3, night ? rgb(180, 204, 219) : rgb(249, 251, 243));
    p.rect(12, 110, 37, 3, night ? rgb(122, 159, 190) : rgb(214, 233, 238));
    p.rect(253, 115, 47, 3, night ? rgb(115, 153, 188) : rgb(210, 231, 236));
    p.rect(46, 145, 53, 3, night ? rgb(108, 147, 181) : rgb(205, 229, 235));
    p.rect(214, 163, 69, 3, night ? rgb(116, 151, 186) : rgb(207, 230, 236));
    p.rect(31, 183, 43, 3, night ? rgb(128, 163, 194) : rgb(216, 235, 239));
    // Fixed, sparse snowflakes: no animation state or frame-dependent work.
    static const uint16_t flakes[][2] = {
        {8, 28}, {49, 5}, {69, 24}, {116, 12}, {191, 6}, {240, 17},
        {306, 35}, {53, 86}, {122, 96}, {199, 81}, {247, 58}, {300, 102}
    };
    for (const auto& flake : flakes)
        p.rect(flake[0], flake[1], 2, 2, night ? rgb(189, 211, 226) : rgb(244, 250, 248));
    if (night) {
        // A trail lantern warms a small patch of blue snow, not the whole forest.
        p.rect(218, 106, 27, 3, rgb(170, 164, 142));
        p.rect(229, 89, 3, 18, rgb(40, 56, 75));
        p.rect(225, 88, 11, 11, rgb(73, 71, 81));
        p.rect(227, 90, 7, 7, rgb(255, 210, 131));
        p.rect(224, 86, 13, 3, rgb(40, 56, 75));
    }
}

inline void meadow(Painter& p, bool night) {
    const uint16_t sky = night ? rgb(25, 36, 68) : rgb(106, 185, 220);
    const uint16_t cloudLight = rgb(250, 248, 224);
    const uint16_t farHill = night ? rgb(54, 83, 84) : rgb(140, 183, 128);
    const uint16_t grass = night ? rgb(36, 69, 61) : rgb(105, 159, 89);
    const uint16_t white = night ? rgb(179, 196, 185) : rgb(250, 239, 202);
    const uint16_t ink = night ? rgb(31, 49, 56) : rgb(69, 99, 88);

    p.rect(0, 0, 320, 200, sky);
    p.rect(0, 32, 320, 29, night ? rgb(35, 54, 82) : rgb(140, 204, 228));
    p.rect(0, 61, 320, 35, night ? rgb(53, 75, 92) : rgb(187, 222, 222));
    if (night) {
        moonAndStars(p, 276, 14, sky);
    } else {
        disc(p, 276, 16, rgb(255, 220, 124));
        disc(p, 276, 14, rgb(255, 239, 164));
        cloud(p, 13, 7, 56, cloudLight, rgb(212, 233, 228));
        cloud(p, 197, 26, 47, cloudLight, rgb(214, 234, 227));
        cloud(p, 108, 4, 35, rgb(232, 243, 230), rgb(200, 225, 226));
    }

    p.rect(0, 66, 320, 39, farHill);
    p.rect(0, 59, 38, 14, farHill);
    p.rect(38, 55, 44, 18, farHill);
    p.rect(82, 61, 34, 12, farHill);
    p.rect(198, 60, 36, 13, farHill);
    p.rect(234, 53, 46, 20, farHill);
    p.rect(280, 58, 40, 15, farHill);
    p.rect(0, 83, 320, 117, grass);
    const uint16_t slope = night ? rgb(46, 81, 68) : rgb(117, 171, 103);
    p.rect(0, 77, 50, 12, slope);
    p.rect(50, 82, 48, 10, slope);
    p.rect(98, 88, 63, 10, slope);
    p.rect(218, 79, 54, 14, slope);
    p.rect(272, 75, 48, 18, slope);
    p.rect(0, 116, 320, 84, night ? rgb(47, 83, 62) : rgb(122, 174, 94));
    p.rect(0, 145, 125, 55, night ? rgb(57, 93, 68) : rgb(140, 185, 104));
    p.rect(236, 135, 84, 65, night ? rgb(57, 93, 66) : rgb(141, 185, 102));

    // A blue brook traces the low pasture, away from the central silhouette.
    for (int y = 90; y < 200; y += 6) {
        const int bend = (y - 90) / 3;
        const int width = 7 + (y - 90) / 4;
        p.rect(232 - bend, y, width + 5, 6, night ? rgb(72, 99, 76) : rgb(174, 193, 123));
        p.rect(234 - bend, y, width, 6, night ? rgb(42, 98, 122) : rgb(103, 177, 190));
        if (y % 12 == 6)
            p.rect(236 - bend, y, width - 2, 2, night ? rgb(121, 165, 171) : rgb(178, 219, 214));
    }

    // Ivory windmill: large blades and a tapered tower read in both renderers.
    p.rect(72, 99, 33, 4, night ? rgb(29, 58, 49) : rgb(86, 135, 80));
    for (int row = 0; row < 7; ++row) {
        p.rect(81 - row, 57 + row * 6, 14 + row * 2, 6, white);
        p.rect(90, 57 + row * 6, 5 + row, 6, night ? rgb(108, 137, 138) : rgb(191, 196, 166));
    }
    p.rect(79, 55, 18, 5, night ? rgb(66, 67, 65) : rgb(140, 98, 78));
    p.rect(83, 51, 10, 4, night ? rgb(91, 80, 64) : rgb(165, 116, 80));
    p.rect(84, 90, 8, 10, ink);
    p.rect(83, 71, 5, 7, ink);
    p.rect(84, 72, 2, 3, night ? rgb(251, 208, 132) : rgb(152, 202, 200));
    // Four diagonal sails use broad pixel steps, rather than a thin line.
    for (int i = 0; i < 6; ++i) {
        p.rect(88 + i * 3, 51 - i * 3, 5, 5, white);
        p.rect(85 - i * 3, 54 + i * 3, 5, 5, white);
        p.rect(85 - i * 3, 51 - i * 3, 5, 5, white);
        p.rect(88 + i * 3, 54 + i * 3, 5, 5, white);
    }
    p.rect(86, 52, 6, 6, ink);
    p.rect(87, 53, 3, 3, night ? rgb(131, 132, 102) : rgb(224, 181, 104));
    p.rect(69, 35, 5, 3, white);
    p.rect(104, 35, 4, 3, white);

    // A low fence and small flower islands complete the postcard foreground.
    p.rect(0, 105, 62, 3, night ? rgb(114, 140, 122) : rgb(209, 206, 155));
    p.rect(0, 112, 62, 3, night ? rgb(98, 121, 105) : rgb(195, 192, 139));
    for (int x = 10; x < 64; x += 20) p.rect(x, 101, 3, 18, white);
    p.rect(255, 98, 65, 3, night ? rgb(122, 145, 127) : rgb(219, 213, 161));
    for (int x = 258; x < 320; x += 21) p.rect(x, 95, 3, 18, white);
    static const uint16_t flowers[][2] = {
        {17, 130}, {33, 137}, {60, 119}, {73, 147}, {93, 128},
        {24, 172}, {48, 183}, {91, 173}, {111, 154}, {285, 127},
        {267, 148}, {304, 157}, {254, 180}, {283, 188}
    };
    for (int i = 0; i < 14; ++i) {
        const int x = flowers[i][0], y = flowers[i][1];
        const uint16_t petals = i % 3 == 0 ?
            (night ? rgb(141, 117, 132) : rgb(235, 172, 160)) : white;
        p.rect(x, y, 2, 6, night ? rgb(32, 66, 52) : rgb(75, 131, 76));
        p.rect(x - 2, y - 3, 6, 5, petals);
        p.rect(x, y - 4, 2, 7, petals);
        p.rect(x, y - 1, 2, 2, night ? rgb(151, 145, 86) : rgb(237, 190, 84));
    }
    for (int i = 0; i < 11; ++i) {
        const int x = 9 + i * 29, y = 117 + i % 4 * 19;
        p.rect(x, y, 2, 6, night ? rgb(39, 76, 54) : rgb(84, 145, 79));
        p.rect(x - 3, y + 2, 3, 2, night ? rgb(39, 76, 54) : rgb(84, 145, 79));
    }
    if (night) {
        // Fireflies gather at the stream; their low lights are not sky stars.
        p.rect(131, 113, 3, 3, rgb(226, 232, 141));
        p.rect(248, 116, 3, 3, rgb(226, 232, 141));
        p.rect(208, 153, 3, 3, rgb(226, 232, 141));
        p.rect(109, 165, 3, 3, rgb(226, 232, 141));
        p.rect(220, 182, 3, 3, rgb(226, 232, 141));
    } else {
        // Distant swallows give the sunny pasture its daytime activity.
        p.rect(180, 12, 4, 2, rgb(87, 135, 156));
        p.rect(184, 14, 3, 2, rgb(87, 135, 156));
        p.rect(187, 12, 4, 2, rgb(87, 135, 156));
    }
}

inline void canyonCactus(Painter& p, int x, int y, int height, bool night) {
    const uint16_t green = night ? rgb(34, 60, 68) : rgb(79, 123, 101);
    p.rect(x, y, 7, height, green);
    p.rect(x + 2, y - 3, 3, 3, green);
    p.rect(x - 7, y + 6, 4, 13, green);
    p.rect(x - 4, y + 16, 7, 4, green);
    p.rect(x + 10, y + 3, 4, 10, green);
    p.rect(x + 5, y + 10, 8, 4, green);
    p.rect(x + 1, y + 2, 2, height - 3, night ? rgb(66, 94, 91) : rgb(132, 164, 116));
    p.rect(x + 5, y + 3, 2, height - 3, night ? rgb(24, 44, 57) : rgb(53, 97, 90));
}

inline void canyon(Painter& p, bool night) {
    const uint16_t sky = night ? rgb(30, 28, 59) : rgb(222, 166, 144);
    const uint16_t farRock = night ? rgb(69, 67, 99) : rgb(168, 126, 135);
    const uint16_t sand = night ? rgb(105, 91, 107) : rgb(211, 156, 110);
    const uint16_t rock = night ? rgb(100, 66, 87) : rgb(178, 99, 82);
    const uint16_t shade = night ? rgb(53, 43, 66) : rgb(131, 77, 82);
    const uint16_t light = night ? rgb(153, 121, 134) : rgb(237, 170, 113);

    p.rect(0, 0, 320, 200, sky);
    p.rect(0, 31, 320, 30, night ? rgb(47, 41, 75) : rgb(235, 184, 150));
    p.rect(0, 61, 320, 38, night ? rgb(70, 58, 88) : rgb(243, 199, 159));
    if (night) {
        moonAndStars(p, 276, 15, sky);
        // A short meteor reads above the mesas, even in the small home pane.
        p.rect(148, 16, 9, 2, rgb(109, 130, 155));
        p.rect(156, 18, 7, 2, rgb(166, 185, 197));
        p.rect(162, 20, 4, 3, rgb(234, 235, 208));
    } else {
        disc(p, 276, 17, rgb(249, 218, 163));
        disc(p, 276, 15, rgb(255, 236, 188));
        p.rect(13, 12, 42, 3, rgb(236, 187, 162));
        p.rect(20, 15, 55, 3, rgb(236, 187, 162));
        p.rect(189, 27, 40, 3, rgb(246, 205, 170));
        p.rect(211, 30, 33, 3, rgb(246, 205, 170));
    }

    // Layered flat-topped mesas establish a different, dry silhouette.
    p.rect(0, 76, 320, 35, farRock);
    p.rect(0, 57, 31, 22, farRock);
    p.rect(8, 51, 18, 6, farRock);
    p.rect(108, 63, 58, 21, farRock);
    p.rect(116, 56, 41, 8, farRock);
    p.rect(179, 70, 33, 14, farRock);
    p.rect(222, 60, 80, 26, farRock);
    p.rect(236, 49, 51, 12, farRock);
    p.rect(243, 46, 39, 4, night ? rgb(92, 83, 113) : rgb(185, 139, 137));
    p.rect(232, 64, 64, 3, night ? rgb(95, 85, 114) : rgb(190, 142, 137));
    p.rect(117, 66, 41, 3, night ? rgb(94, 84, 114) : rgb(189, 141, 138));
    p.rect(0, 91, 320, 109, sand);
    const uint16_t bank = night ? rgb(85, 74, 94) : rgb(195, 137, 107);
    p.rect(0, 89, 52, 7, bank);
    p.rect(186, 87, 134, 12, bank);
    p.rect(0, 123, 320, 77, night ? rgb(115, 102, 116) : rgb(223, 167, 114));
    p.rect(0, 165, 320, 35, night ? rgb(124, 115, 129) : rgb(231, 180, 124));

    // The ravine widens only below the pet, with a muted turquoise river.
    for (int y = 105; y < 200; y += 5) {
        const int half = 7 + (y - 105) / 3;
        const int bend = (y - 105) / 4;
        p.rect(173 - bend - half, y, half * 2, 5, shade);
        p.rect(176 - bend - half, y, half * 2 - 7, 5,
               night ? rgb(35, 67, 86) : rgb(91, 116, 116));
        if (y % 15 == 0)
            p.rect(177 - bend - half, y, half + 1, 2,
                   night ? rgb(87, 120, 139) : rgb(146, 166, 150));
    }

    // A natural rock arch occupies the same exposed x61..115 scenery window.
    p.rect(61, 106, 56, 4, night ? rgb(82, 66, 83) : rgb(183, 127, 99));
    p.rect(74, 34, 23, 7, rock);
    p.rect(67, 41, 38, 9, rock);
    p.rect(63, 50, 48, 19, rock);
    p.rect(66, 69, 42, 16, rock);
    p.rect(63, 85, 48, 22, rock);
    p.rect(66, 47, 42, 4, light);
    p.rect(76, 34, 19, 3, light);
    p.rect(69, 54, 34, 3, night ? rgb(125, 87, 109) : rgb(209, 131, 95));
    p.rect(64, 63, 45, 4, night ? rgb(137, 103, 119) : rgb(223, 148, 103));
    p.rect(69, 72, 38, 3, shade);
    p.rect(64, 87, 47, 4, night ? rgb(142, 108, 121) : rgb(229, 153, 104));
    p.rect(66, 99, 43, 3, night ? rgb(123, 83, 101) : rgb(207, 125, 90));
    p.rect(100, 52, 8, 18, shade);
    p.rect(101, 80, 7, 24, shade);
    p.rect(67, 78, 4, 7, light);
    // Stepped opening and dark inner rim; its lower edge meets the sandy floor.
    p.rect(81, 73, 12, 5, shade);
    p.rect(77, 78, 20, 29, shade);
    p.rect(82, 77, 10, 5, bank);
    p.rect(81, 82, 13, 25, sand);
    p.rect(78, 103, 18, 4, sand);
    p.rect(64, 107, 13, 3, light);
    p.rect(97, 107, 17, 3, light);

    canyonCactus(p, 191, 76, 27, night);
    canyonCactus(p, 30, 99, 34, night);
    canyonCactus(p, 278, 133, 36, night);
    p.rect(187, 102, 17, 3, night ? rgb(83, 77, 91) : rgb(183, 137, 101));
    p.rect(20, 132, 25, 4, night ? rgb(94, 87, 101) : rgb(197, 150, 105));
    p.rect(267, 169, 32, 4, night ? rgb(95, 86, 99) : rgb(198, 149, 102));
    // Sedimentary ledges and sparse pebbles, not per-pixel noise.
    p.rect(4, 153, 56, 5, night ? rgb(106, 74, 93) : rgb(191, 117, 84));
    p.rect(11, 148, 34, 5, night ? rgb(125, 94, 106) : rgb(209, 139, 95));
    p.rect(4, 152, 47, 2, light);
    p.rect(237, 190, 69, 5, night ? rgb(100, 70, 91) : rgb(186, 112, 84));
    p.rect(250, 185, 41, 5, night ? rgb(125, 94, 106) : rgb(209, 139, 95));
    p.rect(241, 189, 58, 2, light);
    for (int i = 0; i < 10; ++i) {
        const int x = 9 + i * 31, y = 115 + i % 4 * 18;
        p.rect(x, y, 5 + i % 3 * 2, 2, night ? rgb(88, 74, 91) : rgb(185, 132, 101));
        p.rect(x + 2, y - 2, 3, 2, night ? rgb(152, 125, 135) : rgb(239, 187, 130));
    }
    if (night) {
        // A small campsite glows inside the arch, instead of recolouring it all.
        p.rect(79, 104, 20, 3, rgb(161, 103, 87));
        p.rect(82, 102, 13, 2, rgb(223, 140, 86));
        p.rect(85, 97, 6, 6, rgb(252, 190, 107));
        p.rect(87, 94, 3, 6, rgb(255, 223, 148));
    }
}

inline void sakuraCrown(Painter& p, int x, int y, int width, bool night) {
    const uint16_t shade = night ? rgb(79, 64, 103) : rgb(189, 113, 144);
    const uint16_t pink = night ? rgb(133, 115, 155) : rgb(233, 157, 177);
    const uint16_t light = night ? rgb(188, 177, 201) : rgb(255, 207, 211);
    p.rect(x + 8, y, width - 16, 6, pink);
    p.rect(x, y + 6, width, 15, shade);
    p.rect(x + 4, y + 3, width - 8, 15, pink);
    p.rect(x + 9, y + 2, width / 3, 6, light);
    p.rect(x + 2, y + 10, width / 4, 5, light);
    p.rect(x + width / 2, y + 16, width / 3, 7, pink);
    p.rect(x + width - 14, y + 7, 6, 4, light);
    p.rect(x + 14, y + 17, 4, 4, night ? rgb(164, 145, 182) : rgb(248, 184, 196));
}

inline void sakura(Painter& p, bool night) {
    const uint16_t sky = night ? rgb(29, 32, 64) : rgb(186, 206, 219);
    const uint16_t mist = night ? rgb(71, 69, 103) : rgb(220, 218, 224);
    const uint16_t bark = night ? rgb(43, 38, 58) : rgb(100, 76, 91);
    const uint16_t moss = night ? rgb(43, 75, 75) : rgb(111, 151, 127);
    const uint16_t pale = night ? rgb(170, 167, 182) : rgb(246, 224, 205);
    const uint16_t water = night ? rgb(38, 80, 112) : rgb(104, 166, 177);
    const uint16_t bridge = night ? rgb(91, 44, 63) : rgb(161, 76, 79);
    const uint16_t rail = night ? rgb(153, 101, 113) : rgb(231, 149, 123);

    p.rect(0, 0, 320, 200, sky);
    p.rect(0, 35, 320, 36, night ? rgb(48, 48, 83) : rgb(207, 212, 223));
    p.rect(0, 71, 320, 33, mist);
    if (night) {
        moonAndStars(p, 238, 20, sky);
    } else {
        disc(p, 238, 23, rgb(255, 230, 199));
        cloud(p, 112, 15, 54, rgb(244, 234, 228), rgb(221, 220, 227));
        cloud(p, 263, 47, 45, rgb(244, 234, 228), mist);
    }
    // Distant lilac ridges and a small tea pavilion give the stream depth.
    for (int row = 0; row < 8; ++row) {
        p.rect(155 - row * 11, 47 + row * 5, 19 + row * 22, 5,
               night ? rgb(71, 78, 109) : rgb(158, 172, 189));
        p.rect(47 - row * 9, 62 + row * 4, 12 + row * 18, 4,
               night ? rgb(84, 87, 118) : rgb(178, 184, 198));
    }
    p.rect(0, 88, 320, 112, moss);
    p.rect(0, 101, 320, 99, night ? rgb(54, 87, 78) : rgb(128, 166, 132));
    p.rect(222, 78, 75, 16, night ? rgb(61, 79, 87) : rgb(143, 160, 153));
    p.rect(251, 67, 30, 24, pale);
    p.rect(255, 72, 6, 19, bark);
    p.rect(270, 72, 6, 19, bark);
    p.rect(261, 73, 8, 13, night ? rgb(249, 203, 134) : rgb(156, 169, 160));
    for (int row = 0; row < 4; ++row)
        p.rect(261 - row * 6, 55 + row * 4, 10 + row * 12, 4,
               night ? rgb(44, 53, 76) : rgb(98, 111, 127));
    p.rect(242, 70, 47, 3, night ? rgb(31, 44, 65) : rgb(77, 93, 110));
    p.rect(247, 91, 39, 3, pale);

    // A broad S-shaped creek, not a straight blue stripe. Each bank remains
    // stepped at both 35% and 40% scale; the pale water is never a room colour.
    for (int y = 92; y < 200; y += 4) {
        const int bend = y < 144 ? (y - 92) / 2 : 26 - (y - 144) / 3;
        const int center = 203 - bend;
        const int half = 10 + (y - 92) * 2 / 5;
        p.rect(center - half - 5, y, half * 2 + 10, 4,
               night ? rgb(100, 111, 111) : rgb(205, 201, 168));
        p.rect(center - half, y, half * 2, 4, water);
        p.rect(center - half + 3, y, half / 2, 2,
               night ? rgb(78, 128, 151) : rgb(148, 194, 196));
    }
    for (int i = 0; i < 9; ++i) {
        const int x = 180 + i % 3 * 15, y = 105 + i * 10;
        p.rect(x, y, 11 + i % 2 * 9, 2, night ? rgb(130, 163, 176) : rgb(189, 219, 210));
    }

    // The bridge's open underside leaves the creek visible. Paired rails and
    // stepped deck stones make one legible arch instead of a solid red block.
    static const int deckY[] = {127, 118, 112, 109, 112, 118, 127};
    for (int i = 0; i < 7; ++i) {
        const int x = 99 + i * 18, y = deckY[i];
        p.rect(x, y, 19, 7, bridge);
        p.rect(x, y, 19, 2, pale);
        p.rect(x + 1, y - 16, 3, 16, bridge);
        p.rect(x, y - 17, 20, 3, rail);
        p.rect(x + 2, y - 18, 2, 18, rail);
        p.rect(x + 6, y + 3, 8, 2, night ? rgb(114, 70, 81) : rgb(190, 106, 94));
    }
    p.rect(96, 130, 12, 10, night ? rgb(57, 60, 77) : rgb(126, 108, 103));
    p.rect(219, 130, 12, 10, night ? rgb(57, 60, 77) : rgb(126, 108, 103));
    p.rect(94, 138, 18, 3, night ? rgb(115, 119, 128) : rgb(209, 192, 163));
    p.rect(218, 138, 18, 3, night ? rgb(115, 119, 128) : rgb(209, 192, 163));

    // Two asymmetrical cherry trees frame, but do not hide, the bridge.
    p.rect(37, 41, 9, 110, bark);
    p.rect(40, 55, 3, 92, night ? rgb(83, 63, 82) : rgb(148, 106, 109));
    p.rect(28, 49, 13, 7, bark);
    p.rect(22, 34, 6, 21, bark);
    p.rect(45, 61, 16, 6, bark);
    p.rect(57, 37, 6, 30, bark);
    p.rect(64, 37, 15, 5, bark);
    p.rect(32, 146, 21, 7, night ? rgb(31, 60, 63) : rgb(87, 127, 111));
    sakuraCrown(p, -8, 15, 55, night);
    sakuraCrown(p, 19, 8, 58, night);
    sakuraCrown(p, 48, 22, 48, night);
    sakuraCrown(p, 4, 38, 47, night);
    sakuraCrown(p, 52, 46, 43, night);
    p.rect(285, 68, 7, 97, bark);
    p.rect(272, 76, 17, 6, bark);
    p.rect(270, 55, 5, 26, bark);
    p.rect(289, 93, 20, 6, bark);
    p.rect(303, 69, 5, 29, bark);
    p.rect(287, 89, 2, 71, night ? rgb(83, 63, 82) : rgb(148, 106, 109));
    sakuraCrown(p, 249, 39, 51, night);
    sakuraCrown(p, 281, 53, 50, night);
    sakuraCrown(p, 263, 65, 46, night);

    // Mossy stones, iris leaves and a few fallen petals finish the near bank.
    static const int stones[][2] = {{72, 155}, {103, 177}, {256, 171}, {278, 188}};
    for (const auto& s : stones) {
        p.rect(s[0], s[1], 21, 9, night ? rgb(59, 76, 86) : rgb(125, 142, 138));
        p.rect(s[0] + 3, s[1] - 3, 14, 4, night ? rgb(102, 119, 121) : rgb(182, 188, 169));
        p.rect(s[0] + 2, s[1], 10, 3, moss);
    }
    for (int i = 0; i < 13; ++i) {
        const int x = 11 + i * 23, y = 153 + i % 4 * 11;
        p.rect(x, y, 5, 2, night ? rgb(167, 151, 183) : rgb(250, 195, 204));
        if (i % 3 == 0) {
            p.rect(x + 1, y - 11, 2, 10, night ? rgb(30, 61, 64) : rgb(76, 124, 111));
            p.rect(x - 2, y - 12, 6, 4, night ? rgb(109, 103, 151) : rgb(184, 159, 200));
        }
    }
    const uint16_t petal = night ? rgb(178, 163, 191) : rgb(249, 202, 210);
    p.rect(119, 62, 4, 2, petal);
    p.rect(102, 78, 3, 3, petal);
    p.rect(230, 84, 4, 2, petal);
    if (night) {
        // Paired paper lanterns flank the bridge and cast small warm ripples.
        for (int x : {102, 222}) {
            p.rect(x, 102, 2, 24, bark);
            p.rect(x - 4, 102, 10, 12, bridge);
            p.rect(x - 2, 104, 6, 8, rgb(255, 211, 144));
            p.rect(x - 5, 100, 12, 3, bark);
        }
        p.rect(190, 151, 18, 2, rgb(194, 162, 127));
        p.rect(186, 159, 25, 2, rgb(156, 139, 124));
        p.rect(192, 168, 17, 2, rgb(139, 130, 124));
    }
}

inline void lakeFir(Painter& p, int x, int y, int size, bool night) {
    const uint16_t dark = night ? rgb(19, 49, 66) : rgb(49, 104, 108);
    p.rect(x - size, y + size * 15, size * 2, size * 18,
           night ? rgb(40, 66, 80) : rgb(95, 117, 116));
    for (int tier = 0; tier < 4; ++tier) {
        const int half = size * (3 + tier * 2), top = y + tier * size * 7;
        p.rect(x - half, top, half * 2, size * 3, dark);
        p.rect(x - half - size * 2, top + size * 3,
               half * 2 + size * 4, size * 3, dark);
        p.rect(x - half + size, top, half, size, night ? rgb(91, 141, 150) : rgb(151, 194, 185));
    }
}

inline void aurora(Painter& p, bool night) {
    const uint16_t sky = night ? rgb(23, 30, 61) : rgb(116, 184, 217);
    const uint16_t lake = night ? rgb(29, 66, 88) : rgb(57, 139, 170);
    const uint16_t ice = night ? rgb(184, 217, 222) : rgb(237, 246, 237);
    const uint16_t mint = rgb(128, 222, 189);
    const uint16_t ridge = night ? rgb(60, 91, 124) : rgb(117, 164, 187);
    p.rect(0, 0, 320, 200, sky);
    p.rect(0, 31, 320, 36, night ? rgb(28, 43, 76) : rgb(157, 208, 227));
    p.rect(0, 67, 320, 46, night ? rgb(43, 64, 92) : rgb(204, 231, 234));
    static const uint16_t stars[][2] = {
        {12, 12}, {36, 30}, {65, 7}, {108, 22}, {137, 8}, {173, 19},
        {213, 6}, {249, 23}, {282, 8}, {307, 33}, {18, 65}, {293, 59}
    };
    if (night) {
        for (const auto& star : stars) p.rect(star[0], star[1], 2, 2, ice);
        p.rect(64, 5, 2, 7, ice);
        p.rect(61, 8, 8, 2, ice);
        // Broad folded ribbons retain the original night art. Their reflected
        // mint and violet bands below are also absent from the daytime lake.
        static const uint8_t ribbonTop[] = {13, 16, 21, 25, 29, 31, 31, 28, 22, 16, 11, 8,
                                            7, 10, 15, 22, 28, 31, 29, 25, 19, 14, 12, 14};
        for (int i = 0; i < 24; ++i) {
            const int x = 14 + i * 12, top = ribbonTop[i];
            p.rect(x, top, 12, 20, rgb(43, 82, 102));
            p.rect(x, top + 13, 12, 16, rgb(48, 112, 120));
            p.rect(x, top + 24, 12, 10, rgb(63, 155, 145));
            p.rect(x, top + 31, 12, 4, mint);
            p.rect(x + 3, top + 8, 3, 18, rgb(57, 119, 124));
        }
        for (int i = 0; i < 14; ++i) {
            const int top = 5 + (i < 6 ? 6 - i : i - 6) * 2;
            p.rect(123 + i * 11, top, 11, 13, rgb(68, 65, 111));
            p.rect(123 + i * 11, top + 11, 11, 4, rgb(139, 119, 164));
        }
        disc(p, 277, 45, rgb(224, 232, 216));
        disc(p, 282, 40, rgb(43, 64, 92));
    } else {
        disc(p, 278, 18, rgb(255, 237, 184));
        cloud(p, 13, 10, 61, rgb(246, 249, 238), rgb(213, 231, 234));
        cloud(p, 169, 30, 64, rgb(246, 249, 238), rgb(213, 231, 234));
    }

    // Three jagged, snow-capped mountains separate sky from its reflection.
    static const int peaks[][3] = {{69, 65, 45}, {177, 52, 61}, {258, 74, 38}};
    p.rect(0, 102, 320, 19, ridge);
    for (const auto& peak : peaks) {
        for (int row = 0; row < peak[2]; row += 4) {
            const int half = 3 + row * 4 / 5;
            p.rect(peak[0] - half, peak[1] + row, half * 2, 4, ridge);
            p.rect(peak[0], peak[1] + row, half, 4, night ? rgb(43, 70, 103) : rgb(86, 137, 166));
            if (row < 24) {
                p.rect(peak[0] - half, peak[1] + row, half + 3, 4, ice);
                p.rect(peak[0] + 3, peak[1] + row + 3, half / 2, 3,
                       night ? rgb(125, 170, 188) : rgb(184, 215, 224));
            }
        }
    }
    p.rect(0, 117, 320, 83, lake);
    p.rect(0, 116, 320, 2, night ? rgb(113, 155, 168) : rgb(193, 225, 224));
    for (int row = 0; row < 12; ++row) {
        const int y = 121 + row * 6, inset = row * 3;
        if (night) {
            p.rect(104 + inset / 2, y, 108 - inset, 2,
                   row % 3 == 0 ? rgb(102, 177, 162) : rgb(58, 123, 132));
            if (row % 3 == 1) p.rect(147, y + 3, 29 + row, 2, rgb(120, 126, 161));
        } else {
            p.rect(104 + row % 3 * 9, y, 73 - inset, 2, rgb(114, 187, 205));
        }
        p.rect(66 - row * 2, y + 2, 24 + row * 2, 2,
               night ? rgb(46, 93, 111) : rgb(80, 161, 186));
        p.rect(232 + row % 3 * 7, y, 18 + row, 2,
               night ? rgb(66, 113, 129) : rgb(149, 205, 210));
    }
    p.rect(265, 123, 20, 2, night ? rgb(171, 192, 179) : rgb(240, 240, 203));
    p.rect(259, 133, 31, 2, night ? rgb(133, 167, 165) : rgb(222, 234, 206));
    p.rect(269, 147, 21, 2, night ? rgb(121, 161, 160) : rgb(206, 229, 208));

    // A tiny warm cabin and jetty anchor the cold landscape on the left shore.
    const uint16_t shore = night ? rgb(24, 50, 65) : rgb(88, 135, 135);
    p.rect(0, 137, 62, 63, shore);
    p.rect(0, 143, 89, 57, shore);
    p.rect(0, 158, 112, 42, shore);
    p.rect(0, 138, 60, 3, night ? rgb(129, 166, 175) : rgb(210, 231, 224));
    p.rect(50, 128, 38, 29, rgb(126, 94, 83));
    p.rect(53, 131, 32, 24, night ? rgb(156, 117, 94) : rgb(192, 147, 109));
    for (int row = 0; row < 5; ++row)
        p.rect(64 - row * 5, 111 + row * 4, 10 + row * 10, 4,
               night ? rgb(38, 54, 73) : rgb(94, 116, 130));
    p.rect(41, 130, 55, 3, ice);
    p.rect(54, 140, 10, 10, night ? rgb(255, 211, 137) : rgb(92, 139, 157));
    p.rect(58, 140, 2, 10, rgb(123, 95, 86));
    p.rect(72, 138, 9, 17, rgb(64, 65, 73));
    p.rect(74, 140, 5, 7, night ? rgb(237, 183, 116) : rgb(102, 145, 155));
    p.rect(79, 112, 6, 12, rgb(89, 86, 88));
    p.rect(81, 104, 5, 3, rgb(131, 153, 165));
    p.rect(85, 99, 6, 3, rgb(93, 120, 140));
    p.rect(81, 157, 53, 5, rgb(110, 109, 99));
    p.rect(86, 158, 46, 1, rgb(178, 169, 140));
    p.rect(92, 162, 3, 11, rgb(47, 59, 72));
    p.rect(123, 162, 3, 11, rgb(47, 59, 72));
    p.rect(72, 173, 23, 2, rgb(132, 120, 99));
    p.rect(78, 181, 19, 2, rgb(106, 105, 96));
    lakeFir(p, 17, 81, 2, night);
    lakeFir(p, 307, 99, 3, night);
    lakeFir(p, 285, 131, 2, night);
    p.rect(249, 190, 71, 10, night ? rgb(23, 46, 61) : rgb(72, 119, 126));
    p.rect(257, 188, 23, 3, night ? rgb(116, 153, 163) : rgb(180, 211, 209));
}

inline void hillHouse(Painter& p, int x, int y, int width, int height, uint16_t wall, bool night) {
    const uint16_t ink = night ? rgb(48, 49, 68) : rgb(88, 93, 106);
    const uint16_t glass = night ? rgb(255, 211, 133) : rgb(97, 142, 155);
    p.rect(x, y, width, height, ink);
    p.rect(x + 2, y + 3, width - 4, height - 3, wall);
    p.rect(x + width - 5, y + 3, 3, height - 3, night ? rgb(100, 78, 88) : rgb(160, 141, 132));
    p.rect(x - 3, y, width + 6, 3, ink);
    p.rect(x, y - 3, width, 3, night ? rgb(80, 71, 87) : rgb(130, 116, 119));
    p.rect(x + 4, y - 5, width - 8, 2, night ? rgb(119, 92, 99) : rgb(168, 132, 126));
    p.rect(x - 3, y, width + 6, 1, night ? rgb(185, 129, 115) : rgb(225, 187, 159));
    for (int wx = x + 5; wx + 5 < x + width - 2; wx += 11) {
        p.rect(wx, y + 8, 6, 8, ink);
        p.rect(wx + 1, y + 9, 4, 5, glass);
        if (height > 27) {
            p.rect(wx, y + 23, 6, 7, ink);
            p.rect(wx + 1, y + 24, 4, 4, night ? rgb(234, 169, 105) : rgb(84, 122, 138));
        }
    }
    p.rect(x + 3, y + height - 2, width - 6, 2, night ? rgb(72, 62, 77) : rgb(122, 117, 116));
}

inline void hilltown(Painter& p, bool night) {
    const uint16_t sky = night ? rgb(96, 83, 128) : rgb(120, 190, 221);
    const uint16_t amber = night ? rgb(249, 194, 120) : rgb(97, 134, 143);
    const uint16_t dark = night ? rgb(44, 49, 69) : rgb(84, 94, 108);
    const uint16_t stone = night ? rgb(112, 95, 106) : rgb(177, 168, 157);
    p.rect(0, 0, 320, 200, sky);
    p.rect(0, 28, 320, 28, night ? rgb(144, 108, 145) : rgb(159, 210, 228));
    p.rect(0, 56, 320, 38, night ? rgb(193, 136, 152) : rgb(195, 226, 230));
    p.rect(0, 83, 320, 32, night ? rgb(220, 164, 154) : rgb(216, 233, 224));
    if (night) {
        // Preserve the original moonlit, lantern-filled purple evening.
        disc(p, 253, 21, rgb(255, 223, 172));
        p.rect(19, 18, 52, 3, rgb(174, 126, 155));
        p.rect(30, 21, 71, 3, rgb(174, 126, 155));
        p.rect(199, 45, 52, 3, rgb(211, 154, 166));
        p.rect(226, 48, 55, 3, rgb(211, 154, 166));
    } else {
        disc(p, 253, 21, rgb(255, 236, 171));
        cloud(p, 13, 9, 64, rgb(250, 248, 229), rgb(217, 235, 231));
        cloud(p, 164, 30, 54, rgb(250, 248, 229), rgb(217, 235, 231));
    }
    // Layered mountains resolve into terraced retaining walls, not a flat city.
    for (int row = 0; row < 15; ++row) {
        p.rect(66 - row * 8, 44 + row * 4, 17 + row * 16, 4,
               night ? rgb(112, 104, 137) : rgb(125, 162, 154));
        p.rect(218 - row * 8, 57 + row * 4, 13 + row * 16, 4,
               night ? rgb(130, 111, 140) : rgb(147, 179, 161));
    }
    p.rect(0, 104, 320, 96, night ? rgb(75, 73, 94) : rgb(138, 143, 141));
    p.rect(0, 119, 141, 81, night ? rgb(90, 79, 98) : rgb(154, 147, 139));
    p.rect(194, 97, 126, 103, night ? rgb(91, 80, 100) : rgb(156, 149, 142));
    p.rect(0, 146, 320, 54, stone);
    p.rect(0, 173, 320, 27, night ? rgb(93, 79, 94) : rgb(156, 146, 136));
    for (int y = 114; y < 200; y += 15) {
        p.rect(0, y, 320, 2, night ? rgb(66, 65, 85) : rgb(120, 126, 126));
        for (int x = 7 + (y / 15 % 2) * 14; x < 320; x += 30)
            p.rect(x, y + 3, 2, 10, night ? rgb(90, 80, 98) : rgb(150, 145, 137));
    }
    // Staggered roof lines and deliberately placed windows retain readable
    // building groups when the entire postcard shrinks into the home window.
    hillHouse(p, 17, 84, 30, 31, night ? rgb(162, 117, 115) : rgb(215, 178, 155), night);
    hillHouse(p, 58, 67, 34, 38, night ? rgb(188, 140, 122) : rgb(236, 202, 166), night);
    hillHouse(p, 101, 91, 28, 32, night ? rgb(136, 128, 129) : rgb(192, 188, 174), night);
    hillHouse(p, 136, 75, 30, 33, night ? rgb(182, 128, 117) : rgb(229, 191, 159), night);
    hillHouse(p, 197, 92, 31, 38, night ? rgb(167, 114, 117) : rgb(221, 175, 156), night);
    hillHouse(p, 279, 94, 33, 37, night ? rgb(170, 137, 126) : rgb(226, 201, 171), night);
    hillHouse(p, -3, 129, 44, 40, night ? rgb(157, 123, 119) : rgb(212, 184, 158), night);
    hillHouse(p, 52, 117, 43, 45, night ? rgb(184, 142, 122) : rgb(233, 203, 164), night);
    hillHouse(p, 108, 140, 39, 40, night ? rgb(143, 123, 130) : rgb(199, 186, 175), night);
    hillHouse(p, 212, 143, 34, 39, night ? rgb(179, 133, 117) : rgb(229, 194, 158), night);
    hillHouse(p, 263, 139, 48, 45, night ? rgb(158, 124, 121) : rgb(214, 188, 161), night);

    // A little tiered lookout rises above the right roofs.
    p.rect(244, 66, 26, 72, night ? rgb(157, 111, 109) : rgb(211, 173, 149));
    p.rect(249, 70, 5, 66, dark);
    p.rect(261, 70, 5, 66, dark);
    for (int tier = 0; tier < 3; ++tier) {
        const int y = 61 + tier * 25;
        p.rect(241, y, 32, 4, night ? rgb(88, 69, 87) : rgb(132, 114, 116));
        p.rect(235, y + 4, 44, 4, dark);
        p.rect(234, y + 3, 5, 3, dark);
        p.rect(275, y + 3, 5, 3, dark);
        p.rect(237, y + 4, 40, 1, night ? rgb(204, 148, 120) : rgb(238, 202, 164));
        p.rect(254, y + 10, 7, 10, amber);
        p.rect(253, y + 20, 10, 2, dark);
    }
    p.rect(250, 55, 14, 4, dark);
    p.rect(256, 50, 3, 6, night ? amber : rgb(169, 144, 112));

    // A winding lit stair is the composition's main diagonal. Amber edges and
    // dark risers make its direction visible without tiny per-pixel texture.
    for (int y = 101; y < 200; y += 4) {
        const int bend = y < 137 ? (y - 101) / 2 :
                         y < 169 ? 18 - (y - 137) / 2 : 2 + (y - 169) / 2;
        const int left = 171 - bend, width = 12 + (y - 101) / 5;
        p.rect(left - 2, y, width + 4, 4, dark);
        p.rect(left, y, width, 3, night ? rgb(202, 161, 133) : rgb(226, 207, 174));
        p.rect(left, y, width, 1, night ? amber : rgb(248, 230, 194));
    }
    p.rect(2, 181, 83, 19, night ? rgb(58, 58, 77) : rgb(112, 122, 126));
    p.rect(239, 187, 81, 13, night ? rgb(58, 58, 77) : rgb(112, 122, 126));
    p.rect(0, 179, 85, 3, night ? rgb(198, 145, 120) : rgb(232, 197, 161));
    p.rect(237, 185, 83, 3, night ? rgb(198, 145, 120) : rgb(232, 197, 161));

    // Hanging lanterns cross the open upper-left sky; smaller warm lanterns
    // follow the stairs so the glow has a clear foreground/background rhythm.
    for (int i = 0; i < 10; ++i) {
        const int x = i * 13, y = 33 + (i < 5 ? i * 2 : (9 - i) * 2);
        p.rect(x, y, 14, 2, dark);
    }
    for (int i = 0; i < 5; ++i) {
        const int x = 13 + i * 25, y = 38 + (i < 2 ? i * 3 : (4 - i) * 3);
        p.rect(x + 3, y - 3, 2, 5, dark);
        p.rect(x, y + 2, 9, 11, rgb(199, 96, 91));
        p.rect(x + 2, y + 2, 5, 10, night ? amber : rgb(164, 83, 82));
        p.rect(x + 1, y + 1, 7, 2, night ? rgb(231, 144, 101) : rgb(221, 152, 124));
        p.rect(x + 3, y + 13, 2, 4, night ? rgb(229, 152, 104) : rgb(181, 106, 91));
    }
    for (int i = 0; i < 4; ++i) {
        const int x = 191 + (i % 2) * 11, y = 119 + i * 20;
        p.rect(x, y, 2, 17, dark);
        p.rect(x - 3, y - 3, 8, 9, night ? rgb(219, 127, 93) : rgb(195, 119, 99));
        p.rect(x - 1, y - 2, 4, 6, night ? amber : rgb(143, 92, 85));
        p.rect(x - 4, y + 17, 10, 2, night ? rgb(213, 153, 111) : rgb(178, 150, 123));
    }
}

inline void courtyard(Painter& p, bool night) {
    const uint16_t sky = night ? rgb(25, 35, 62) : rgb(173, 211, 220);
    const uint16_t cream = night ? rgb(164, 179, 172) : rgb(255, 239, 204);
    const uint16_t leaf = night ? rgb(39, 71, 59) : rgb(113, 150, 108);
    const uint16_t shade = night ? rgb(25, 50, 48) : rgb(80, 117, 92);
    const uint16_t wood = night ? rgb(67, 67, 62) : rgb(133, 103, 80);

    // The original zero ID is now an ordinary neighbour's garden, not an empty
    // black pane. A cottage, apple tree and picket fence also read as a swatch.
    p.rect(0, 0, 320, 200, sky);
    p.rect(0, 42, 320, 43, night ? rgb(45, 61, 79) : rgb(201, 226, 223));
    if (night) {
        moonAndStars(p, 277, 24, sky);
    } else {
        disc(p, 277, 24, rgb(255, 231, 169));
        cloud(p, 13, 11, 63, rgb(249, 247, 226), rgb(220, 233, 225));
        cloud(p, 166, 22, 50, rgb(249, 247, 226), rgb(220, 233, 225));
    }
    const uint16_t hill = night ? rgb(62, 88, 78) : rgb(150, 176, 137);
    p.rect(0, 75, 320, 29, hill);
    p.rect(0, 70, 42, 10, hill);
    p.rect(49, 65, 67, 15, hill);
    p.rect(171, 68, 77, 15, hill);
    p.rect(267, 72, 53, 11, hill);
    p.rect(0, 95, 320, 105, night ? rgb(47, 79, 59) : rgb(134, 170, 117));
    p.rect(0, 137, 320, 63, night ? rgb(60, 91, 68) : rgb(151, 183, 127));

    p.rect(204, 58, 84, 49, wood);
    p.rect(207, 61, 78, 44, cream);
    p.rect(271, 61, 14, 44, night ? rgb(117, 139, 137) : rgb(225, 203, 165));
    for (int row = 0; row < 7; ++row)
        p.rect(237 - row * 6, 35 + row * 4, 16 + row * 12, 4,
               night ? rgb(93, 70, 75) : rgb(177, 113, 92));
    p.rect(199, 61, 93, 3, night ? rgb(57, 50, 58) : rgb(127, 88, 78));
    p.rect(267, 35, 7, 15, night ? rgb(79, 69, 71) : rgb(158, 113, 93));
    p.rect(265, 33, 11, 3, cream);
    p.rect(219, 74, 16, 16, wood);
    p.rect(221, 76, 12, 12, night ? rgb(255, 210, 133) : rgb(143, 187, 188));
    p.rect(226, 76, 2, 12, cream);
    p.rect(221, 81, 12, 2, cream);
    p.rect(216, 74, 3, 16, shade);
    p.rect(235, 74, 3, 16, shade);
    p.rect(250, 78, 18, 27, night ? rgb(48, 72, 69) : rgb(110, 141, 127));
    p.rect(253, 81, 12, 10, night ? rgb(237, 187, 117) : rgb(183, 216, 204));
    p.rect(263, 95, 2, 2, cream);
    p.rect(247, 105, 25, 4, night ? rgb(109, 118, 100) : rgb(207, 183, 145));

    // A small, bright tree on the left balances the cottage on the right.
    p.rect(45, 50, 7, 60, wood);
    p.rect(41, 59, 6, 22, wood);
    p.rect(26, 32, 48, 39, shade);
    p.rect(17, 42, 66, 22, leaf);
    p.rect(27, 27, 45, 38, leaf);
    p.rect(35, 22, 28, 12, night ? rgb(62, 95, 73) : rgb(144, 173, 119));
    p.rect(23, 44, 18, 8, night ? rgb(62, 95, 73) : rgb(144, 173, 119));
    p.rect(61, 53, 14, 7, night ? rgb(32, 60, 52) : rgb(93, 133, 99));
    p.rect(34, 39, 5, 4, night ? rgb(130, 88, 81) : rgb(215, 142, 111));
    p.rect(62, 43, 5, 4, night ? rgb(130, 88, 81) : rgb(215, 142, 111));
    p.rect(44, 57, 4, 4, night ? rgb(141, 102, 83) : rgb(228, 163, 118));
    p.rect(0, 100, 133, 17, shade);
    for (int x = 2; x < 132; x += 19)
        p.rect(x, 96 + x / 19 % 2 * 3, 15, 9, leaf);
    for (int y = 109; y < 200; y += 4) {
        const int half = 8 + (y - 109) / 3;
        p.rect(177 - half, y, half * 2, 4, night ? rgb(99, 111, 102) : rgb(217, 199, 155));
        p.rect(180 - half, y, half * 2 - 6, 2, night ? rgb(119, 134, 116) : rgb(231, 215, 174));
    }
    p.rect(0, 117, 133, 3, cream);
    p.rect(0, 128, 133, 3, night ? rgb(121, 145, 127) : rgb(225, 215, 173));
    for (int x = 7; x < 133; x += 18) {
        p.rect(x, 110, 4, 28, cream);
        p.rect(x + 1, 108, 2, 2, cream);
    }
    for (int i = 0; i < 9; ++i) {
        const int x = 15 + i * 33, y = 150 + i % 3 * 15;
        p.rect(x, y, 2, 7, shade);
        p.rect(x - 2, y - 3, 6, 4, i % 2 ? cream :
                   (night ? rgb(129, 101, 115) : rgb(216, 143, 131)));
        p.rect(x, y - 2, 2, 2, night ? rgb(157, 152, 91) : rgb(242, 204, 113));
    }
    if (night) {
        // The neighbour leaves a porch lamp on, with a pool of light outside.
        p.rect(285, 74, 3, 18, wood);
        p.rect(280, 76, 12, 3, wood);
        p.rect(281, 79, 10, 10, rgb(251, 207, 130));
        p.rect(282, 109, 18, 3, rgb(142, 138, 91));
        p.rect(55, 130, 3, 3, rgb(219, 228, 143));
        p.rect(115, 153, 3, 3, rgb(219, 228, 143));
    }
}

inline uint16_t frameColor(uint8_t id) {
    switch (id) {
        case HOME_SCENE_FARM: return rgb(97, 114, 82);
        case HOME_SCENE_COAST: return rgb(71, 105, 125);
        case HOME_SCENE_SNOW: return rgb(138, 183, 201);
        case HOME_SCENE_MEADOW: return rgb(117, 158, 91);
        case HOME_SCENE_CANYON: return rgb(178, 121, 98);
        case HOME_SCENE_SAKURA: return rgb(157, 100, 126);
        case HOME_SCENE_AURORA: return rgb(109, 174, 182);
        case HOME_SCENE_HILLTOWN: return rgb(182, 130, 81);
        case HOME_SCENE_SHANGHAI: return rgb(91, 143, 161);
        default: return rgb(73, 81, 91);
    }
}

inline void swatchFrame(M5Canvas& c, int x, int y, uint8_t id) {
    c.drawRect(x, y, 128, 80, frameColor(id));
    // These small postcard mounts stay inside the 128x80 preview. The room's
    // actual window trim and curtains remain identical for every saved ID.
    for (int corner = 0; corner < 4; ++corner) {
        auto mark = [&](int dx, int dy, int w, int h, uint16_t color) {
            c.fillRect(x + (corner & 1 ? 128 - dx - w : dx),
                       y + (corner & 2 ? 80 - dy - h : dy), w, h, color);
        };
        switch (id) {
            case HOME_SCENE_SAKURA:
                // Rosewood mounting with a pale, square cherry-blossom inlay.
                mark(1, 1, 6, 1, rgb(246, 218, 208));
                mark(1, 1, 1, 6, rgb(246, 218, 208));
                mark(2, 3, 4, 2, rgb(255, 202, 211));
                mark(3, 2, 2, 4, rgb(255, 202, 211));
                mark(3, 3, 2, 2, rgb(199, 132, 121));
                break;
            case HOME_SCENE_AURORA:
                // Silver stepped facets, like frost on a blue enamel frame.
                mark(1, 1, 7, 1, rgb(200, 232, 229));
                mark(1, 1, 1, 7, rgb(200, 232, 229));
                mark(3, 2, 3, 1, rgb(116, 201, 191));
                mark(2, 3, 1, 3, rgb(116, 201, 191));
                mark(3, 3, 1, 1, rgb(224, 243, 232));
                break;
            case HOME_SCENE_HILLTOWN:
                // Bronze corner plates with a tiny amber lattice carving.
                mark(1, 1, 7, 2, rgb(115, 76, 69));
                mark(1, 1, 2, 7, rgb(115, 76, 69));
                mark(2, 2, 5, 1, rgb(247, 198, 121));
                mark(2, 2, 1, 5, rgb(247, 198, 121));
                mark(4, 4, 2, 2, rgb(232, 169, 100));
                break;
            case HOME_SCENE_SHANGHAI:
                // Cool metal mounts with a small pearl-like pale centre.
                mark(1, 1, 7, 1, rgb(190, 221, 222));
                mark(1, 1, 1, 7, rgb(190, 221, 222));
                mark(3, 3, 3, 3, rgb(228, 193, 179));
                mark(4, 4, 1, 1, rgb(251, 233, 207));
                break;
            default: break;
        }
    }
}

inline void world(Painter& p, uint8_t id, bool night) {
    switch (id) {
        case HOME_SCENE_FARM: farm(p, night); break;
        case HOME_SCENE_COAST: coast(p, night); break;
        case HOME_SCENE_SNOW: snow(p, night); break;
        case HOME_SCENE_MEADOW: meadow(p, night); break;
        case HOME_SCENE_CANYON: canyon(p, night); break;
        case HOME_SCENE_SAKURA: sakura(p, night); break;
        case HOME_SCENE_AURORA: aurora(p, night); break;
        case HOME_SCENE_HILLTOWN: hilltown(p, night); break;
        case HOME_SCENE_SHANGHAI: shanghai(p, night); break;
        default: courtyard(p, night); break;
    }
}

inline void livingRoomBackdrop(M5Canvas& c) {
    const uint16_t cream = rgb(255, 239, 207);
    const uint16_t wall = rgb(241, 221, 190);
    const uint16_t stripe = rgb(233, 208, 174);
    const uint16_t wood = rgb(162, 112, 82);
    const uint16_t woodLight = rgb(210, 163, 113);
    const uint16_t woodShadow = rgb(100, 74, 62);
    const uint16_t sage = rgb(155, 169, 143);

    // The caller owns the header and the clock at x5..86, y48..126. Below the
    // wall, the room continues to the bottom edge; captions sit on real planks.
    c.fillScreen(rgb(47, 42, 42));
    c.fillRect(0, 24, 320, 100, wall);
    for (int x = 8; x < 320; x += 16) {
        c.fillRect(x, 30, 1, 69, stripe);
        c.fillRect(x + 7, 44, 2, 2, stripe);
        c.fillRect(x + 7, 76, 2, 2, stripe);
    }
    // Cream ceiling moulding and sage panelling give the little room depth.
    c.fillRect(0, 24, 320, 3, cream);
    c.fillRect(0, 27, 320, 2, rgb(214, 185, 149));
    c.fillRect(0, 99, 320, 24, sage);
    c.fillRect(0, 98, 320, 2, cream);
    c.fillRect(0, 101, 320, 2, rgb(129, 147, 124));
    for (int x = 5; x < 320; x += 32) {
        c.fillRect(x, 107, 1, 12, rgb(129, 147, 124));
        c.fillRect(x + 1, 107, 24, 1, rgb(184, 194, 161));
    }
    c.fillRect(0, 121, 320, 3, woodShadow);
    c.fillRect(0, 122, 320, 2, woodLight);
    // Wider foreground courses and staggered joints give the wooden floor
    // perspective. The last two courses are quiet and dark enough for the
    // caller's pale y221 captions, without a separate bar or button backing.
    static const uint16_t floorTones[][3] = {
        {rgb(188, 140, 101), rgb(158, 111, 81), rgb(203, 155, 111)},
        {rgb(183, 134, 96), rgb(155, 107, 79), rgb(196, 148, 106)},
        {rgb(174, 126, 91), rgb(148, 102, 76), rgb(186, 140, 102)},
        {rgb(164, 117, 86), rgb(140, 96, 72), rgb(176, 130, 96)},
        {rgb(154, 109, 80), rgb(133, 91, 69), rgb(166, 121, 91)},
        {rgb(142, 99, 74), rgb(124, 86, 65), rgb(153, 111, 83)},
        {rgb(123, 87, 67), rgb(113, 79, 62), rgb(131, 94, 72)},
        {rgb(111, 78, 61), rgb(103, 73, 57), rgb(118, 85, 66)}
    };
    int floorY = 124;
    for (int row = 0; row < 8; ++row) {
        int height = 8 + row * 2;
        if (floorY + height > 240) height = 240 - floorY;
        const int plankWidth = 52 + row * 10;
        c.fillRect(0, floorY, 320, height, floorTones[row][0]);
        c.fillRect(0, floorY + height - 1, 320, 1, floorTones[row][1]);
        for (int x = 14 + row % 3 * plankWidth / 3; x < 320; x += plankWidth) {
            c.fillRect(x, floorY, 1, height - 1, floorTones[row][1]);
            c.fillRect(x + 7, floorY + height / 3, 18 + row * 2, 1, floorTones[row][2]);
            c.fillRect(x + plankWidth / 2, floorY + height * 2 / 3,
                       11 + row, 1, floorTones[row][2]);
        }
        floorY += height;
    }

    // A narrow display shelf stays above the electronic clock. The clock face
    // itself is drawn later, so these objects never borrow its reserved space.
    c.fillRect(8, 44, 72, 3, woodShadow);
    c.fillRect(7, 43, 74, 2, woodLight);
    c.fillRect(14, 29, 24, 14, woodShadow);
    c.fillRect(16, 30, 20, 12, woodLight);
    c.fillRect(18, 32, 16, 8, cream);
    c.fillRect(25, 34, 1, 6, rgb(101, 137, 107));
    c.fillRect(22, 35, 3, 2, rgb(147, 172, 126));
    c.fillRect(26, 33, 3, 3, rgb(201, 126, 114));
    c.fillRect(46, 36, 9, 7, rgb(176, 192, 175));
    c.fillRect(48, 33, 5, 5, rgb(204, 214, 188));
    c.fillRect(46, 38, 2, 4, cream);
    c.fillRect(66, 31, 2, 8, rgb(94, 132, 100));
    c.fillRect(61, 30, 5, 4, rgb(127, 157, 113));
    c.fillRect(68, 28, 5, 5, rgb(100, 141, 106));
    c.fillRect(63, 35, 3, 3, rgb(127, 157, 113));
    c.fillRect(62, 38, 11, 2, rgb(217, 153, 116));
    c.fillRect(64, 40, 7, 3, rgb(184, 119, 93));

    // The clock rests over a two-drawer console, rather than floating on sky.
    c.fillRect(5, 126, 82, 18, woodShadow);
    c.fillRect(5, 126, 82, 3, woodLight);
    c.fillRect(8, 130, 76, 12, wood);
    c.fillRect(11, 132, 33, 8, rgb(188, 137, 94));
    c.fillRect(48, 132, 33, 8, rgb(188, 137, 94));
    c.fillRect(11, 132, 33, 1, woodLight);
    c.fillRect(48, 132, 33, 1, woodLight);
    c.fillRect(24, 135, 7, 2, cream);
    c.fillRect(61, 135, 7, 2, cream);
    c.fillRect(10, 144, 5, 3, woodShadow);
    c.fillRect(77, 144, 5, 3, woodShadow);

    // A full bookcase frames the right card. Its crown and small book spines
    // remain visible above the card at y49, with no high-contrast art behind it.
    c.fillRect(229, 29, 82, 113, woodShadow);
    c.fillRect(233, 32, 74, 106, rgb(133, 100, 77));
    c.fillRect(229, 30, 4, 112, wood);
    c.fillRect(307, 30, 4, 112, wood);
    c.fillRect(226, 27, 88, 3, woodShadow);
    c.fillRect(227, 27, 86, 1, woodLight);
    for (int y = 44; y < 139; y += 30) {
        c.fillRect(231, y, 78, 3, woodShadow);
        c.fillRect(232, y, 76, 1, woodLight);
    }
    static const uint16_t bookColors[] = {
        rgb(140, 163, 147), rgb(202, 145, 122), rgb(211, 184, 125),
        rgb(127, 149, 167), rgb(177, 142, 150), rgb(170, 177, 133)
    };
    for (int i = 0; i < 6; ++i) {
        const int x = 237 + i * 6, y = 32 + i % 3;
        c.fillRect(x, y, 5, 44 - y, bookColors[i]);
        c.fillRect(x + 1, y + 2, 3, 1, cream);
        c.fillRect(x + 1, 41, 3, 1, cream);
    }
    c.fillRect(281, 32, 17, 12, woodLight);
    c.fillRect(283, 34, 13, 8, cream);
    c.fillRect(284, 35, 11, 6, rgb(170, 199, 193));
    c.fillRect(284, 39, 6, 2, rgb(130, 160, 129));
    c.fillRect(290, 37, 5, 4, rgb(149, 176, 142));
    c.fillRect(301, 38, 3, 6, rgb(223, 197, 152));

    // Recessed, cream-painted wood window. The glass is filled separately by
    // the clipped landscape renderer, before fixed trim and curtains go on.
    c.fillRect(93, 31, 123, 83, rgb(207, 184, 150));
    c.fillRect(90, 29, 124, 82, woodShadow);
    c.fillRect(92, 31, 120, 78, woodLight);
    c.fillRect(94, 32, 116, 75, cream);
    c.fillRect(95, 33, 114, 72, rgb(136, 119, 94));
}

inline void livingRoomForeground(M5Canvas& c) {
    const uint16_t cream = rgb(255, 239, 207);
    const uint16_t woodShadow = rgb(100, 74, 62);
    const uint16_t curtain = rgb(116, 147, 145);
    const uint16_t curtainLight = rgb(169, 188, 173);
    const uint16_t curtainShade = rgb(78, 113, 116);

    // All mullions, reflections, sill and cloth are scene-independent. No sky
    // colour leaks into a changing room palette, even for the nighttime IDs.
    c.fillRect(150, WINDOW_GLASS_Y, 3, WINDOW_GLASS_H, rgb(150, 127, 97));
    c.fillRect(151, WINDOW_GLASS_Y, 1, WINDOW_GLASS_H, cream);
    c.fillRect(WINDOW_GLASS_X, 67, WINDOW_GLASS_W, 3, rgb(150, 127, 97));
    c.fillRect(WINDOW_GLASS_X, 67, WINDOW_GLASS_W, 1, cream);
    c.fillRect(109, 38, 2, 9, rgb(229, 237, 214));
    c.fillRect(112, 38, 1, 6, rgb(229, 237, 214));
    c.fillRect(193, 42, 2, 10, rgb(229, 237, 214));
    c.fillRect(87, 109, 130, 4, woodShadow);
    c.fillRect(88, 107, 128, 3, cream);
    c.fillRect(91, 110, 122, 2, rgb(212, 168, 116));

    c.fillRect(80, 28, 144, 3, woodShadow);
    c.fillRect(83, 28, 138, 1, rgb(213, 168, 114));
    c.fillRect(78, 27, 5, 4, rgb(169, 128, 86));
    c.fillRect(221, 27, 5, 4, rgb(169, 128, 86));
    // Mirrored gathered drapes: broad folds, a linen tie and a scalloped hem.
    for (int side = 0; side < 2; ++side) {
        auto fold = [&](int x, int y, int w, int h, uint16_t color) {
            c.fillRect(side ? 304 - x - w : x, y, w, h, color);
        };
        fold(84, 32, 22, 14, curtainShade);
        fold(84, 46, 20, 14, curtainShade);
        fold(84, 60, 17, 14, curtainShade);
        fold(84, 74, 14, 11, curtainShade);
        fold(84, 85, 17, 13, curtainShade);
        fold(84, 98, 20, 8, curtainShade);
        fold(85, 32, 17, 14, curtain);
        fold(85, 46, 15, 14, curtain);
        fold(85, 60, 12, 14, curtain);
        fold(85, 74, 9, 11, curtain);
        fold(85, 85, 12, 13, curtain);
        fold(85, 98, 15, 8, curtain);
        fold(87, 33, 2, 45, curtainLight);
        fold(94, 33, 2, 27, curtainLight);
        fold(91, 60, 2, 18, curtainLight);
        fold(87, 86, 2, 18, curtainLight);
        fold(94, 97, 2, 8, curtainLight);
        fold(83, 81, 16, 3, rgb(232, 202, 141));
        fold(85, 81, 10, 1, cream);
        fold(85, 106, 6, 2, curtainShade);
        fold(96, 106, 7, 2, curtainShade);
    }

    // A roomy woven rug surrounds the pig's new standing position (148,139),
    // with her hooves near y187. Keep its centre calm and the weave near its
    // edges; neither the rug nor its fringe reaches the caption area below.
    c.fillRect(88, 173, 130, 33, rgb(113, 78, 61));
    c.fillRect(88, 164, 128, 40, rgb(135, 88, 70));
    c.fillRect(84, 169, 136, 30, rgb(135, 88, 70));
    c.fillRect(89, 165, 126, 37, rgb(190, 123, 103));
    c.fillRect(85, 170, 134, 28, rgb(190, 123, 103));
    c.fillRect(92, 169, 120, 29, rgb(229, 205, 163));
    c.fillRect(89, 173, 126, 21, rgb(229, 205, 163));
    c.fillRect(95, 173, 114, 21, rgb(141, 159, 133));
    c.fillRect(92, 177, 120, 13, rgb(141, 159, 133));
    for (int y = 177; y < 194; y += 6) {
        for (int x = 96 + (y / 6 % 2) * 5; x < 209; x += 12)
            c.fillRect(x, y, 4, 1, rgb(165, 179, 145));
    }
    for (int x = 92; x < 215; x += 8) {
        c.fillRect(x, 163, 3, 2, rgb(226, 203, 162));
        c.fillRect(x, 203, 3, 4, rgb(226, 203, 162));
        c.fillRect(x, 167, 3, 1, rgb(236, 213, 172));
        c.fillRect(x, 200, 3, 1, rgb(236, 213, 172));
    }

    // A small reading lamp peeks out beside the sofa and below the window.
    c.fillRect(205, 78, 2, 52, woodShadow);
    c.fillRect(206, 80, 1, 48, rgb(200, 160, 107));
    c.fillRect(199, 130, 15, 3, woodShadow);
    c.fillRect(201, 129, 11, 2, rgb(209, 167, 113));
    c.fillRect(202, 66, 8, 4, woodShadow);
    c.fillRect(200, 69, 12, 5, rgb(238, 202, 141));
    c.fillRect(198, 74, 16, 6, rgb(247, 221, 171));
    c.fillRect(196, 80, 20, 2, woodShadow);
    c.fillRect(199, 75, 2, 5, cream);
    c.fillRect(209, 74, 2, 6, rgb(220, 185, 132));

    // The settee stays against the wall, behind the pig rather than beneath her
    // hooves. Its exposed arms and little cushions identify the living room.
    c.fillRect(96, 139, 113, 3, rgb(144, 105, 80));
    c.fillRect(100, 136, 4, 6, woodShadow);
    c.fillRect(201, 136, 4, 6, woodShadow);
    c.fillRoundRect(94, 110, 116, 26, 5, rgb(78, 108, 101));
    c.fillRoundRect(97, 112, 110, 21, 4, rgb(142, 166, 143));
    c.fillRect(101, 113, 102, 2, rgb(181, 195, 161));
    c.fillRect(103, 117, 47, 11, rgb(160, 178, 149));
    c.fillRect(153, 117, 47, 11, rgb(153, 174, 147));
    c.fillRect(100, 129, 105, 5, rgb(111, 144, 125));
    c.fillRect(102, 129, 101, 1, rgb(183, 196, 161));
    c.fillRoundRect(91, 121, 12, 16, 3, rgb(78, 108, 101));
    c.fillRoundRect(93, 122, 8, 12, 2, rgb(156, 177, 147));
    c.fillRect(94, 123, 5, 2, rgb(199, 208, 172));
    c.fillRoundRect(202, 121, 12, 16, 3, rgb(78, 108, 101));
    c.fillRoundRect(204, 122, 8, 12, 2, rgb(156, 177, 147));
    c.fillRect(205, 123, 5, 2, rgb(199, 208, 172));
    c.fillRoundRect(103, 116, 13, 12, 2, rgb(228, 192, 124));
    c.fillRect(106, 118, 7, 1, cream);
    c.fillRoundRect(188, 116, 13, 12, 2, rgb(195, 136, 122));
    c.fillRect(191, 118, 7, 1, rgb(237, 184, 150));

    // Two well-loved books on the left leave the centre free for the pet.
    c.fillRect(29, 199, 47, 3, rgb(121, 83, 63));
    c.fillRect(27, 190, 45, 9, rgb(75, 111, 111));
    c.fillRect(30, 192, 40, 4, rgb(224, 209, 170));
    c.fillRect(30, 195, 37, 1, rgb(184, 166, 135));
    c.fillRect(27, 190, 45, 2, rgb(130, 157, 143));
    c.fillRect(33, 182, 37, 8, rgb(151, 100, 84));
    c.fillRect(35, 184, 33, 4, cream);
    c.fillRect(33, 182, 37, 2, rgb(208, 165, 111));
    c.fillRect(58, 186, 3, 7, rgb(184, 111, 100));

    // A low side table sits to the right, not across the pig or the rug. The
    // visible legs and a little tea cup make this furniture, not another card.
    c.fillRect(238, 199, 61, 3, rgb(119, 82, 62));
    c.fillRect(244, 177, 6, 23, woodShadow);
    c.fillRect(289, 177, 6, 23, woodShadow);
    c.fillRect(245, 180, 2, 18, rgb(192, 140, 93));
    c.fillRect(290, 180, 2, 18, rgb(174, 122, 85));
    c.fillRect(249, 190, 41, 3, woodShadow);
    c.fillRect(239, 176, 58, 5, woodShadow);
    c.fillRect(234, 170, 67, 7, rgb(157, 105, 76));
    c.fillRect(238, 167, 59, 3, rgb(205, 157, 106));
    c.fillRect(236, 170, 63, 4, rgb(218, 176, 121));
    c.fillRect(242, 171, 22, 1, rgb(232, 192, 137));
    c.fillRect(241, 164, 24, 4, rgb(149, 110, 111));
    c.fillRect(243, 165, 20, 2, rgb(227, 208, 169));
    c.fillRect(241, 162, 24, 2, rgb(190, 140, 127));
    c.fillRect(274, 167, 22, 2, rgb(235, 208, 165));
    c.fillRect(288, 159, 6, 7, rgb(189, 190, 158));
    c.fillRect(289, 161, 3, 3, woodShadow);
    c.fillRect(278, 157, 11, 10, rgb(208, 218, 185));
    c.fillRect(279, 157, 9, 2, cream);
    c.fillRect(280, 159, 7, 2, rgb(128, 84, 60));
    c.fillRect(279, 162, 2, 4, cream);
    c.fillRect(281, 151, 1, 4, rgb(212, 190, 155));
    c.fillRect(284, 148, 1, 5, rgb(212, 190, 155));
}

} // namespace home_scene_detail

// Always clear the entire existing home canvas. UI, text and the pig are drawn
// by the caller afterwards; neither this function nor the swatch changes state.
inline void drawHomeScenery(M5Canvas& c, uint8_t id, bool night) {
    id = homeSceneIdAt(homeSceneIndex(id));
    home_scene_detail::livingRoomBackdrop(c);
    home_scene_detail::Painter p(c, home_scene_detail::WINDOW_GLASS_X,
                                home_scene_detail::WINDOW_GLASS_Y, 7, 20,
                                home_scene_detail::WINDOW_GLASS_W,
                                home_scene_detail::WINDOW_GLASS_H);
    home_scene_detail::world(p, id, night);
    home_scene_detail::livingRoomForeground(c);
}

// Exactly 128x80, including its postcard border and small corner inlays. The
// entire 320x200 landscape is uniformly scaled, never cropped for the preview.
// No temporary canvas,
// bitmap, SD asset, font setting or draw state is needed by either renderer.
inline void drawSceneSwatch(M5Canvas& c, int x, int y, uint8_t id, bool night) {
    id = homeSceneIdAt(homeSceneIndex(id));
    home_scene_detail::Painter p(c, x, y, 2, 5, 128, 80);
    home_scene_detail::world(p, id, night);
    home_scene_detail::swatchFrame(c, x, y, id);
}
