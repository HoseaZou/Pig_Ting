#pragma once
#include "wardrobe.h"

enum PigPose {
    PIG_IDLE,
    PIG_HAPPY,
    PIG_STUDY,
    PIG_PETTED,
    PIG_INTRO, // Opening scene supplies its own jump height and ground shadow.
    PIG_YAWN  // Half-open eyelids and a little yawn while hopping out of bed.
};

// 4px 像素网格绘制；不需要 SD 卡或额外图片，占用很少的 Flash。
void drawPixelPig(M5Canvas& c, int cx, int cy, Mood mood, PigPose pose, bool wearCostumes=true) {
    const int s = 4;
    const uint16_t outline = 0x8208;
    const uint16_t skin = (mood == MOOD_SAD || mood == MOOD_SLEEPY) ? 0xEBCF : 0xFCB4;
    const uint16_t light = 0xFDD8;
    const uint16_t inner = 0xF9D1;
    const uint16_t snout = 0xFBEF;
    const uint16_t hoof = 0x7187;
    int bob = 0;
    if (pose == PIG_HAPPY) bob = -4 - (int)(fabsf(sinf(millis() * 0.007f)) * 5.0f);
    else if (pose == PIG_IDLE) bob = (int)(sinf(millis() * 0.003f) * 2.0f);
    cy += bob;

    auto px = [&](int x, int y, int w, int h, uint16_t color) {
        c.fillRect(cx + x * s, cy + y * s, w * s, h * s, color);
    };

    // 像素影子与卷尾
    if (pose != PIG_INTRO && pose != PIG_YAWN) px(-8, 11, 16, 2, 0x2104);
    px(8, 4, 3, 1, outline); px(10, 3, 1, 3, outline); px(9, 5, 2, 1, outline);

    // 身体、腿、手
    px(-6, 3, 12, 7, outline); px(-7, 5, 14, 4, outline);
    px(-5, 3, 10, 6, skin); px(-6, 5, 12, 3, skin);
    px(-5, 9, 3, 3, outline); px(2, 9, 3, 3, outline);
    px(-4, 9, 2, 2, skin); px(2, 9, 2, 2, skin);
    px(-4, 11, 2, 1, hoof); px(2, 11, 2, 1, hoof);
    px(-9, 1, 3, 5, outline); px(6, 1, 3, 5, outline);
    px(-8, 2, 2, 3, skin); px(6, 2, 2, 3, skin);
    if (wearCostumes) drawCostume(c,cx,cy,1);

    // 耳朵和大脑袋（阶梯边缘保留像素感）
    px(-8, -10, 5, 5, outline); px(3, -10, 5, 5, outline);
    px(-7, -9, 3, 4, skin); px(4, -9, 3, 4, skin);
    px(-6, -8, 2, 2, inner); px(4, -8, 2, 2, inner);
    px(-8, -7, 16, 9, outline); px(-7, -8, 14, 11, outline);
    px(-6, -7, 12, 9, skin); px(-7, -5, 14, 6, skin);
    px(-4, -7, 3, 1, light);

    // 眼睛会眨眼，困倦时保持闭眼
    bool blink = mood == MOOD_SLEEPY || ((millis() / 2800) % 10 == 0);
    if (pose == PIG_PETTED) {
        // Upturned eyelids and warm cheeks, distinct from sleepy flat eyelids.
        for (int x : {-5, 2}) {
            px(x, -3, 1, 1, outline); px(x+1, -4, 1, 1, outline); px(x+2, -3, 1, 1, outline);
        }
        px(-6,-2,2,1,0xFB4E); px(4,-2,2,1,0xFB4E);
        // A little pixel heart lifts beside the ear.
        int hy=-9-(int)((millis()/250)%2);
        px(8,hy,1,1,inner); px(10,hy,1,1,inner);
        px(8,hy+1,3,1,inner); px(9,hy+2,1,1,inner);
    } else if(pose==PIG_YAWN) {
        px(-5,-3,3,1,outline); px(-4,-2,1,1,WHITE);
        px(2,-4,3,1,outline); px(3,-3,2,1,WHITE); px(3,-3,1,1,outline);
    } else if (blink) {
        px(-5, -3, 3, 1, outline); px(2, -3, 3, 1, outline);
    } else {
        px(-5, -4, 2, 3, WHITE); px(3, -4, 2, 3, WHITE);
        px(-4, -3, 1, 2, BLACK); px(3, -3, 1, 2, BLACK);
    }

    // 鼻子与表情
    px(-4, -1, 8, 4, outline); px(-3, 0, 6, 2, snout);
    px(-2, 0, 1, 1, outline); px(1, 0, 1, 1, outline);
    px(-7, 0, 2, 1, inner); px(5, 0, 2, 1, inner);
    if(pose==PIG_YAWN) {
        px(-1,3,3,2,outline);px(0,4,1,1,inner);
    } else if (mood == MOOD_SAD) {
        px(-2, 4, 4, 1, outline); px(-3, 5, 1, 1, outline); px(2, 5, 1, 1, outline);
    } else {
        px(-3, 4, 1, 1, outline); px(-2, 5, 4, 1, outline); px(2, 4, 1, 1, outline);
    }

    if (wearCostumes) drawCostume(c,cx,cy,2);
    if (wearCostumes) drawCostume(c,cx,cy,0);
    if (pose == PIG_STUDY) {
        // 方眼镜、书本和铅笔
        c.drawRect(cx - 24, cy - 18, 20, 14, 0xBDF7);
        c.drawRect(cx + 4, cy - 18, 20, 14, 0xBDF7);
        c.drawFastHLine(cx - 4, cy - 12, 8, 0xBDF7);
        // Connected open book: angled covers, warm pages, page edges and a spine.
        auto quad = [&](int x0,int y0,int x1,int y1,int x2,int y2,int x3,int y3,uint16_t color) {
            c.fillTriangle(cx+x0,cy+y0,cx+x1,cy+y1,cx+x2,cy+y2,color);
            c.fillTriangle(cx+x0,cy+y0,cx+x2,cy+y2,cx+x3,cy+y3,color);
        };
        quad(-34,17,0,23,0,46,-34,40,0x326C);
        quad(0,23,34,17,34,40,0,46,0x326C);
        quad(-31,19,-2,25,-2,43,-31,37,0xD5F3);
        quad(2,25,31,19,31,37,2,43,0xD5F3);
        quad(-30,19,-2,25,-2,40,-30,34,0xFF59);
        quad(2,25,30,19,30,34,2,40,0xFFF0);
        c.fillRect(cx-1,cy+24,3,21,0x8A65);
        for (int row=0; row<3; ++row) {
            c.drawLine(cx-25,cy+25+row*4,cx-7,cy+29+row*4,0xA4B0);
            c.drawLine(cx+7,cy+29+row*4,cx+25,cy+25+row*4,0xA4B0);
        }
        c.fillRect(cx+4,cy+37,3,9,0xE986); // Bookmark, not a gap between pages.
        // Hooves grip the outer edges; the pencil stays alongside the book.
        px(-9,6,2,2,outline); px(7,6,2,2,outline);
        c.fillRect(cx-35,cy+25,6,5,skin); c.fillRect(cx+29,cy+25,6,5,skin);
        c.drawLine(cx+31,cy+24,cx+41,cy+9,0xF6A6);
        c.drawLine(cx+32,cy+24,cx+42,cy+9,0xFF0B);
        c.fillRect(cx+40,cy+8,3,3,0xF9D1);
        c.fillTriangle(cx+30,cy+25,cx+33,cy+24,cx+30,cy+28,0x7187);
    }
}
