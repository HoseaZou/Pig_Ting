#pragma once
// Shared by the stove and pastry counter. Only the serving interaction owns
// the meal; rendering the room never changes the food or rolls its effects.
bool diningHit(int x,int y) {
    return (x>=182 && x<=274 && y>=37 && y<=124) || (x>=65 && x<=162 && y>=86 && y<=151);
}
void drawSavoryServing(int x,int y,int dish) {
    const bool plate=dish==DISH_TOMATO_SCRAMBLED_EGGS || dish==DISH_GREENS_TOFU || dish==DISH_PEANUT_GREENS;
    const uint16_t soup=dish==DISH_MYSTERY_STEW?0x6A30:dish==DISH_PUMPKIN_CORN_SOUP?0xFE04:
        (dish==DISH_TOMATO_EGG_SOUP || dish==DISH_TOMATO_FISH_SOUP)?0xF3A8:0xD50A;
    canvas.fillEllipse(x,y+14,42,7,0xB530);
    if(!plate) {
        canvas.fillEllipse(x,y+4,39,17,0x76F6);canvas.fillEllipse(x,y+16,21,5,0x55B0);
        canvas.fillEllipse(x,y,41,13,0xFFFD);canvas.fillEllipse(x,y,36,10,soup);
    } else {
        canvas.fillEllipse(x,y+4,45,15,0xA639);canvas.fillEllipse(x,y,45,14,0xFFFB);
        canvas.fillEllipse(x,y,38,10,0xD6DA);canvas.fillEllipse(x,y,36,8,0xFFFB);
    }
    for(int i=0;i<5;++i) {
        int a=x-22+i*11,b=y+(i%2?2:-3);
        if(dish==DISH_TOMATO_EGG_SOUP || dish==DISH_TOMATO_SCRAMBLED_EGGS) {
            if(i%2) {canvas.fillTriangle(a-7,b+3,a+4,b-7,a+7,b+4,0xE9A4);canvas.drawLine(a-2,b,a+3,b-4,0xFD4B);}
            else {canvas.fillEllipse(a,b,7,3,0xFFE8);canvas.fillEllipse(a+3,b-2,4,3,0xFE86);}
        } else if(dish==DISH_GREENS_TOFU || dish==DISH_PEANUT_GREENS) {
            canvas.fillEllipse(a-2,b,7,4,0x54EA);canvas.drawLine(a-6,b+3,a+4,b-3,0xA64A);
            if(i%2 || i==0) {
                if(dish==DISH_GREENS_TOFU) {canvas.fillRect(a,b-5,10,8,0xEF52);canvas.fillRect(a,b-5,10,3,0xFFFF);}
                else {canvas.fillEllipse(a,b-4,4,3,0xAC08);canvas.fillCircle(a+3,b-2,3,0xD509);}
            }
        } else if(dish==DISH_MYSTERY_STEW) {
            canvas.fillEllipse(a,b,4+i%3,3,i%2?0xB6C8:0xDA9B);
            canvas.drawCircle(a+2,b-5-(millis()/220+i)%3,2,0xE5DC);
        } else if(dish==DISH_PUMPKIN_CORN_SOUP) {
            canvas.fillRoundRect(a,b-2,5,4,1,0xFFE4);canvas.fillCircle(a-3,b-1,2,0xFDA4);
        } else if(dish==DISH_TOMATO_FISH_SOUP) {
            if(i%2) canvas.fillEllipse(a,b,5,3,0xFA04);
        } else {
            canvas.fillRoundRect(a-3,b-4,8,7,2,i%2?0xFC47:0xF699);
            if(dish==DISH_GARDEN_STEW) canvas.fillCircle(a+3,b,2,0xFFE5);
        }
    }
    if(dish==DISH_TOMATO_FISH_SOUP) {
        canvas.fillTriangle(x-10,y,x-19,y-6,x-18,y+4,0x966F);
        canvas.fillEllipse(x+2,y-1,14,5,0xD6D0);canvas.fillCircle(x+10,y-2,1,0x3986);
    }
    // Short wisps stay above the bowl, away from the dish-name sign.
    for(int i=0;i<2;++i) {
        int a=x-10+i*18,b=y-14-(millis()/160+i*3)%6;
        canvas.drawLine(a,b,a+3,b-4,0xFFDB);canvas.drawLine(a+3,b-4,a+1,b-8,0xFFDB);
    }
}
void drawDiningTable(const char* name,bool sweet,int product,bool eaten) {
    canvas.setTextSize(1);
    canvas.fillRect(0,0,320,156,0xF735);
    for(int x=0;x<320;x+=22) canvas.fillRect(x,0,2,115,0xEED2);
    canvas.fillRect(0,82,320,29,0xA5D2);canvas.fillRect(0,80,320,3,0x7390);
    // Menu chalkboard, linen curtains and oak high chair.
    canvas.fillRoundRect(9,10,146,57,6,0xABCA);canvas.fillRoundRect(13,14,138,49,4,0x32A9);
    leisureText(21,18,eaten?"今天的光盘":"今日上桌",0xFFE6);leisureText(21,40,name,WHITE);
    canvas.fillRect(289,8,26,53,0xFF9A);canvas.fillRect(294,13,17,42,0xAEDE);
    canvas.fillRect(302,12,2,43,WHITE);canvas.fillRect(294,31,17,2,WHITE);
    canvas.fillRoundRect(177,45,96,86,12,0x9B89);canvas.fillRoundRect(184,51,82,63,8,0xEBF2);
    canvas.drawRoundRect(188,55,74,52,7,0xFE15);
    drawPixelPig(canvas,225,81,eaten?pet.mood:MOOD_HAPPY,eaten&&pet.mood!=MOOD_SAD?PIG_PETTED:PIG_INTRO);
    // The near edge hides the legs; two forehooves rest over the tabletop.
    canvas.fillRoundRect(2,109,316,44,6,0xC529);canvas.fillRect(2,115,316,33,0xEDD0);
    canvas.drawFastHLine(6,148,308,0xA407);canvas.fillRect(0,152,320,4,0xABCA);
    canvas.fillRect(53,111,122,37,0xFFF3);
    for(int x=60;x<174;x+=15) canvas.fillRect(x,111,3,37,0xF455);
    canvas.fillRect(53,116,122,2,0xF455);canvas.fillRect(53,142,122,2,0xF455);
    for(int x:{195,251}) {
        canvas.fillRoundRect(x-6,106,13,9,3,0xABAC);canvas.fillRoundRect(x-5,105,11,7,3,0xFCB4);
    }
    if(!eaten && !sweet) drawSavoryServing(114,125,product);
    else {
        canvas.fillEllipse(114,137,41,9,0xBDB2);canvas.fillEllipse(114,134,41,9,0xFFFB);
        if(!eaten) pastryProductIcon(114,116,product,0.79f);
        else {canvas.fillRect(107,133,3,2,0xCCA9);canvas.fillRect(122,131,2,2,0xCCA9);}
    }
    canvas.fillEllipse(171,121,3,6,0xBDF7);canvas.drawLine(171,124,175,140,0x8C91);
}
