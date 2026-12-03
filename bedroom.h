#pragma once
// Included after the shared canvas/state and drawHomeFrame in Pig_Ting.ino.
// Input, persistence, recovery and audio belong to the sketch. This scene uses
// the existing canvas only; neither sleeping nor waking allocates a sprite.

namespace cozyBedroom {
constexpr uint16_t rgb(int r, int g, int b) {
    return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

struct Palette {
    uint16_t ink, wall, stripe, floor, seam, cream, linen, pillowShade;
    uint16_t wood, woodLight, woodHi, woodShadow, gold;
    uint16_t curtain, curtainLight, curtainShade, rug, rugStitch;
    uint16_t pigInk, skin, skinLight, inner, snout;
    uint16_t coral, sage, blue, honey, plum;

    explicit Palette(bool lit)
        : ink(lit ? rgb(59, 43, 53) : rgb(26, 33, 55)),
          wall(lit ? rgb(236, 205, 167) : rgb(77, 89, 124)),
          stripe(lit ? rgb(220, 186, 150) : rgb(65, 78, 113)),
          floor(lit ? rgb(175, 132, 104) : rgb(66, 73, 101)),
          seam(lit ? rgb(139, 99, 82) : rgb(45, 52, 80)),
          cream(lit ? rgb(255, 239, 207) : rgb(196, 209, 230)),
          linen(lit ? rgb(232, 205, 173) : rgb(159, 177, 204)),
          pillowShade(lit ? rgb(208, 176, 155) : rgb(115, 134, 170)),
          wood(lit ? rgb(138, 91, 75) : rgb(67, 62, 87)),
          woodLight(lit ? rgb(186, 132, 97) : rgb(98, 92, 122)),
          woodHi(lit ? rgb(224, 173, 125) : rgb(135, 130, 155)),
          woodShadow(lit ? rgb(88, 60, 61) : rgb(39, 42, 66)),
          gold(lit ? rgb(250, 200, 110) : rgb(159, 191, 230)),
          curtain(lit ? rgb(171, 104, 115) : rgb(83, 76, 117)),
          curtainLight(lit ? rgb(213, 145, 142) : rgb(119, 103, 145)),
          curtainShade(lit ? rgb(117, 76, 94) : rgb(53, 54, 89)),
          rug(lit ? rgb(116, 135, 136) : rgb(57, 81, 113)),
          rugStitch(lit ? rgb(203, 193, 174) : rgb(119, 145, 177)),
          pigInk(lit ? rgb(133, 62, 78) : rgb(79, 61, 103)),
          skin(lit ? rgb(249, 179, 181) : rgb(182, 146, 181)),
          skinLight(lit ? rgb(255, 211, 201) : rgb(212, 177, 204)),
          inner(lit ? rgb(234, 126, 153) : rgb(181, 113, 157)),
          snout(lit ? rgb(245, 151, 167) : rgb(186, 127, 172)),
          coral(lit ? rgb(207, 120, 114) : rgb(130, 96, 132)),
          sage(lit ? rgb(151, 172, 136) : rgb(102, 138, 151)),
          blue(lit ? rgb(132, 158, 177) : rgb(95, 125, 165)),
          honey(lit ? rgb(235, 189, 120) : rgb(151, 149, 174)),
          plum(lit ? rgb(175, 135, 157) : rgb(111, 103, 149)) {}
};

static void star(int x, int y, int arm, uint16_t color) {
    canvas.fillRect(x - arm, y, arm * 2 + 2, 2, color);
    canvas.fillRect(x, y - arm, 2, arm * 2 + 2, color);
}

static void sleepyZ(int x, int y, int size, uint16_t color) {
    canvas.fillRect(x, y, size, 2, color);
    canvas.drawLine(x + size - 1, y + 2, x, y + size - 2, color);
    canvas.fillRect(x, y + size - 1, size, 2, color);
}

static float smooth(float value) {
    value = constrain(value, 0.0f, 1.0f);
    return value * value * (3.0f - 2.0f * value);
}

static int mix(int from, int to, float amount) {
    return (int)lroundf(from + (to - from) * amount);
}

static uint16_t mixColor(uint16_t from, uint16_t to, float amount) {
    const int r = mix((from >> 11) & 31, (to >> 11) & 31, amount);
    const int g = mix((from >> 5) & 63, (to >> 5) & 63, amount);
    const int b = mix(from & 31, to & 31, amount);
    return (uint16_t)((r << 11) | (g << 5) | b);
}

constexpr int WAKE_PIG_X = 137, WAKE_PIG_Y = 112;

// This is the covered, curled body, not a rectangular quilt laid beside a
// floating head. The top follows the back and the lower edge tucks underneath
// her knees. Sitting up pushes that same duvet towards the foot of the bed.
static void quiltSpan(int y, int top, float opening, int& left, int& right) {
    const int height = 170 - top;
    const float row = (y - top) / (float)height;
    if (row < 0.08f) { left = 150; right = 177; }
    else if (row < 0.18f) { left = 139; right = 194; }
    else if (row < 0.32f) { left = 130; right = 209; }
    else if (row < 0.48f) { left = 127; right = 219; }
    else if (row < 0.66f) { left = 125; right = 227; }
    else if (row < 0.84f) { left = 128; right = 232; }
    else { left = 134; right = 234; }
    left = mix(left, 173 + (row < 0.2f ? 9 : 0), opening);
    right = mix(right, 244 - (row < 0.12f ? 10 : 0), opening);
}

static void drawQuilt(const Palette& p, int breathe, float opening) {
    const int top = mix(115 + breathe, 146, opening);
    const uint16_t patches[3][5] = {
        {p.coral, p.honey, p.sage, p.plum, p.blue},
        {p.sage, p.blue, p.coral, p.honey, p.sage},
        {p.honey, p.plum, p.sage, p.blue, p.coral}
    };
    for (int y = top; y < 170; y += 2) {
        int left, right;
        quiltSpan(y, top, opening, left, right);
        canvas.fillRect(left, y, right - left, 2, p.woodShadow);
        if (y == top || y >= 168) continue;
        for (int col = 0; col < 5; ++col) {
            const int x0 = max(left + 2, 124 + col * 24);
            const int x1 = min(right - 2, 148 + col * 24);
            if (x0 < x1) canvas.fillRect(x0, y, x1 - x0, 2,
                                        patches[((y - top) / 18) % 3][col]);
        }
        // A plush cream lining curls around her shoulder, not over her face.
        const int fold = y < top + (170 - top) * 3 / 4 ? 7 : 4;
        canvas.fillRect(left + 2, y, min(fold, right - left - 4), 2, p.cream);
        canvas.fillRect(left + 2, y, 2, 2, p.linen);
        if ((y - top) % 6 == 2) {
            for (int x = 148; x < right - 4; x += 24)
                if (x > left + fold + 2) canvas.fillRect(x, y, 1, 2, p.linen);
        }
    }
    for (int row = 0; row < 3; ++row) {
        const int y = top + 11 + row * 18;
        if (y > 164) continue;
        int left, right;
        quiltSpan(y, top, opening, left, right);
        for (int x = 160 + (row % 2) * 24; x < right - 5; x += 48) {
            if (x < left + 12) continue;
            canvas.fillRect(x - 2, y, 5, 1, p.cream);
            canvas.fillRect(x, y - 2, 1, 5, p.cream);
        }
    }
    // The overhang follows the tucked shape and casts a thin mattress shadow.
    const int hemLeft = mix(134, 173, opening), hemRight = mix(234, 244, opening);
    canvas.fillRect(hemLeft + 2, 165, hemRight - hemLeft - 4, 3, p.coral);
    canvas.fillRect(hemLeft + 2, 168, hemRight - hemLeft - 3, 2, p.pillowShade);
    for (int x = hemLeft + 8; x < hemRight - 6; x += 12)
        canvas.fillRect(x, 166, 4, 1, p.linen);
}

// Keep the original front-facing sleepy face on the pillow, then unfold it
// to the regular 4px PIG_YAWN pose as she sits up.
static void drawBedPig(const Palette& p, int breathe, float rise, bool yawn) {
    const int cx = mix(109, WAKE_PIG_X, rise);
    const int cy = mix(132 + breathe, WAKE_PIG_Y, rise);
    const uint16_t ink = mixColor(p.pigInk, 0x8208, rise);
    const uint16_t skin = mixColor(p.skin, 0xFCB4, rise);
    const uint16_t light = mixColor(p.skinLight, 0xFDD8, rise);
    const uint16_t inner = mixColor(p.inner, 0xF9D1, rise);
    const uint16_t snout = mixColor(p.snout, 0xFBEF, rise);
    auto body = [&](int x, int y, int w, int h, uint16_t color) {
        const int sx = 119 + y * 4;
        const int sy = 137 + breathe - (x + w) * 2;
        canvas.fillRect(mix(sx, cx + x * 4, rise), mix(sy, cy + y * 4, rise),
                        mix(h * 4, w * 4, rise), mix(w * 2, h * 4, rise), color);
    };
    auto head = [&](int x, int y, int w, int h, uint16_t color) {
        for (int row = 0; row < h; ++row) {
            int lean = (y + row + 6) / 3;
            int hx = mix(109 + x * 3 - lean, cx + x * 4, rise);
            int hy = mix(132 + breathe + (y + row) * 3, cy + (y + row) * 4, rise);
            int nextY = mix(132 + breathe + (y + row + 1) * 3, cy + (y + row + 1) * 4, rise);
            canvas.fillRect(hx, hy, mix(w * 3, w * 4, rise), nextY - hy, color);
        }
    };
    if (rise > 0.70f) {
        body(8, 4, 3, 1, ink); body(10, 3, 1, 3, ink); body(9, 5, 2, 1, ink);
    }
    body(-6, 3, 12, 7, ink); body(-7, 5, 14, 4, ink);
    body(-5, 3, 10, 6, skin); body(-6, 5, 12, 3, skin);
    body(-5, 9, 3, 3, ink); body(2, 9, 3, 3, ink);
    body(-4, 9, 2, 2, skin); body(2, 9, 2, 2, skin);
    const uint16_t hoof = mixColor(p.snout, 0x7187, rise);
    body(-4, 11, 2, 1, hoof); body(2, 11, 2, 1, hoof);
    if (rise > 0.15f) {
        body(-9, 1, 3, 5, ink); body(6, 1, 3, 5, ink);
        body(-8, 2, 2, 3, skin); body(6, 2, 2, 3, skin);
    }

    // Garments return progressively near the end of the stretch. The shirt
    // is below the face, just as in the normal renderer; equipped IDs stay put.
    const int clothesAlpha = (int)(smooth((rise - 0.70f) / 0.30f) * 255);
    auto clothes = [&](int slot) {
        if (!clothesAlpha) return;
        const auto* item = findCostume(equippedCostumes[slot], slot);
        if (!item) return;
        for (uint16_t i = 0; i < item->count; ++i) {
            const auto& pixel = item->pixels[i];
            canvas.fillRectAlpha(cx + pixel.x * 4, cy + pixel.y * 4,
                                 pixel.w * 4, pixel.h * 4,
                                 (uint8_t)clothesAlpha, pixel.color);
        }
    };
    clothes(1);

    head(-8,-10,5,5,ink); head(3,-10,5,5,ink);
    head(-7,-9,3,4,skin); head(4,-9,3,4,skin);
    head(-6,-8,2,2,inner); head(4,-8,2,2,inner);
    head(-8,-7,16,9,ink); head(-7,-8,14,11,ink);
    head(-6,-7,12,9,skin); head(-7,-5,14,6,skin);
    head(-4,-7,3,1,light);
    head(-5,-3,3,1,ink); head(2,yawn?-4:-3,3,1,ink);
    if(yawn) {
        head(-4,-2,1,1,WHITE); head(3,-3,2,1,WHITE); head(3,-3,1,1,ink);
    } else {
        head(-5,-2,1,1,ink); head(4,-2,1,1,ink);
    }
    head(-4,-1,8,4,ink); head(-3,0,6,2,snout);
    head(-2,0,1,1,ink); head(1,0,1,1,ink);
    head(-7,0,2,1,inner); head(5,0,2,1,inner);
    if(yawn) {
        head(-1,3,3,2,ink); head(0,4,1,1,inner);
    } else {
        head(-3,4,1,1,ink); head(-2,5,4,1,ink); head(2,4,1,1,ink);
    }
    clothes(2); clothes(0);
}

static float wakeRise(unsigned long elapsed) {
    return smooth(((float)elapsed - 120.0f) / 520.0f);
}

static void drawRoom(unsigned long now, bool waking, unsigned long elapsed) {
    const Palette p(bedroomLampOn);
    const int breathe = waking ? 0 : (sin(now * 0.0020f) > 0.15f ? 1 : 0);
    const int taps = constrain(sleepTapCount, 0, WAKE_TAP_TARGET);
    const int energy = constrain((int)pet.energy, 0, 100);
    const bool tapGlow = !waking && taps > 0 && (long)(now - sleepTapFeedbackUntil) < 0;

    canvas.fillScreen(p.wall);
    for (int x = 5; x < 320; x += 20) {
        canvas.fillRect(x, 25, 2, 126, p.stripe);
        for (int y = 34; y < 145; y += 30)
            canvas.fillRect(x + 7, y, 2, 2, p.stripe);
    }
    canvas.fillRect(0, 151, 320, 5, p.woodShadow);
    canvas.fillRect(0, 151, 320, 2, p.woodLight);
    canvas.fillRect(0, 156, 320, 37, p.floor);
    for (int y = 164; y < 193; y += 14) {
        canvas.drawFastHLine(0, y, 320, p.seam);
        for (int x = ((y / 14) % 2) * 38; x < 320; x += 76)
            canvas.drawFastVLine(x, y - 7, 7, p.seam);
    }

    // Switching off removes the amber pool AND cools every room material.
    if (bedroomLampOn) {
        canvas.fillRect(249, 83, 71, 65, rgb(244, 214, 163));
        canvas.fillRect(239, 97, 81, 37, rgb(244, 214, 163));
        canvas.fillRect(256, 100, 64, 29, rgb(251, 228, 184));
        canvas.fillTriangle(267, 115, 312, 115, 316, 182, rgb(196, 155, 113));
        canvas.fillTriangle(267, 115, 316, 182, 210, 182, rgb(196, 155, 113));
    } else {
        canvas.fillTriangle(32, 110, 99, 110, 176, 173, rgb(85, 103, 139));
        canvas.fillTriangle(32, 110, 176, 173, 117, 173, rgb(85, 103, 139));
    }

    // Moonlit window, distant hills and slow stars.
    const uint16_t night = rgb(35, 48, 82);
    canvas.fillRect(18, 42, 88, 76, p.woodShadow);
    canvas.fillRect(21, 45, 82, 70, p.woodLight);
    canvas.fillRect(25, 49, 74, 62, night);
    canvas.fillRect(25, 91, 74, 20, rgb(46, 65, 96));
    canvas.fillRect(25, 100, 23, 11, rgb(65, 79, 109));
    canvas.fillRect(43, 96, 23, 15, rgb(65, 79, 109));
    canvas.fillRect(70, 101, 29, 10, rgb(65, 79, 109));
    canvas.fillRect(72, 56, 12, 18, rgb(244, 232, 196));
    canvas.fillRect(68, 60, 20, 10, rgb(244, 232, 196));
    canvas.fillRect(78, 54, 9, 15, night);
    canvas.fillRect(84, 59, 6, 9, night);
    star(42, 63, (now / 900 % 3 == 0) ? 2 : 1, p.cream);
    canvas.fillRect(89, 80, 2, 2, p.cream);
    canvas.fillRect(53, 86, 2, 2, p.rugStitch);
    canvas.fillRect(60, 47, 4, 65, p.woodLight);
    canvas.fillRect(24, 78, 76, 4, p.woodLight);
    canvas.fillRect(60, 49, 1, 61, p.woodHi);
    canvas.fillRect(17, 115, 91, 5, p.woodHi);
    canvas.fillRect(20, 120, 85, 3, p.woodShadow);

    // Tied-back rose curtains, with pixel folds and uneven hems.
    canvas.fillRect(11, 37, 103, 4, p.woodShadow);
    canvas.fillRect(9, 36, 4, 6, p.woodHi);
    canvas.fillRect(112, 36, 4, 6, p.woodHi);
    canvas.fillRect(13, 41, 21, 41, p.curtain);
    canvas.fillRect(13, 78, 16, 40, p.curtain);
    canvas.fillRect(17, 42, 5, 72, p.curtainLight);
    canvas.fillRect(28, 42, 5, 33, p.curtainShade);
    canvas.fillRect(12, 81, 18, 5, p.gold);
    canvas.fillRect(13, 116, 11, 5, p.curtainShade);
    canvas.fillRect(26, 112, 4, 6, p.curtainShade);
    canvas.fillRect(91, 41, 22, 41, p.curtain);
    canvas.fillRect(97, 78, 16, 40, p.curtain);
    canvas.fillRect(103, 42, 5, 73, p.curtainLight);
    canvas.fillRect(92, 42, 5, 33, p.curtainShade);
    canvas.fillRect(96, 81, 18, 5, p.gold);
    canvas.fillRect(102, 116, 11, 5, p.curtainShade);
    canvas.fillRect(96, 112, 4, 6, p.curtainShade);
    canvas.fillRect(34, 41, 57, 7, p.curtainLight);
    canvas.fillRect(39, 48, 47, 3, p.curtain);

    canvas.fillRect(135, 39, 35, 30, p.woodShadow);
    canvas.fillRect(138, 42, 29, 24, p.woodHi);
    canvas.fillRect(141, 45, 23, 18, p.linen);
    canvas.fillRect(146, 49, 5, 5, p.coral);
    canvas.fillRect(154, 49, 5, 5, p.coral);
    canvas.fillRect(146, 53, 13, 4, p.coral);
    canvas.fillRect(149, 57, 7, 3, p.coral);
    canvas.fillRect(152, 60, 1, 1, p.coral);
    canvas.drawFastVLine(205, 27, 22, p.woodShadow);
    star(205, 52, 5, p.gold);
    canvas.fillRect(203, 50, 2, 2, p.cream);

    // The lamp itself is the control: no label, frame or pretend toggle.
    canvas.fillRect(271, 150, 41, 29, p.woodShadow);
    canvas.fillRect(274, 154, 35, 19, p.wood);
    canvas.drawFastHLine(275, 163, 33, p.woodLight);
    canvas.fillRect(290, 158, 6, 2, p.woodHi);
    canvas.fillRect(290, 167, 6, 2, p.woodHi);
    canvas.fillRect(269, 147, 45, 5, p.woodHi);
    canvas.fillRect(274, 178, 5, 8, p.woodShadow);
    canvas.fillRect(304, 178, 5, 8, p.woodShadow);
    canvas.fillRect(297, 140, 14, 5, p.blue);
    canvas.fillRect(298, 141, 11, 2, p.linen);
    canvas.fillRect(294, 144, 17, 3, p.coral);
    canvas.fillRect(283, 116, 4, 25, p.woodShadow);
    canvas.fillRect(284, 118, 2, 20, p.gold);
    canvas.fillRect(277, 140, 16, 4, p.woodShadow);
    canvas.fillRect(274, 144, 22, 3, p.woodLight);
    canvas.fillRect(269, 87, 31, 7, p.woodShadow);
    canvas.fillRect(265, 94, 39, 10, p.woodShadow);
    canvas.fillRect(261, 104, 47, 12, p.woodShadow);
    const uint16_t shade = bedroomLampOn ? p.gold : p.blue;
    canvas.fillRect(271, 89, 27, 7, shade);
    canvas.fillRect(267, 96, 35, 9, shade);
    canvas.fillRect(263, 105, 43, 8, shade);
    canvas.fillRect(275, 91, 6, 18, bedroomLampOn ? p.cream : p.rugStitch);
    canvas.fillRect(264, 113, 41, 3, p.woodHi);
    canvas.fillRect(278, 117, 14, 2, bedroomLampOn ? p.cream : p.woodLight);

    // Rug, solid headboard and mattress go behind the sleeping silhouette.
    canvas.fillRect(48, 178, 218, 14, p.rug);
    canvas.fillRect(53, 176, 208, 17, p.rug);
    canvas.drawFastHLine(57, 179, 200, p.rugStitch);
    canvas.drawFastHLine(57, 190, 200, p.rugStitch);
    for (int x = 57; x < 259; x += 10)
        canvas.fillRect(x, 191, 3, 2, p.rugStitch);
    canvas.fillRect(64, 108, 196, 55, p.woodShadow);
    canvas.fillRect(68, 112, 188, 47, p.wood);
    canvas.fillRect(68, 112, 188, 4, p.woodHi);
    for (int x = 82; x < 250; x += 32) {
        canvas.drawFastVLine(x, 119, 34, p.woodShadow);
        canvas.drawFastVLine(x + 1, 119, 34, p.woodLight);
    }
    canvas.fillRect(70, 148, 184, 25, p.linen);
    // Pillow corners surround the lower cheek; the little compression shadow
    // under her head makes it read as supported rather than pasted on a bed.
    canvas.fillRect(77, 128, 71, 29, p.pillowShade);
    canvas.fillRect(81, 123, 62, 32, p.cream);
    canvas.fillRect(77, 130, 70, 19, p.cream);
    canvas.fillRect(86, 119, 48, 8, p.cream);
    canvas.fillRect(80, 135, 2, 12, p.linen);
    canvas.fillRect(141, 132, 2, 15, p.linen);
    canvas.drawFastHLine(85, 152, 51, p.linen);
    const float rise = waking ? wakeRise(elapsed) : 0.0f;
    const int pillowShadow = mix(37, 0, rise);
    if (pillowShadow > 0) {
        canvas.fillRect(87, 139 + breathe, pillowShadow, 4, p.pillowShade);
        canvas.fillRect(92, 143 + breathe, max(1, pillowShadow - 8), 2, p.linen);
    }
    drawBedPig(p, breathe, rise, waking && elapsed >= 260UL);
    // Draw AFTER the actual curled body. Only the head and a tiny resting hoof
    // are outside: all of the belly, legs and tail are really under the duvet.
    const float opening = waking ? smooth(((float)elapsed - 180.0f) / 450.0f) : 0.0f;
    drawQuilt(p, breathe, opening);
    if (rise < 0.82f) {
        const int handX = mix(126, 139, rise), handY = mix(139 + breathe, 130, rise);
        const int handW = mix(12, 3, rise), handH = mix(8, 3, rise);
        canvas.fillRect(handX, handY, handW, handH, p.pigInk);
        canvas.fillRect(handX + 2, handY + 2, max(1, handW - 4), max(1, handH - 4), p.skin);
        if (handW > 7) canvas.fillRect(handX + handW - 4, handY + handH - 3, 2, 2, p.snout);
    }

    // Mattress piping and the front rail do not cut across the duvet or face.
    canvas.fillRect(70, 170, 184, 4, p.cream);
    canvas.drawFastHLine(73, 172, 178, p.pillowShade);
    canvas.fillRect(65, 175, 194, 11, p.woodShadow);
    canvas.fillRect(69, 177, 186, 6, p.woodLight);
    canvas.drawFastHLine(73, 177, 178, p.woodHi);
    canvas.drawFastHLine(80, 181, 57, p.wood);
    canvas.drawFastHLine(166, 181, 77, p.wood);
    for (int x = 60; x <= 254; x += 194) {
        canvas.fillRect(x, 105, 10, 81, p.woodShadow);
        canvas.fillRect(x + 2, 108, 5, 74, p.woodLight);
        canvas.fillRect(x - 2, 102, 14, 5, p.woodHi);
        canvas.fillRect(x + 1, 184, 7, 8, p.woodShadow);
    }

    if (!waking && taps == 0) {
        const int drift = (int)((now % 2400UL) / 1200UL);
        sleepyZ(137, 95 - drift, 5, p.cream);
        sleepyZ(151, 83 - drift, 7, p.linen);
        sleepyZ(176, 72 - drift, 9, (now / 800 % 3 == 0) ? p.cream : p.gold);
    } else if (tapGlow) {
        star(84, 100, 3, p.cream);
        star(147, 85, 2, p.gold);
        canvas.drawFastHLine(66, 187, 188, p.gold);
    } else if (waking && elapsed >= 260UL && elapsed < 600UL) {
        star(153, 100, 2, p.cream);
    }

    // Fixed UI bands stay separate from all furniture and the lamp target.
    canvas.fillRect(0, 0, 320, 24, p.ink);
    canvas.drawFastHLine(0, 23, 320, p.woodLight);
    star(12, 10, 2, p.gold);
    canvas.setTextSize(1);
    canvas.setTextColor(p.cream);
    canvas.setCursor(25, 5);
    canvas.print(waking ? "小猪婷 · 早安" : "小猪婷 · 晚安");
    canvas.fillRect(232, 9, 3, 6, p.linen);
    canvas.fillTriangle(235, 9, 241, 5, 241, 18, p.linen);
    if (muted) canvas.drawLine(231, 5, 245, 19, p.gold);
    else {
        canvas.drawLine(245, 8, 248, 11, p.gold);
        canvas.drawLine(248, 11, 245, 15, p.gold);
    }
    canvas.setCursor(252, 5);
    canvas.print(muted ? "静音好梦" : "轻声呼噜");

    canvas.fillRect(0, 193, 320, 20, tapGlow ? p.cream : p.linen);
    canvas.drawFastHLine(0, 193, 320, p.woodLight);
    canvas.setTextColor(p.ink);
    const char* hint = waking ? "唔…伸个小懒腰" : "快速连点5次唤醒";
    canvas.setCursor((320 - canvas.textWidth(hint)) / 2, 196);
    canvas.print(hint);
    canvas.fillRect(0, 213, 320, 27, p.ink);
    canvas.setTextColor(p.cream);
    canvas.setCursor(12, 218); canvas.print("精力");
    canvas.setCursor(45, 218); canvas.print(energy);
    canvas.fillRect(74, 222, 78, 7, p.woodShadow);
    const int energyWidth = 78 * energy / 100;
    if (energyWidth > 0) canvas.fillRect(74, 222, energyWidth, 7, p.gold);
    canvas.drawFastVLine(160, 218, 15, p.woodShadow);
    canvas.setCursor(169, 218);
    canvas.printf("唤醒 %d/%d", taps, WAKE_TAP_TARGET);
    for (int i = 0; i < WAKE_TAP_TARGET; ++i) {
        const int x = 239 + i * 14;
        canvas.fillRect(x, 220, 10, 10, i < taps ? p.gold : p.woodShadow);
        canvas.fillRect(x + 2, 222, 6, 6, i < taps ? p.cream : p.ink);
    }
}

static PigPose homePose(unsigned long now) {
    return (long)(petEnjoyUntil - now) > 0 ? PIG_PETTED :
           pet.mood == MOOD_EXCITED ? PIG_HAPPY : PIG_IDLE;
}

static int homeBob(unsigned long now, PigPose pose) {
    if (pose == PIG_HAPPY) return -4 - (int)(fabsf(sinf(now * 0.007f)) * 5.0f);
    if (pose == PIG_IDLE) return (int)(sinf(now * 0.003f) * 2.0f);
    return 0;
}
} // namespace cozyBedroom

// Match the visible silhouette, including its dark border, stand and base.
// Light cast on the wall, the cabinet, and the empty former label are NOT the
// lamp. Half-open bounds exactly match fillRect; (286,98) stays in the shade.
bool bedroomLampHit(int x, int y) {
    // The right bedpost is in front of the far-left shade border. Its visible
    // pixels must remain bedding touches, even inside the lamp's rough bounds.
    if ((x >= 252 && x < 266 && y >= 102 && y < 107) ||
        (x >= 254 && x < 264 && y >= 105 && y < 186)) return false;
    static const int16_t parts[][4] = {
        {269, 87, 31, 7}, {265, 94, 39, 10}, {261, 104, 47, 12},
        {278, 117, 14, 2}, {283, 116, 4, 25}, {277, 140, 16, 4}, {274, 144, 22, 3}
    };
    for (const auto& part : parts) {
        if (x >= part[0] && x < part[0] + part[2] &&
            y >= part[1] && y < part[1] + part[3]) return true;
    }
    return false;
}

void drawCozyBedroom() {
    cozyBedroom::drawRoom(millis(), false, 0);
    canvas.pushSprite(0, 0);
}

void drawBedroomWake(unsigned long elapsed) {
    const unsigned long now = millis();
    if (elapsed < 720UL) {
        cozyBedroom::drawRoom(now, true, elapsed);
    } else {
        const PigPose pose = cozyBedroom::homePose(now);
        if (elapsed >= 1380UL) {
            // The final 120ms is already the exact current home, including
            // scenery, wardrobe, mood, UI and its ordinary animation pose.
            drawHomeFrame(HOME_PIG_X, HOME_PIG_Y, pet.mood, pose);
        } else {
            const float t = (elapsed - 720UL) / 660.0f;
            const float travel = t * t * (3.0f - 2.0f * t);
            const int landingY = HOME_PIG_Y + cozyBedroom::homeBob(now, pose);
            const int x = (int)(cozyBedroom::WAKE_PIG_X + (HOME_PIG_X - cozyBedroom::WAKE_PIG_X) * travel + 0.5f);
            const int y = (int)(cozyBedroom::WAKE_PIG_Y + (landingY - cozyBedroom::WAKE_PIG_Y) * travel
                               - 24.0f * sinf(t * 3.14159265f) + 0.5f);
            // drawHomeFrame draws exactly ONE pig at this supplied position.
            // PIG_INTRO suppresses a floating ground shadow during the hop.
            drawHomeFrame(x, y, pet.mood, t<0.78f ? PIG_YAWN : PIG_INTRO);
        }
    }
    // A brief warm dawn bridges the room change beneath the SAME fully
    // stretched pig. No sprite, blocking delay, cut to a different-sized pig,
    // or smoke screen. By 860ms the real home is completely revealed.
    if (elapsed > 600UL && elapsed < 860UL) {
        const float light = elapsed < 720UL ?
            cozyBedroom::smooth((elapsed - 600UL) / 120.0f) :
            1.0f - cozyBedroom::smooth((elapsed - 720UL) / 140.0f);
        canvas.fillRectAlpha(0, 0, 320, 240, (uint8_t)(light * 255), cozyBedroom::rgb(255, 241, 214));
        if (elapsed < 720UL) {
            const cozyBedroom::Palette p(bedroomLampOn);
            cozyBedroom::drawBedPig(p, 0, cozyBedroom::wakeRise(elapsed), true);
        } else {
            const float t = (elapsed - 720UL) / 660.0f;
            const float travel = cozyBedroom::smooth(t);
            const PigPose pose = cozyBedroom::homePose(now);
            const int landingY = HOME_PIG_Y + cozyBedroom::homeBob(now, pose);
            const int x = cozyBedroom::mix(cozyBedroom::WAKE_PIG_X, HOME_PIG_X, travel);
            const int y = (int)(cozyBedroom::WAKE_PIG_Y + (landingY - cozyBedroom::WAKE_PIG_Y) * travel
                               - 24.0f * sinf(t * 3.14159265f) + 0.5f);
            drawPixelPig(canvas, x, y, pet.mood, PIG_YAWN);
        }
    }
    canvas.pushSprite(0, 0);
}
