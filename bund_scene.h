#pragma once

// Included inside home_scene_detail, after Painter, rgb, cloud and disc.
inline void shanghai(Painter& p, bool night) {
    const uint16_t sky = night ? rgb(15, 23, 49) : rgb(130, 190, 218);
    const uint16_t skyMid = night ? rgb(23, 34, 65) : rgb(166, 210, 226);
    const uint16_t haze = night ? rgb(42, 51, 79) : rgb(214, 229, 219);
    const uint16_t distant = night ? rgb(30, 47, 74) : rgb(137, 174, 185);
    const uint16_t ink = night ? rgb(19, 30, 52) : rgb(57, 99, 117);
    const uint16_t steel = night ? rgb(48, 90, 119) : rgb(102, 153, 171);
    const uint16_t steelShade = night ? rgb(27, 54, 86) : rgb(71, 123, 148);
    const uint16_t steelLight = night ? rgb(103, 193, 209) : rgb(198, 225, 223);
    const uint16_t river = night ? rgb(20, 49, 77) : rgb(73, 145, 173);
    const uint16_t wave = night ? rgb(43, 87, 113) : rgb(132, 190, 198);
    const uint16_t stone = night ? rgb(144, 110, 81) : rgb(224, 202, 159);
    const uint16_t stoneShade = night ? rgb(81, 75, 72) : rgb(174, 160, 130);
    const uint16_t limestone = night ? rgb(244, 191, 113) : rgb(255, 232, 186);
    const uint16_t glass = night ? rgb(255, 213, 129) : rgb(61, 104, 113);
    const uint16_t pearlRim = night ? rgb(87, 46, 91) : rgb(118, 83, 105);
    const uint16_t pearl = night ? rgb(238, 89, 163) : rgb(208, 133, 151);
    const uint16_t pearlShade = night ? rgb(165, 55, 130) : rgb(165, 100, 129);
    const uint16_t pearlLight = night ? rgb(255, 181, 193) : rgb(255, 207, 198);

    p.rect(0, 0, 320, 200, sky);
    p.rect(0, 32, 320, 43, skyMid);
    p.rect(0, 75, 320, 63, haze);
    if (night) {
        static const uint16_t stars[][2] = {
            {27, 16}, {91, 10}, {116, 33}, {144, 16}, {175, 6},
            {238, 17}, {258, 7}, {317, 33}, {15, 57}, {131, 56}
        };
        for (const auto& star : stars)
            p.rect(star[0], star[1], 2, 2, rgb(155, 186, 205));
        disc(p, 61, 26, rgb(244, 228, 181));
        disc(p, 67, 22, sky);
        p.rect(171, 5, 8, 2, rgb(210, 226, 217));
        p.rect(174, 2, 2, 8, rgb(210, 226, 217));
        cloud(p, 93, 58, 46, rgb(48, 57, 82), rgb(42, 51, 79));
    } else {
        disc(p, 57, 25, rgb(250, 215, 146));
        disc(p, 57, 23, rgb(255, 237, 186));
        cloud(p, 91, 12, 53, rgb(249, 246, 223), rgb(203, 224, 224));
        cloud(p, 14, 47, 42, rgb(237, 241, 224), rgb(188, 218, 220));
        cloud(p, 230, 5, 41, rgb(238, 244, 229), rgb(199, 222, 224));
        // Two angular gulls, small enough to stay part of the skyline.
        p.rect(153, 38, 5, 2, rgb(91, 140, 159));
        p.rect(158, 40, 4, 2, rgb(91, 140, 159));
        p.rect(162, 38, 5, 2, rgb(91, 140, 159));
        p.rect(112, 52, 4, 2, rgb(109, 157, 169));
        p.rect(116, 54, 3, 2, rgb(109, 157, 169));
        p.rect(119, 52, 4, 2, rgb(109, 157, 169));
    }

    // A low, hazy city ties the old Bund to the far bank of the Huangpu.
    static const uint16_t skyline[][3] = {
        {0, 104, 17}, {21, 96, 13}, {37, 107, 20}, {63, 99, 18},
        {87, 107, 22}, {115, 97, 12}, {130, 106, 17}, {152, 92, 14},
        {170, 101, 18}, {228, 105, 13}, {254, 96, 11}, {311, 92, 9}
    };
    for (const auto& block : skyline) {
        p.rect(block[0], block[1], block[2], 139 - block[1], distant);
        p.rect(block[0] + 3, block[1] - 3, block[2] - 6, 3, distant);
        if (night) p.rect(block[0] + 3, 126, block[2] - 6, 2, rgb(137, 139, 135));
    }
    p.rect(0, 136, 320, 5, ink);
    p.rect(0, 139, 320, 61, river);
    p.rect(0, 141, 320, 16, night ? rgb(24, 56, 83) : rgb(87, 156, 179));
    p.rect(0, 181, 320, 19, night ? rgb(18, 42, 67) : rgb(64, 134, 163));
    p.rect(137, 138, 183, 2, night ? rgb(176, 157, 111) : rgb(195, 212, 188));
    for (int row = 0; row < 7; ++row) {
        for (int col = 0; col < 7; ++col) {
            const int x = (col * 49 + row * 19 + 7) % 320;
            p.rect(x, 145 + row * 8, 7 + (col + row) % 4 * 4, 2,
                   (col + row) % 3 == 0 ? wave : river);
        }
    }

    // Jin Mao's wedding-cake crown, the open trapezoid of the World Financial
    // Center, and a tapering glass Shanghai Tower are distinct little shapes.
    p.rect(232, 108, 8, 28, steelShade);
    p.rect(238, 81, 21, 55, steelShade);
    p.rect(240, 70, 17, 12, steel);
    p.rect(242, 62, 13, 10, steel);
    p.rect(244, 56, 9, 8, steel);
    p.rect(247, 48, 3, 10, steelLight);
    p.rect(241, 83, 6, 52, steel);
    p.rect(249, 73, 3, 62, steelLight);
    for (int y = 76; y < 136; y += 8) {
        const int inset = y < 84 ? 3 : 0;
        p.rect(239 + inset, y, 18 - inset * 2, 2, steelLight);
        p.rect(252, y + 3, 4, 2, night ? rgb(156, 191, 193) : rgb(139, 182, 192));
    }
    p.rect(263, 39, 20, 97, steelShade);
    p.rect(267, 35, 12, 5, steelLight);
    p.rect(263, 40, 3, 96, steelLight);
    p.rect(266, 52, 12, 84, steel);
    p.rect(267, 42, 11, 9, skyMid);
    p.rect(267, 50, 11, 2, ink);
    p.rect(279, 39, 4, 97, steelShade);
    p.rect(276, 53, 2, 82, steelLight);
    for (int y = 59; y < 134; y += 9) {
        p.rect(268, y, 6, 2, night ? rgb(127, 177, 192) : rgb(152, 196, 204));
        p.rect(280, y + 3, 2, 2, steel);
    }
    for (int tier = 0; tier < 8; ++tier) {
        const int x = tier < 4 ? 284 - tier / 2 : 282 + (tier - 3) / 2;
        const int y = 28 + tier * 14;
        const int width = 10 + tier * 2;
        p.rect(x, y, width, 14, steel);
        p.rect(x + width - 5, y, 5, 14, steelShade);
        p.rect(x + 2, y, 3, 12, steelLight);
        p.rect(x + 5, y + 10, width - 9, 2,
               night ? rgb(91, 155, 183) : rgb(161, 203, 207));
    }
    p.rect(287, 22, 4, 7, steelLight);
    p.rect(285, 26, 8, 4, steel);
    p.rect(312, 115, 8, 23, steelShade);
    p.rect(301, 135, 19, 4, ink);

    // The Pearl is deliberately at x208, clear of the x160 window mullion.
    // Both broad spheres also sit above the horizontal rail at logical y94.
    p.rect(207, 7, 2, 20, night ? rgb(250, 191, 184) : rgb(239, 230, 203));
    p.rect(206, 23, 4, 14, steelLight);
    p.rect(204, 31, 8, 11, steel);
    p.rect(205, 48, 6, 81, steelShade);
    p.rect(205, 51, 2, 20, steelLight);
    p.rect(205, 93, 7, 40, steel);
    p.rect(207, 95, 2, 36, steelLight);
    for (int step = 0; step < 8; ++step) {
        p.rect(201 - step * 2, 94 + step * 5, 5, 6, steelShade);
        p.rect(211 + step * 2, 94 + step * 5, 5, 6, steel);
        p.rect(201 - step * 2, 94 + step * 5, 2, 5, steelLight);
    }
    p.rect(187, 132, 43, 5, ink);
    p.rect(192, 129, 33, 5, steel);
    p.rect(194, 129, 29, 2, steelLight);

    // Lower observation sphere: stepped outline, a silver equator and a hot
    // pink / dusty rose shadow give it volume without smooth vector circles.
    p.rect(200, 62, 16, 3, pearlRim);
    p.rect(195, 65, 26, 4, pearlRim);
    p.rect(191, 69, 34, 17, pearlRim);
    p.rect(195, 86, 26, 5, pearlRim);
    p.rect(200, 91, 16, 3, pearlRim);
    p.rect(200, 65, 16, 3, pearl);
    p.rect(196, 68, 25, 5, pearl);
    p.rect(194, 73, 28, 10, pearl);
    p.rect(198, 83, 21, 6, pearlShade);
    p.rect(202, 89, 12, 2, pearlShade);
    p.rect(216, 71, 6, 13, pearlShade);
    p.rect(200, 67, 10, 3, pearlLight);
    p.rect(197, 71, 5, 6, pearlLight);
    p.rect(194, 77, 28, 3, night ? rgb(255, 221, 187) : rgb(241, 219, 203));
    p.rect(202, 73, 2, 13, pearlRim);
    p.rect(212, 72, 2, 15, pearlRim);
    p.rect(198, 84, 19, 2, night ? rgb(250, 121, 178) : rgb(228, 166, 168));

    // The smaller upper pearl remains seven pixels wide in the home window.
    p.rect(203, 33, 10, 3, pearlRim);
    p.rect(200, 36, 16, 4, pearlRim);
    p.rect(198, 40, 20, 8, pearlRim);
    p.rect(201, 48, 14, 4, pearlRim);
    p.rect(204, 52, 8, 2, pearlRim);
    p.rect(203, 36, 10, 3, pearlLight);
    p.rect(201, 39, 14, 8, pearl);
    p.rect(204, 47, 10, 3, pearlShade);
    p.rect(211, 39, 4, 8, pearlShade);
    p.rect(200, 43, 16, 2, night ? rgb(255, 226, 188) : rgb(249, 225, 207));
    p.rect(203, 39, 3, 4, pearlLight);
    if (night) {
        p.rect(207, 6, 2, 3, rgb(255, 126, 117));
        p.rect(205, 56, 6, 2, rgb(227, 146, 195));
        p.rect(205, 60, 6, 2, rgb(227, 146, 195));
    }

    // Warm limestone facades on the near bank. Their large roofs and clock
    // face carry the architecture; tiny windows are secondary at 112x70.
    auto window = [&](int x, int y, int w, int h) {
        p.rect(x, y, w, h, ink);
        p.rect(x + 1, y + 1, w - 2, h - 1, glass);
        p.rect(x + 2, y - 2, w - 4, 2, ink);
        p.rect(x, y + h, w + 1, 2, limestone);
        if (!night) p.rect(x + 2, y + 2, 2, h - 3, rgb(116, 154, 153));
    };
    p.rect(0, 112, 36, 44, stoneShade);
    p.rect(0, 116, 33, 38, stone);
    p.rect(0, 108, 35, 5, limestone);
    p.rect(0, 104, 30, 4, stone);
    p.rect(0, 128, 35, 3, limestone);
    for (int x = 4; x < 34; x += 11) {
        window(x, 119, 6, 7);
        window(x, 138, 6, 11);
    }
    p.rect(35, 106, 43, 50, stoneShade);
    p.rect(38, 109, 36, 45, stone);
    p.rect(35, 104, 43, 5, limestone);
    p.rect(39, 101, 35, 3, stone);
    p.rect(47, 77, 19, 29, stoneShade);
    p.rect(50, 78, 13, 26, stone);
    p.rect(46, 76, 21, 3, limestone);
    p.rect(50, 71, 13, 5, stoneShade);
    p.rect(53, 67, 7, 4, night ? rgb(160, 145, 104) : rgb(100, 130, 117));
    p.rect(56, 59, 2, 8, ink);
    p.rect(58, 60, 8, 3, night ? rgb(211, 118, 97) : rgb(189, 93, 83));
    p.rect(50, 82, 13, 13, ink);
    p.rect(52, 84, 9, 9, night ? rgb(255, 225, 154) : rgb(255, 237, 195));
    p.rect(56, 85, 2, 5, ink);
    p.rect(56, 88, 4, 2, ink);
    p.rect(49, 97, 15, 3, limestone);
    p.rect(37, 132, 39, 3, limestone);
    for (int x = 41; x < 75; x += 12) {
        window(x, 115, 7, 12);
        window(x, 140, 7, 12);
        p.rect(x - 2, 110, 2, 43, limestone);
    }

    // A jade pyramidal roof echoes the Peace Hotel without lettering.
    const uint16_t jade = night ? rgb(51, 108, 111) : rgb(73, 140, 126);
    p.rect(94, 80, 5, 5, jade);
    p.rect(90, 85, 13, 5, jade);
    p.rect(86, 90, 21, 6, jade);
    p.rect(82, 96, 29, 7, jade);
    p.rect(94, 85, 4, 15, night ? rgb(106, 162, 137) : rgb(130, 185, 155));
    p.rect(96, 76, 2, 5, limestone);
    p.rect(79, 103, 36, 5, limestone);
    p.rect(81, 108, 35, 47, stoneShade);
    p.rect(83, 109, 28, 45, stone);
    p.rect(83, 123, 30, 3, limestone);
    p.rect(83, 138, 30, 3, limestone);
    for (int x = 86; x < 111; x += 10) {
        window(x, 112, 5, 8);
        window(x, 128, 5, 8);
        window(x, 144, 5, 8);
    }
    p.rect(116, 126, 24, 29, stoneShade);
    p.rect(116, 122, 22, 4, limestone);
    p.rect(119, 119, 16, 3, stone);
    p.rect(117, 128, 19, 26, stone);
    window(120, 134, 6, 15);
    window(130, 134, 5, 15);

    // The stepped embankment makes the river bend toward the viewer.
    p.rect(0, 154, 143, 5, limestone);
    p.rect(0, 159, 133, 6, stoneShade);
    p.rect(0, 165, 121, 6, stoneShade);
    p.rect(0, 171, 104, 5, stoneShade);
    p.rect(0, 176, 84, 5, stoneShade);
    p.rect(0, 181, 60, 6, stoneShade);
    p.rect(0, 187, 28, 6, stoneShade);
    p.rect(0, 160, 130, 2, stone);
    p.rect(0, 167, 118, 2, stone);
    p.rect(0, 173, 101, 2, stone);
    p.rect(0, 179, 80, 2, stone);
    for (int x = 7; x < 143; x += 16) {
        p.rect(x, 151, 2, 9, ink);
        p.rect(x, 151, 3, 2, limestone);
    }
    p.rect(0, 153, 141, 2, stoneShade);
    for (int x = 24; x < 134; x += 51) {
        p.rect(x, 136, 2, 18, ink);
        p.rect(x - 2, 133, 6, 5, ink);
        p.rect(x - 1, 134, 4, 3, night ? rgb(255, 214, 135) : rgb(225, 214, 173));
    }

    // Broken horizontal reflections, never a solid vertical color smear.
    for (int row = 0; row < 7; ++row) {
        const int y = 145 + row * 8;
        const int width = 13 + row % 3 * 7;
        const int x = 208 - width / 2 + (row % 2 ? -4 : 3);
        p.rect(x, y, width, 2, night ? rgb(182, 70, 137) : rgb(166, 154, 173));
        p.rect(x + 5, y + 3, width - 9, 2,
               night ? rgb(245, 139, 169) : rgb(191, 182, 177));
        p.rect(270 + row % 3 * 5, y + 1, 12 + row % 2 * 8, 2,
               night ? rgb(66, 147, 174) : rgb(141, 186, 190));
    }
    p.rect(133, 164, 16, 2, night ? rgb(210, 160, 95) : rgb(165, 182, 169));
    p.rect(124, 175, 23, 2, night ? rgb(179, 132, 84) : rgb(161, 180, 170));
    p.rect(97, 185, 29, 2, night ? rgb(143, 109, 79) : rgb(144, 174, 171));
    p.rect(74, 194, 31, 2, night ? rgb(117, 98, 81) : rgb(129, 164, 167));

    // A distant tug and a cream, red-striped river cruiser establish scale.
    p.rect(276, 153, 30, 3, ink);
    p.rect(280, 156, 22, 2, ink);
    p.rect(285, 147, 12, 6, night ? rgb(174, 175, 154) : rgb(229, 222, 190));
    p.rect(292, 143, 3, 5, ink);
    p.rect(287, 149, 5, 2, glass);
    p.rect(271, 160, 33, 2, wave);

    const uint16_t deck = night ? rgb(210, 211, 184) : rgb(255, 243, 206);
    const uint16_t red = night ? rgb(189, 80, 103) : rgb(188, 89, 85);
    p.rect(203, 152, 2, 10, ink);
    p.rect(205, 152, 8, 3, red);
    p.rect(201, 157, 12, 8, deck);
    p.rect(203, 159, 6, 3, night ? rgb(255, 215, 132) : rgb(68, 121, 141));
    p.rect(184, 157, 5, 8, red);
    p.rect(184, 157, 5, 2, ink);
    p.rect(177, 164, 40, 7, deck);
    p.rect(172, 169, 53, 9, deck);
    p.rect(168, 177, 65, 4, red);
    p.rect(232, 174, 8, 5, red);
    p.rect(168, 181, 64, 3, ink);
    p.rect(173, 184, 53, 3, ink);
    p.rect(174, 169, 49, 2, limestone);
    for (int x = 179; x < 220; x += 8)
        p.rect(x, 172, 5, 4, night ? rgb(255, 221, 146) : rgb(66, 115, 136));
    for (int x = 182; x < 215; x += 9)
        p.rect(x, 165, 5, 3, night ? rgb(248, 207, 129) : rgb(81, 135, 150));
    p.rect(228, 176, 6, 2, deck);
    p.rect(151, 188, 73, 2, wave);
    p.rect(159, 192, 43, 2, night ? rgb(66, 110, 125) : rgb(177, 207, 202));
    p.rect(146, 184, 13, 2, wave);
}
