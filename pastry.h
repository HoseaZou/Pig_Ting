#pragma once
// Recipe book over the main market's real stock. Included after snack_stock.h
// and leisure.h's shared drawing/input helpers.
enum PastryPhase { PASTRY_MENU,PASTRY_DETAIL,PASTRY_MAKE,PASTRY_SERVE,PASTRY_RESULT };
enum PastryAction {
    PASTRY_BATTER,PASTRY_FILL,PASTRY_BAKE,PASTRY_PIPE,
    PASTRY_CARAMEL,PASTRY_CUSTARD,PASTRY_STEAM,PASTRY_UNMOLD,
    PASTRY_BOBA,PASTRY_BREW,PASTRY_SHAKE,PASTRY_TOP_BOBA,
    PASTRY_BERRY,PASTRY_MATCHA,PASTRY_LAYER,PASTRY_MILK_CAP
};
struct PastryPlan {
    const char* name; const char* subtitle; PastryAction steps[4];
};
const PastryPlan PASTRY_PLANS[]={
    {"草莓纸杯蛋糕","拌糊 / 烘烤",{PASTRY_BATTER,PASTRY_FILL,PASTRY_BAKE,PASTRY_PIPE}},
    {"焦糖布丁","熬糖 / 慢蒸",{PASTRY_CARAMEL,PASTRY_CUSTARD,PASTRY_STEAM,PASTRY_UNMOLD}},
    {"黑糖珍珠奶茶","煮珠 / 摇茶",{PASTRY_BOBA,PASTRY_BREW,PASTRY_SHAKE,PASTRY_TOP_BOBA}},
    {"草莓抹茶拿铁","捣莓 / 分层",{PASTRY_BERRY,PASTRY_MATCHA,PASTRY_LAYER,PASTRY_MILK_CAP}}
};
const char* const PASTRY_ACTION_NAMES[]={
    "拌面糊","倒入纸杯","烤至金黄","奶油裱花","熬焦糖","调蛋奶液","盖盖慢蒸","放凉脱模",
    "煮熟珍珠","浸泡红茶","加奶摇匀","舀入珍珠","捣碎草莓","茶筅打沫","分层倒入","挤出奶盖"
};
const uint16_t PAS_BG=0xFFF4,PAS_INK=0x514A,PAS_ROSE=0xD96E,PAS_MINT=0xA5D4,PAS_PINK=0xFBD8,PAS_WOOD=0xD52F;
const uint32_t PASTRY_MAKE_MS=1800;
bool pastryActive=false,pastryRewarded=false,pastryIngredientsUsed=false,pastryPrepareFailed=false,pastryShopping=false;
PastryPhase pastryPhase=PASTRY_MENU;
int pastrySelection=0,pastryStep=0;
int pastrySatietyGain=0,pastryHappyGain=0;
unsigned long pastryPhaseStarted=0;

bool pastryInside(int x,int y,int left,int top,int width,int height) {
    return x>=left && x<left+width && y>=top && y<top+height;
}
void pastryGuardTouch() {
    ignoreTouchUntilRelease=M5.Touch.getCount()>0;
    btnCooldown=millis()+80;
}
int pastryIngredientAt(int slot) {
    for(int id=0;id<SNACK_GOOD_COUNT;++id) if(snackNeed(pastrySelection,id)) {
        if(slot--==0) return id;
    }
    return -1;
}
int pastryIngredientCount() {
    int count=0;
    for(int id=0;id<SNACK_GOOD_COUNT;++id) if(snackNeed(pastrySelection,id)) ++count;
    return count;
}
uint16_t pastryPurchaseAmount(int id) { return snackTopUp(pastrySelection,id); }
PastryAction pastryAction() { return PASTRY_PLANS[pastrySelection].steps[pastryStep]; }
void resetPastry() {
    // Stock belongs to the main market; resetting a scene must never clear it.
    pastryActive=false;pastryPhase=PASTRY_MENU;pastrySelection=pastryStep=0;
    pastryShopping=pastryRewarded=pastryIngredientsUsed=pastryPrepareFailed=false;
    pastrySatietyGain=pastryHappyGain=0;pastryPhaseStarted=0;
}
bool pastryWaitingToFeed() {
    return pastryIngredientsUsed && !pastryRewarded && (pastryPhase==PASTRY_MAKE || pastryPhase==PASTRY_SERVE);
}
void openPastry() {
    if(!pastryWaitingToFeed() && !(pastryShopping && pastryPhase==PASTRY_DETAIL)) {resetPastry();pastryPhaseStarted=millis();}
    pastryShopping=false;pastryActive=true;
    pastryGuardTouch();playSfx(SFX_MENU);
}
void pastryShowMenu() {
    pastryPhase=PASTRY_MENU;pastryStep=0;
    pastryRewarded=pastryIngredientsUsed=pastryPrepareFailed=false;
    pastrySatietyGain=pastryHappyGain=0;
    pastryGuardTouch();
}
void pastrySelect(int selection) {
    if(selection<0 || selection>=4) return;
    pastrySelection=selection;pastryStep=0;
    pastryRewarded=pastryIngredientsUsed=pastryPrepareFailed=false;
    pastrySatietyGain=pastryHappyGain=0;pastryPhase=PASTRY_DETAIL;
    pastryPhaseStarted=millis();
    pastryGuardTouch();playSfx(SFX_MENU);
}
void pastryBeginMake() {
    if(!pastryActive || pastryPhase!=PASTRY_DETAIL || pastryIngredientsUsed) return;
    if(!snackCanMake(pastrySelection)) {
        pastryShopping=true;openPastryMarket();return;
    }
    if(!prepareSnack(pastrySelection)) {
        pastryPrepareFailed=true;
        pastryGuardTouch();playSfx(SFX_LOCKED);return;
    }
    pastryPrepareFailed=false;pastryIngredientsUsed=true;
    pastryPhase=PASTRY_MAKE;pastryStep=0;pastryPhaseStarted=millis();
    pastryGuardTouch();playSfx(SFX_MENU);
}
void pastryFinishMeal() {
    if(!pastryActive || pastryPhase!=PASTRY_SERVE || !pastryIngredientsUsed || pastryRewarded) return;
    pastryRewarded=true;pastryPhase=PASTRY_RESULT;pastryPhaseStarted=millis();
    settleTableMeal(false,24);
    pastrySatietyGain=lastTableMeal.hunger;pastryHappyGain=lastTableMeal.happy;
    playSfx(SFX_FEED);
    pastryGuardTouch();
}

// Also used by the shared market's ingredient cards.
void pastryIngredientIcon(int x,int y,int id) {
    if(id==PASTRY_STRAWBERRY) {foodIcon(x,y,0,11);return;}
    if(id==PASTRY_EGG) {
        canvas.fillEllipse(x,y,9,12,0xFFDB);canvas.fillEllipse(x-3,y-4,3,5,WHITE);
    } else if(id==PASTRY_MILK || id==PASTRY_CREAM) {
        canvas.fillRoundRect(x-8,y-9,16,22,3,WHITE);canvas.fillRect(x-5,y-14,10,6,id==PASTRY_MILK?0x8D7A:PAS_PINK);
        canvas.fillRect(x-8,y,16,8,id==PASTRY_MILK?0x8D7A:0xF2B4);canvas.fillCircle(x,y+4,3,WHITE);
    } else if(id==PASTRY_SUGAR || id==PASTRY_BROWN_SUGAR) {
        uint16_t shade=id==PASTRY_SUGAR?0xEF7D:0x9B69;
        canvas.fillRoundRect(x-11,y-1,12,12,2,shade);canvas.fillRoundRect(x+1,y-6,12,12,2,shade);
        canvas.drawRect(x-11,y-1,12,12,0xB48D);canvas.drawRect(x+1,y-6,12,12,0xB48D);
        canvas.fillRect(x-7,y+2,3,3,WHITE);
    } else if(id==PASTRY_PEARLS) {
        canvas.fillEllipse(x,y+5,15,8,0x9D7A);canvas.fillEllipse(x,y,15,5,0xEFFF);
        for(int i=0;i<6;++i) canvas.fillCircle(x-8+(i%3)*8,y-3+(i/3)*6,3,0x69E6);
    } else if(id==PASTRY_TEA) {
        canvas.drawLine(x-3,y-14,x-3,y-6,0x9B69);canvas.fillRoundRect(x-10,y-6,17,20,3,0xD52E);
        canvas.fillRect(x+2,y-15,10,8,0x7BF0);canvas.drawLine(x-3,y-14,x+3,y-11,0x9B69);
        canvas.fillEllipse(x-2,y+4,5,3,0x6BA8);
    } else if(id==PASTRY_MATCHA_POWDER) {
        canvas.fillRoundRect(x-11,y-9,22,22,3,0x8C6B);canvas.fillEllipse(x,y-9,11,4,0xC675);
        canvas.fillRect(x-6,y-3,12,9,0xFFDB);canvas.fillEllipse(x,y+1,4,2,0x6BCA);
    } else {
        canvas.fillRoundRect(x-11,y-12,22,26,3,0xF6D7);canvas.fillRect(x-11,y-10,22,4,0xC4AF);
        canvas.fillRect(x-7,y-2,14,11,WHITE);canvas.drawLine(x-3,y+7,x+3,y,0x9B69);
    }
}
void pastryProductIcon(int x,int y,int kind,float scale=1.0f) {
    if(kind==0) {
        canvas.fillTriangle(x-18*scale,y+1*scale,x-12*scale,y+23*scale,x+13*scale,y+23*scale,0xEB2F);
        canvas.fillTriangle(x-18*scale,y+1*scale,x+18*scale,y+1*scale,x+13*scale,y+23*scale,0xEB2F);
        for(int i=-2;i<=2;++i) canvas.drawLine(x+i*6*scale,y+4*scale,x+i*4*scale,y+21*scale,0xC24C);
        canvas.fillEllipse(x,y,20*scale,8*scale,0xF5D0);
        canvas.fillEllipse(x,y-5*scale,18*scale,7*scale,WHITE);
        canvas.fillEllipse(x,y-12*scale,12*scale,7*scale,0xFFBE);
        canvas.fillEllipse(x,y-18*scale,6*scale,5*scale,WHITE);
        foodIcon(x+5*scale,y-24*scale,0,5*scale);
    } else if(kind==1) {
        canvas.fillEllipse(x,y+17*scale,27*scale,8*scale,0xC67A);
        canvas.fillEllipse(x,y+15*scale,24*scale,6*scale,WHITE);
        canvas.fillTriangle(x-20*scale,y+9*scale,x-13*scale,y-18*scale,x+13*scale,y-18*scale,0xFF12);
        canvas.fillTriangle(x-20*scale,y+9*scale,x+20*scale,y+9*scale,x+13*scale,y-18*scale,0xFF12);
        canvas.fillEllipse(x,y+9*scale,20*scale,5*scale,0xFF12);
        canvas.fillEllipse(x,y-18*scale,13*scale,4*scale,0xA2E7);
        canvas.fillRect(x+6*scale,y-17*scale,3*scale,10*scale,0xA2E7);
        canvas.fillEllipse(x-2*scale,y-21*scale,6*scale,3*scale,WHITE);
    } else {
        canvas.fillRoundRect(x-17*scale,y-24*scale,34*scale,48*scale,5*scale,0xB67B);
        canvas.fillRoundRect(x-14*scale,y-21*scale,28*scale,42*scale,3*scale,kind==2?0xDD70:0xFFF0);
        if(kind==2) {
            for(int i=0;i<8;++i) canvas.fillCircle(x-9*scale+(i%3)*9*scale,y+10*scale+(i/3)*4*scale,3*scale,0x5985);
            for(int i=0;i<3;++i) canvas.drawLine(x-10*scale+i*9*scale,y-8*scale,x-7*scale+i*8*scale,y+7*scale,0x9B49);
        } else {
            canvas.fillRect(x-14*scale,y+8*scale,28*scale,10*scale,0xF310);
            canvas.fillRect(x-14*scale,y-18*scale,28*scale,13*scale,0x8CAB);
        }
        canvas.fillEllipse(x,y-22*scale,17*scale,4*scale,WHITE);
        canvas.fillRect(x+6*scale,y-40*scale,4*scale,29*scale,kind==2?0xE276:0x6BCA);
        if(kind==3) {
            canvas.fillEllipse(x,y-26*scale,15*scale,6*scale,0xFFBE);
            foodIcon(x-10*scale,y-29*scale,0,5*scale);
        }
    }
}
#include "dining.h"
void pastryDrawHeader(const char* detail) {
    canvas.fillScreen(PAS_BG);canvas.setTextSize(1);canvas.fillRect(0,0,320,27,WHITE);
    leisureText(8,6,"点心配方",PAS_INK);leisureText(169,6,detail,PAS_ROSE);drawMuteIcon(292,2);
}
void pastryDrawMenu() {
    pastryDrawHeader("");
    // Keep all four original card hit areas, including (65/230, 60/105).
    for(int i=0;i<4;++i) {
        int x=8+(i%2)*156,y=33+(i/2)*61;
        canvas.fillRoundRect(x+2,y+3,148,54,7,0xE6D3);canvas.fillRoundRect(x,y,148,54,7,WHITE);
        canvas.fillRoundRect(x,y,49,54,7,i<2?PAS_PINK:0xD733);pastryProductIcon(x+25,y+30,i,0.65f);
        leisureText(x+55,y+8,PASTRY_PLANS[i].name,PAS_INK);leisureText(x+55,y+31,PASTRY_PLANS[i].subtitle,0x8BEE);
    }
}
void pastryDrawDetail() {
    pastryDrawHeader(PASTRY_PLANS[pastrySelection].name);
    for(int slot=0;slot<6;++slot) {
        int id=pastryIngredientAt(slot),x=6+(slot%2)*158,y=33+(slot/2)*38;
        if(id<0) continue;
        uint16_t buy=pastryPurchaseAmount(id);
        canvas.fillRoundRect(x,y,150,34,5,buy?WHITE:0xDF37);
        canvas.drawRoundRect(x,y,150,34,5,buy?0xE6D3:0x7C8E);
        pastryIngredientIcon(x+16,y+17,id);leisureText(x+33,y+3,SNACK_GOODS[id].name,PAS_INK);
        canvas.setTextColor(buy?PAS_ROSE:0x5BAA);canvas.setCursor(x+94,y+3);
        if(buy) canvas.printf("缺%u%s",(unsigned)(snackNeed(pastrySelection,id)-snackStock[id]),SNACK_GOODS[id].unit);
        else canvas.print("够用");
        canvas.setTextColor(PAS_INK);canvas.setCursor(x+32,y+17);
        canvas.printf("有%u /需%u%s",(unsigned)snackStock[id],(unsigned)snackNeed(pastrySelection,id),SNACK_GOODS[id].unit);
    }
}
void pastryDrawJug(int x,int y,uint16_t liquid) {
    canvas.fillRoundRect(x-15,y-21,29,39,4,0xB67B);canvas.fillRect(x-11,y-10,21,24,liquid);
    canvas.drawCircle(x-20,y-4,8,PAS_INK);canvas.fillTriangle(x+10,y-20,x+23,y-17,x+11,y-10,0xB67B);
    canvas.drawFastHLine(x-8,y-3,12,WHITE);canvas.drawFastHLine(x-8,y+5,8,WHITE);
}
void pastryDrawBowl(float progress,uint16_t liquid,bool matcha=false) {
    canvas.fillEllipse(206,119,68,22,0xC67A);canvas.fillEllipse(206,110,65,22,WHITE);
    canvas.fillEllipse(206,109,58,17,liquid);
    for(int i=0;i<4;++i) {
        float angle=(progress*720+i*90)*PI/180.0f;
        canvas.fillEllipse(206+cosf(angle)*33,109+sinf(angle)*9,matcha?4:8,2,matcha?0xD797:0xFFF3);
    }
    int tx=206+cosf(progress*PI*4)*27,ty=102+sinf(progress*PI*4)*9;
    uint16_t tool=matcha?0xC52E:0x93CE;
    canvas.drawLine(tx,ty,tx+19,ty-31,tool);
    for(int i=-2;i<=2;++i) canvas.drawLine(tx+i*2,ty-4,tx+i*3-3,ty+9,tool);
}
void pastryDrawPot(uint16_t liquid,bool lid=false) {
    canvas.fillRoundRect(154,88,104,43,9,0x8D7A);canvas.drawFastHLine(141,103,15,PAS_INK);canvas.drawFastHLine(257,103,15,PAS_INK);
    canvas.fillEllipse(206,90,52,13,0x5AAB);canvas.fillEllipse(206,89,45,9,liquid);
    if(lid) {canvas.fillEllipse(206,88,54,15,0xB67B);canvas.fillCircle(206,72,6,PAS_INK);}
    for(int i=0;i<3;++i) {
        int rise=(millis()/40+i*7)%20;
        canvas.drawLine(181+i*24,70-rise,186+i*24,62-rise,0xBDF7);
        canvas.drawLine(186+i*24,62-rise,182+i*24,56-rise,0xBDF7);
        canvas.fillTriangle(175+i*25,135,183+i*25,126,191+i*25,135,0xFBA5);
    }
    canvas.fillRect(164,134,83,5,PAS_INK);
}
void pastryDrawCup(int x,int y,bool milkTea=false) {
    canvas.fillRoundRect(x-24,y-38,48,75,6,0xB67B);canvas.fillRoundRect(x-20,y-34,40,67,4,0xFFF0);
    if(milkTea) {
        canvas.fillRect(x-20,y-29,40,59,0xDD70);
        for(int i=0;i<8;++i) canvas.fillCircle(x-13+(i%4)*9,y+17+(i/4)*7,3,0x5985);
    } else {
        canvas.fillRect(x-20,y+17,40,14,0xF310);canvas.fillRect(x-20,y-30,40,23,0x8CAB);
    }
    canvas.drawFastHLine(x-20,y-33,40,WHITE);
}
void pastryDrawMake() {
    pastryDrawHeader(PASTRY_PLANS[pastrySelection].name);
    canvas.fillRoundRect(8,33,93,114,6,0xF737);
    for(int step=0;step<4;++step) {
        int y=42+step*27;canvas.fillCircle(18,y+5,4,step<=pastryStep?PAS_ROSE:0xD5B0);
        leisureText(28,y,PASTRY_ACTION_NAMES[PASTRY_PLANS[pastrySelection].steps[step]],step==pastryStep?PAS_ROSE:PAS_INK);
    }
    canvas.fillRoundRect(108,33,204,114,8,WHITE);canvas.fillRect(112,139,196,5,PAS_WOOD);
    leisureText(121,39,PASTRY_ACTION_NAMES[pastryAction()],PAS_INK);
    uint32_t elapsed=millis()-pastryPhaseStarted;
    float p=(elapsed%(PASTRY_MAKE_MS/4))/(float)(PASTRY_MAKE_MS/4);
    PastryAction action=pastryAction();
    if(action==PASTRY_BATTER || action==PASTRY_CUSTARD || action==PASTRY_MATCHA) {
        pastryDrawBowl(p,action==PASTRY_MATCHA?0x8CAB:0xFF12,action==PASTRY_MATCHA);
    } else if(action==PASTRY_FILL) {
        pastryDrawJug(140,79,0xFF12);int target=min(2,(int)(p*3));
        for(int i=0;i<3;++i) {
            int x=173+i*52;
            canvas.fillTriangle(x-17,113,x-12,135,x+12,135,0xEB2F);canvas.fillTriangle(x-17,113,x+17,113,x+12,135,0xEB2F);
            canvas.fillEllipse(x,113,17,6,i<=target?0xFF12:0xD4AB);
        }
        canvas.drawLine(155,83,173+target*52,112,0xE5AC);
    } else if(action==PASTRY_BAKE) {
        canvas.fillRoundRect(132,61,157,75,7,0xC552);canvas.fillRoundRect(142,77,125,49,5,0x514A);
        for(int i=0;i<3;++i) {
            canvas.fillRect(155+i*36,108,23,15,PAS_ROSE);canvas.fillEllipse(166+i*36,107,14,5+(int)(p*6),p>.4f?0xED2A:0xFF12);
        }
        canvas.fillRoundRect(273,81,9,39,3,PAS_INK);leisureText(150,63,"170 C",PAS_INK);
    } else if(action==PASTRY_PIPE) {
        canvas.fillEllipse(206,133,51,7,0xC67A);canvas.fillRect(181,110,50,22,0xEB2F);canvas.fillEllipse(206,109,27,8,0xED2A);
        for(int i=0;i<=int(p*4);++i) canvas.fillEllipse(206,105-i*8,24-i*5,6,WHITE);
        int tipY=101-int(p*3)*8;canvas.fillTriangle(206,tipY,231,tipY-29,247,tipY-19,PAS_PINK);
        if(p>.75f) foodIcon(206,78,0,8);
    } else if(action==PASTRY_CARAMEL || action==PASTRY_BOBA || action==PASTRY_STEAM) {
        pastryDrawPot(action==PASTRY_CARAMEL?(p>.45f?0xC3E7:0xF5CD):action==PASTRY_BOBA?0x9B69:0xFF12,action==PASTRY_STEAM);
        if(action==PASTRY_BOBA) for(int i=0;i<7;++i) canvas.fillCircle(174+(i%4)*21,87+(int)(sinf(p*PI*4+i)*5),4,0x5985);
        if(action==PASTRY_CARAMEL) for(int i=0;i<4;++i) canvas.drawCircle(180+i*17,88+(i%2)*3,2+(int)(p*3),0xFFE8);
    } else if(action==PASTRY_UNMOLD) {
        pastryProductIcon(206,112,1,0.95f);
        if(p<.8f) {int y=81-(int)(p*32);canvas.fillRoundRect(181,y,50,33,6,0xB67B);canvas.fillEllipse(206,y,25,6,0xD6FB);}
    } else if(action==PASTRY_BREW) {
        pastryDrawCup(206,104,true);canvas.fillRect(186,77,40,55,0xB3CA);
        int y=82+(int)(sinf(p*PI*4)*13);canvas.drawLine(206,57,206,y-10,PAS_INK);
        canvas.fillRoundRect(198,y-10,16,21,3,0x9B69);canvas.fillRect(202,y-6,7,9,0xC52E);
    } else if(action==PASTRY_SHAKE) {
        int x=206+(int)(sinf(p*PI*6)*26);
        canvas.fillRoundRect(x-24,74,48,61,8,0xB67B);canvas.fillRect(x-20,91,40,38,0xDD70);
        canvas.fillRoundRect(x-25,65,50,14,4,PAS_ROSE);canvas.fillRect(x-10,58,20,9,PAS_ROSE);
        for(int i=0;i<4;++i) canvas.fillCircle(x-13+i*9,94+(int)(sinf(p*PI*6+i)*6),3,0xFFF1);
        canvas.fillTriangle(127,101,140,94,140,108,PAS_ROSE);canvas.fillTriangle(286,101,273,94,273,108,PAS_ROSE);
    } else if(action==PASTRY_TOP_BOBA) {
        pastryDrawCup(231,102,true);pastryIngredientIcon(140,111,PASTRY_PEARLS);
        canvas.drawLine(137,65,216,69,0x9B69);canvas.fillEllipse(222,70,11,5,0x69E6);
        for(int i=0;i<3;++i) canvas.fillCircle(224+i*6,76+((int)(p*52)+i*14)%52,4,0x5985);
    } else if(action==PASTRY_BERRY) {
        pastryDrawBowl(p,p>.4f?0xF310:PAS_PINK);
        for(int i=0;i<max(1,6-(int)(p*6));++i) foodIcon(174+(i%3)*29,103+(i/3)*12,0,7);
        int y=78+(int)(sinf(p*PI*6)*9);canvas.fillRoundRect(199,y-20,11,37,4,PAS_WOOD);canvas.fillEllipse(204,y+17,10,5,PAS_WOOD);
    } else if(action==PASTRY_LAYER) {
        pastryDrawCup(240,103);pastryDrawJug(140,80,p<.5f?0xFFF0:0x8CAB);
        int green=(int)(max(0.0f,p-.5f)*46);canvas.fillRect(220,73,40,23,0xFFF0);
        if(green) canvas.fillRect(220,96-green,40,green,0x8CAB);
        canvas.drawLine(159,70,240,75,p<.5f?0xFFF0:0x8CAB);
    } else if(action==PASTRY_MILK_CAP) {
        pastryDrawCup(206,103);int radius=6+(int)(p*17);
        canvas.fillEllipse(206,70,radius,7,0xFFBE);canvas.fillEllipse(206,65,max(4,radius-6),5,WHITE);
        canvas.fillTriangle(206,63,191,43,220,43,PAS_PINK);canvas.fillRect(203,61,6,8,0x93CE);
        if(p>.7f) foodIcon(190,67,0,8);
    }
    canvas.fillRoundRect(8,150,304,4,2,0xE6D3);
    canvas.fillRect(8,150,min(304,(int)(elapsed*304/PASTRY_MAKE_MS)),4,PAS_ROSE);
}
void pastryDrawServe() {
    bool result=pastryPhase==PASTRY_RESULT;
    canvas.fillScreen(PAS_BG);drawDiningTable(PASTRY_PLANS[pastrySelection].name,true,pastrySelection,result);
    if(result) {
        canvas.setTextColor(PAS_INK);canvas.setCursor(9,157);
        canvas.printf("饱腹 +%d    开心 +%d",pastrySatietyGain,pastryHappyGain);
    }
}
void drawPastry() {
    needRedraw=false;
    int button=leisureButton();const auto& t=M5.Touch.getDetail(0);bool pressed=leisurePress();
    if(button==1) {pastryActive=false;returnToKitchen();return;}
    if(pressed && t.x>=286 && t.y<26 && pastryPhase!=PASTRY_SERVE && pastryPhase!=PASTRY_RESULT) {setMuted(!muted);pressed=false;}
    if(pastryPhase==PASTRY_MAKE) {
        uint32_t elapsed=millis()-pastryPhaseStarted;
        if(elapsed>=PASTRY_MAKE_MS) {
            pastryPhase=PASTRY_SERVE;pastryPhaseStarted=millis();
            pastryGuardTouch();pressed=false;button=-1;playSfx(SFX_CLEAN);
        } else pastryStep=min(3,(int)(elapsed*4/PASTRY_MAKE_MS));
    }
    if(pastryPhase==PASTRY_MENU) {
        if(pressed && t.x>=8 && t.x<312 && t.y>=33 && t.y<148) {
            int col=(t.x-8)/156,row=(t.y-33)/61;
            if((t.x-8)%156<148 && (t.y-33)%61<54) pastrySelect(row*2+col);
        }
    } else if(pastryPhase==PASTRY_DETAIL) {
        if(button==0) pastryBeginMake();
        else if(button==2) {pastryShowMenu();playSfx(SFX_MENU);}
    } else if(pastryPhase==PASTRY_SERVE) {
        if(button==0 || (pressed && diningHit(t.x,t.y))) pastryFinishMeal();
    } else if(pastryPhase==PASTRY_RESULT && (button==0 || button==2)) {
        pastryShowMenu();playSfx(SFX_MENU);
    }

    if(pastryPhase==PASTRY_MENU) pastryDrawMenu();
    else if(pastryPhase==PASTRY_DETAIL) pastryDrawDetail();
    else if(pastryPhase==PASTRY_MAKE) pastryDrawMake();
    else pastryDrawServe();
    if(pastryPhase==PASTRY_DETAIL) {
        canvas.setTextColor(PAS_ROSE);canvas.setCursor(8,157);
        int missing=snackMissingKinds(pastrySelection);
        if(pastryPrepareFailed) canvas.print("库存保存失败，请重试");
        else if(missing) canvas.printf("缺%d样原料",missing);
    }
    const char* left=pastryPhase==PASTRY_DETAIL?(snackCanMake(pastrySelection)?"开始制作":"去菜场"):
        pastryPhase==PASTRY_MAKE?"制作中":pastryPhase==PASTRY_SERVE?"喂小猪婷":pastryPhase==PASTRY_RESULT?"再选配方":"";
    drawButtons(left,"回厨房",pastryPhase==PASTRY_DETAIL?"换配方":"");
    if(pastryPhase==PASTRY_DETAIL || pastryPhase==PASTRY_SERVE) {
        canvas.fillRoundRect(12,178,82,28,8,PAS_ROSE);canvas.setTextColor(WHITE);
        canvas.setCursor(53-canvas.textWidth(left)/2,185);canvas.print(left);
    }
    canvas.pushSprite(0,0);
}
