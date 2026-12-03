#pragma once
// The family kitchen owns navigation and one savory meal. Pastry keeps its own
// independent work-in-progress; neither navigation nor redrawing clears food.
enum KitchenRoomScene { KITCHEN_HOME,KITCHEN_FRIDGE,KITCHEN_MARKET,KITCHEN_STOVE,KITCHEN_RECIPES };
enum KitchenPhase { KITCHEN_ORDER,KITCHEN_HEAT,KITCHEN_PLATE,KITCHEN_SERVE,KITCHEN_RESULT };
KitchenRoomScene kitchenScene=KITCHEN_HOME;
KitchenPhase kitchenPhase=KITCHEN_ORDER;
const uint16_t KIT_BG=0xFFF4,KIT_INK=0x514A,KIT_WOOD=0xD52F,KIT_MINT=0xA5D4,
    KIT_GREEN=0x4B6A,KIT_ROSE=0xD96E,KIT_PINK=0xFBD8,KIT_LINE=0xDD6F;

// These two deterministic catalogues are also the simulator's display-list API.
// An empty stock balance stays visible, so it is always possible to find a good.
const int SNACK_SHELF[]={PANTRY_TOMATO,PASTRY_EGG,PANTRY_POTATO,PANTRY_CARROT,PANTRY_GREENS,PANTRY_TOFU,
    PANTRY_PUMPKIN,PANTRY_FISH,PANTRY_CORN,PANTRY_PEANUT,PASTRY_MILK,PASTRY_FLOUR,
    PASTRY_SUGAR,PASTRY_CREAM,PASTRY_STRAWBERRY,PASTRY_TEA,PASTRY_PEARLS,PASTRY_BROWN_SUGAR,
    PASTRY_MATCHA_POWDER};
static_assert(sizeof(SNACK_SHELF)/sizeof(SNACK_SHELF[0])==SNACK_GOOD_COUNT,"incomplete kitchen catalogue");
const int MARKET_GOODS_PER_PAGE=6,FRIDGE_GOODS_PER_PAGE=6;
const int MARKET_PAGE_COUNT=(SNACK_GOOD_COUNT+MARKET_GOODS_PER_PAGE-1)/MARKET_GOODS_PER_PAGE;
const int FRIDGE_PAGE_COUNT=MARKET_PAGE_COUNT;
bool marketHall=false,pastryMarketReturn=false;
int snackPage=0,fridgePage=0,kitchenGuidePage=0,kitchenMarketVisits=0,marketFeaturedId=PANTRY_TOMATO;
int recipe[3]={-1,-1,-1},recipeStep=0,heatQuality=0;
int kitchenDish=DISH_MYSTERY_STEW;
bool savoryIngredientsUsed=false,mealRewarded=false;
unsigned long heatStarted=0,platingStarted=0,mealFinishedAt=0;
const uint32_t KITCHEN_PLATE_MS=650;
int mealSatietyGain=0,mealHappyGain=0,mealCleanGain=0,mealEnergyGain=0;
int flyingFood=-1,foodFlyX=0,foodFlyY=0,foodFlySlot=0;
unsigned long foodFlyStarted=0;
char hallNotice[96]="",kitchenNotice[112]="";
const char* kitchenMessage="";

int kitchenMarketItemAt(int page,int slot) {
    if(page<0 || page>=MARKET_PAGE_COUNT || slot<0 || slot>=MARKET_GOODS_PER_PAGE) return -1;
    int ordinal=page*MARKET_GOODS_PER_PAGE+slot;
    return ordinal<SNACK_GOOD_COUNT ? SNACK_SHELF[ordinal] : -1;
}
int kitchenFridgeItemAt(int page,int slot) { return kitchenMarketItemAt(page,slot); }
bool kitchenInside(int x,int y,int left,int top,int width,int height) {
    return x>=left && x<left+width && y>=top && y<top+height;
}
void marketTouchGuard() {
    ignoreTouchUntilRelease=M5.Touch.getCount()>0;
    btnCooldown=millis()+90;
}
bool savoryWaitingToFeed() { return savoryIngredientsUsed && !mealRewarded; }
void kitchenSetScene(KitchenRoomScene scene) {
    kitchenScene=scene;marketHall=scene==KITCHEN_MARKET;
    pastryActive=false;flyingFood=-1;marketTouchGuard();
}
void returnToKitchen() {
    pastryMarketReturn=false;kitchenSetScene(KITCHEN_HOME);
}
void openKitchenMarket(bool fromPastry=false) {
    pastryMarketReturn=fromPastry;
    kitchenMarketVisits++;marketFeaturedId=SNACK_SHELF[(kitchenMarketVisits*7)%SNACK_GOOD_COUNT];
    hallNotice[0]=0;kitchenSetScene(KITCHEN_MARKET);playSfx(SFX_MENU);
}
void openPastryMarket() {
    openKitchenMarket(true);
    // Land on the first missing good, without buying or changing the recipe.
    for(int ordinal=0;ordinal<SNACK_GOOD_COUNT;++ordinal) {
        int id=SNACK_SHELF[ordinal];
        if(snackStock[id]<snackNeed(pastrySelection,id)) {
            snackPage=ordinal/MARKET_GOODS_PER_PAGE;break;
        }
    }
}
void resetSavoryBasket() {
    kitchenPhase=KITCHEN_ORDER;recipeStep=0;heatQuality=0;kitchenDish=DISH_MYSTERY_STEW;
    savoryIngredientsUsed=mealRewarded=false;
    for(int i=0;i<3;++i) recipe[i]=-1;
    heatStarted=platingStarted=mealFinishedAt=0;flyingFood=-1;
    mealSatietyGain=mealHappyGain=mealCleanGain=mealEnergyGain=0;
    kitchenMessage="";
}
void resetKitchen() {
    // STATE_FEED entry is navigation, not a new order. In particular, a cooked
    // meal may already have consumed stock and must survive B/home/re-entry.
    pastryMarketReturn=false;kitchenScene=KITCHEN_HOME;marketHall=false;pastryActive=false;
    flyingFood=-1;
}
int heatPosition() {
    int p=(millis()-heatStarted)%2400;
    return p<=1200 ? p/12 : (2400-p)/12;
}
void kitchenIngredientIcon(int x,int y,int id,int r=11) {
    if(id<0 || id>=SNACK_GOOD_COUNT) return;
    if(id<LEGACY_SNACK_GOOD_COUNT) {pastryIngredientIcon(x,y,id);return;}
    if(id==PANTRY_CARROT) {
        canvas.fillTriangle(x-r,y+r,x+2,y-r/2,x+r,y+2,0xFC05);
        canvas.drawLine(x+4,y-3,x+7,y-r-2,0x4D86);canvas.drawLine(x+5,y-3,x+r+2,y-6,0x76A9);
        canvas.drawLine(x-3,y+3,x,y+5,0xD345);
    } else if(id==PANTRY_POTATO) {
        canvas.fillEllipse(x,y,r,r*3/4,0xD5AC);canvas.fillCircle(x-4,y-2,2,0xB449);
        canvas.fillRect(x+2,y+2,3,2,0xA407);
    } else if(id==PANTRY_GREENS) {
        canvas.fillEllipse(x-4,y-3,r*2/3,r,0x76A9);canvas.fillEllipse(x+4,y-2,r*2/3,r,0x4DCB);
        canvas.drawLine(x-6,y-9,x,y+r,0xDF37);canvas.drawLine(x+6,y-8,x,y+r,0xDF37);
        canvas.drawLine(x,y-10,x,y+r,0xDF37);
    } else if(id==PANTRY_PEANUT) {
        canvas.fillEllipse(x-r/3,y-r/3,r*2/3,r*3/4,0xCBAA);
        canvas.fillEllipse(x+r/3,y+r/3,r*2/3,r*3/4,0xDCCC);
        canvas.drawLine(x-r/2,y-r/2,x+r/2,y+r/2,0x8A85);
    } else if(id==PANTRY_TOFU) {
        canvas.fillRect(x-r,y-r/2,r*2,r+3,0xF6B3);canvas.fillRect(x-r,y-r/2,r*2,4,0xFFF9);
        canvas.drawFastVLine(x+3,y-r/2+1,r+2,0xD5B0);canvas.drawFastHLine(x-r,y+1,r*2,0xD5B0);
    } else if(id==PANTRY_TOMATO) {
        canvas.fillCircle(x,y,r,0xF986);canvas.fillTriangle(x-r/2,y-r,x+r/2,y-r,x,y-r/3,0x4DCB);
        canvas.fillRect(x-r/2,y-r/3,3,3,0xFDD8);
    } else if(id==PANTRY_PUMPKIN) {
        canvas.fillEllipse(x,y,r,r*3/4,0xFD20);
        canvas.drawLine(x-r/3,y-r/2,x-r/3,y+r/2,0xD365);canvas.drawLine(x+r/3,y-r/2,x+r/3,y+r/2,0xD365);
        canvas.fillRect(x-2,y-r,4,5,0x4DCB);
    } else if(id==PANTRY_FISH) {
        canvas.fillTriangle(x-r,y,x-r-4,y-r/2,x-r-4,y+r/2,0x67DD);
        canvas.fillEllipse(x,y,r,r*2/3,0x9DDA);canvas.fillCircle(x+r/2,y-2,2,0x2104);
        canvas.drawLine(x,y-r/2,x+4,y,0x67DD);canvas.drawLine(x+4,y,x,y+r/2,0x67DD);
    } else if(id==PANTRY_CORN) {
        canvas.fillEllipse(x,y-1,r*2/3,r,0xFE63);
        for(int k=-4;k<=4;k+=4) canvas.drawFastHLine(x-5,y+k,10,0xE540);
        canvas.fillTriangle(x-r,y,x-1,y+r+2,x-r+1,y+r-2,0x4DCB);
        canvas.fillTriangle(x+r,y-3,x+1,y+r+2,x+r-1,y+r-2,0x7490);
    }
}
void kitchenHeader(const char* title,const char* action=nullptr) {
    canvas.fillScreen(KIT_BG);canvas.setTextSize(1);canvas.fillRect(0,0,320,29,WHITE);
    leisureText(9,7,title,KIT_INK);
    if(action) {
        canvas.fillRoundRect(232,3,54,23,5,KIT_MINT);
        int width=canvas.textWidth(action);leisureText(259-width/2,7,action,KIT_GREEN);
    }
    drawMuteIcon(292,3);
}
void kitchenPageHeader(const char* title,int page,int pages) {
    char counter[16];snprintf(counter,sizeof(counter),"%d/%d >",page+1,pages);
    kitchenHeader(title,counter);
}
void kitchenFooter(const char* left,const char* middle,const char* right,const char* hint) {
    drawButtons(left,middle,right);
    if(hint) leisureText(12,216,hint,0x8BEE);
}
void kitchenDrawHome() {
    kitchenHeader("婷家的小厨房");
    canvas.fillRect(0,29,320,111,0xF7B5);
    // Pale tile backsplash, a sunny window, hanging tools and a little plant.
    for(int y=37;y<137;y+=25) canvas.drawFastHLine(0,y,320,0xEF12);
    for(int x=0;x<320;x+=32) canvas.drawFastVLine(x,29,108,0xEF12);
    canvas.fillRoundRect(116,35,85,41,5,WHITE);canvas.fillRect(121,39,75,32,0xB77C);
    canvas.fillCircle(177,48,8,0xFF16);canvas.fillEllipse(143,65,26,10,0xA5D4);
    canvas.fillRect(157,39,3,33,WHITE);canvas.fillRect(120,55,77,3,WHITE);
    canvas.drawFastHLine(21,40,74,0x9B69);
    for(int i=0;i<3;++i) {
        canvas.drawLine(32+i*25,41,32+i*25,56,KIT_INK);
        if(i==1) canvas.drawCircle(57,62,7,KIT_INK);
        else canvas.fillRoundRect(27+i*25,55,10,15,3,i?0xB67B:KIT_WOOD);
    }
    canvas.fillRoundRect(213,58,19,17,3,0xD96E);
    canvas.fillEllipse(216,50,5,10,0x5C6C);canvas.fillEllipse(228,50,5,10,0x7D6D);
    canvas.drawLine(222,50,222,62,KIT_GREEN);
    canvas.fillRect(0,137,320,37,0xE5D2);
    for(int y=142;y<174;y+=14) canvas.drawFastHLine(0,y,320,KIT_WOOD);
    // The two counters are separate destinations, with food waiting badges.
    canvas.fillRoundRect(11,81,105,71,6,0xB68E);canvas.fillRect(9,76,109,10,KIT_WOOD);
    canvas.fillRoundRect(23,91,81,51,5,0x6AEB);canvas.fillRoundRect(31,100,65,32,4,0x3988);
    canvas.fillCircle(40,94,2,0xFF16);canvas.fillCircle(85,94,2,0xFBD8);
    canvas.fillEllipse(65,76,29,8,0x514A);canvas.fillRoundRect(39,65,52,12,4,0x9DB7);
    canvas.fillEllipse(65,65,26,6,0x3988);canvas.drawFastHLine(90,69,17,KIT_INK);
    if(savoryWaitingToFeed()) {
        int rise=(millis()/80)%9;
        canvas.drawLine(53,61-rise,57,55-rise,WHITE);canvas.drawLine(73,58-rise,69,51-rise,WHITE);
    }
    canvas.fillRoundRect(125,85,115,67,6,KIT_PINK);canvas.fillRect(122,79,120,10,KIT_WOOD);
    canvas.drawFastVLine(182,89,59,0xD3AD);canvas.fillCircle(173,114,2,KIT_ROSE);canvas.fillCircle(192,114,2,KIT_ROSE);
    canvas.fillEllipse(180,77,28,7,WHITE);pastryProductIcon(179,62,0,0.43f);
    canvas.fillRoundRect(135,58,19,20,3,0xFFDB);canvas.drawLine(144,56,150,43,KIT_INK);
    // A full-height fridge, with an unmistakable handle and a shopping note.
    canvas.fillRoundRect(249,36,61,116,7,0xB67B);canvas.fillRoundRect(253,39,53,108,5,0xEFFF);
    canvas.drawFastHLine(253,75,53,0xAD76);canvas.fillRoundRect(258,56,4,13,2,KIT_GREEN);
    canvas.fillRoundRect(258,87,4,24,2,KIT_GREEN);canvas.fillRect(277,88,22,29,0xFF16);
    canvas.fillCircle(288,89,2,KIT_ROSE);canvas.drawFastHLine(281,98,14,KIT_WOOD);canvas.drawFastHLine(281,105,11,KIT_WOOD);
    canvas.fillRoundRect(18,126,92,21,4,savoryWaitingToFeed()?0xFF16:WHITE);
    canvas.fillRoundRect(132,126,100,21,4,pastryWaitingToFeed()?0xFF16:WHITE);
    leisureText(26,129,savoryWaitingToFeed()?(kitchenPhase==KITCHEN_SERVE?"饭菜等你":"继续掌勺"):"炉灶 · 做菜",KIT_INK);
    leisureText(142,129,pastryWaitingToFeed()?"点心留好啦":"点心工作台",KIT_INK);
    leisureText(261,128,"冰箱",KIT_GREEN);
    if(savoryWaitingToFeed()) leisureText(12,157,dishName(kitchenDish),KIT_INK);
    kitchenFooter("看冰箱","回家","去菜场",nullptr);
}
int kitchenShelfSlotAt(int x,int y,bool market) {
    int top=market?65:38,step=market?48:52;
    if(x<7 || x>=313 || y<top || y>=top+step*2) return -1;
    int dx=x-7,dy=y-top,col=dx/104,row=dy/step;
    return col<3 && row<2 && dx%104<98 && dy%step<(market?43:47) ? row*3+col : -1;
}
void kitchenDrawShelfCard(int id,int x,int y,bool market) {
    const auto& good=SNACK_GOODS[id];
    if(market) {
        // A shallow wooden produce crate: visible slats, corner joints, a pile
        // of raw goods and two small paper tags, rather than a white UI card.
        canvas.fillRoundRect(x,y,98,43,3,0xDDEF);
        canvas.drawRoundRect(x,y,98,43,3,0xA367);
        canvas.fillRect(x+2,y+1,94,4,0xEDD3);
        canvas.drawFastHLine(x+2,y+20,94,0xBD0A);canvas.drawFastHLine(x+2,y+39,94,0xBD0A);
        canvas.drawLine(x+4,y+31,x+12,y+40,0xA367);canvas.drawLine(x+85,y+40,x+94,y+31,0xA367);
        canvas.fillCircle(x+5,y+7,1,0x8A66);canvas.fillCircle(x+92,y+7,1,0x8A66);
        kitchenIngredientIcon(x+13,y+20,id,8);kitchenIngredientIcon(x+24,y+29,id,8);
        canvas.fillRoundRect(x+36,y+4,57,16,2,0xFFDB);
        canvas.drawRoundRect(x+36,y+4,57,16,2,0xC4AB);
        leisureText(x+39,y+5,good.name,KIT_INK);
        canvas.fillRoundRect(x+37,y+25,56,15,2,0xFFF3);
        canvas.setTextColor(KIT_ROSE);canvas.setCursor(x+40,y+25);
        canvas.printf("+%u%s",(unsigned)good.pack,good.unit);
        return;
    }
    uint16_t portion=savoryPortion(id),selected=0;
    for(int i=0;i<recipeStep;++i) if(recipe[i]==id) ++selected;
    uint16_t shade=market?WHITE:snackStock[id]?0xEFFF:0xEF3A;
    canvas.fillRoundRect(x,y,98,market?43:47,6,shade);
    canvas.drawRoundRect(x,y,98,market?43:47,6,selected && !market?KIT_GREEN:KIT_LINE);
    kitchenIngredientIcon(x+16,y+21,id,10);
    leisureText(x+31,y+4,good.name,KIT_INK);
    canvas.setTextColor(market?KIT_ROSE:snackStock[id]?KIT_GREEN:0x9C30);canvas.setCursor(x+31,y+24);
    canvas.printf(market?"+%u%s":"有%u%s",market?(unsigned)good.pack:(unsigned)snackStock[id],good.unit);
    if(!market && selected && kitchenPhase==KITCHEN_ORDER) {
        canvas.fillCircle(x+88,y+8,7,KIT_GREEN);canvas.setTextColor(WHITE);canvas.setCursor(x+85,y+1);canvas.printf("%u",(unsigned)selected);
    }
    if(!market && !portion) {canvas.fillRect(x+2,y+4,3,11,KIT_ROSE);}
}
void kitchenDrawFridge() {
    kitchenPageHeader("冰箱",fridgePage,FRIDGE_PAGE_COUNT);
    for(int slot=0;slot<FRIDGE_GOODS_PER_PAGE;++slot) {
        int id=kitchenFridgeItemAt(fridgePage,slot);
        if(id>=0) kitchenDrawShelfCard(id,7+(slot%3)*104,38+(slot/3)*52,false);
    }
    canvas.fillRoundRect(7,144,306,29,5,0xE5D2);
    canvas.setTextColor(KIT_INK);canvas.setCursor(14,151);canvas.printf("备菜 %d/3",recipeStep);
    for(int i=0;i<3;++i) {
        int x=83+i*70;canvas.fillRoundRect(x,146,62,24,4,WHITE);
        if(i<recipeStep) kitchenIngredientIcon(x+31,158,recipe[i],8);
        else leisureText(x+27,149,"+",KIT_LINE);
    }
    if(flyingFood>=0 && millis()-foodFlyStarted<350) {
        float p=(millis()-foodFlyStarted)/350.0f;
        int x=foodFlyX+(int)((114+foodFlySlot*70-foodFlyX)*p);
        int y=foodFlyY+(int)((158-foodFlyY)*p)-(int)(sinf(p*PI)*24);
        kitchenIngredientIcon(x,y,flyingFood,10);
    }
    kitchenFooter(savoryWaitingToFeed()?"回料理":"去烹饪","回厨房","去菜场",kitchenMessage);
}
void kitchenDrawMarket() {
    kitchenPageHeader("小猪菜场",snackPage,MARKET_PAGE_COUNT);
    canvas.setTextColor(KIT_GREEN);canvas.setCursor(100,7);
    if(coinWalletAvailable()) canvas.printf("金币 %lu",(unsigned long)coinBalance());
    else canvas.print("钱包读取失败");
    canvas.fillRect(0,29,320,145,0xF6B1);
    canvas.fillRect(3,42,314,116,0xE6B1);
    canvas.fillRect(1,38,4,136,0xA3A7);canvas.fillRect(315,38,4,136,0xA3A7);
    canvas.fillRect(4,108,312,5,0xAC49);canvas.fillRect(4,156,312,18,0xE5B0);
    // The striped canvas and the smiling stall keeper belong to the market,
    // not the pantry grid. Neither is allowed to obscure an ingredient label.
    for(int i=0;i<16;++i) {
        uint16_t c=i%2?0xEE73:0x7C91;
        canvas.fillRect(i*20,29,20,8,c);canvas.fillRoundRect(i*20,34,20,10,4,c);
    }
    canvas.fillRoundRect(10,53,29,11,4,0x7C91);
    canvas.fillCircle(24,51,10,0xFED8);canvas.fillCircle(15,50,3,0xF4B2);canvas.fillCircle(33,50,3,0xF4B2);
    canvas.fillCircle(20,50,1,KIT_INK);canvas.fillCircle(28,50,1,KIT_INK);
    canvas.drawLine(22,55,26,55,KIT_ROSE);canvas.fillEllipse(24,42,15,3,0xD5AC);
    canvas.fillRoundRect(45,44,267,18,3,0xF7D5);
    canvas.setTextColor(KIT_GREEN);canvas.setCursor(52,46);
    canvas.printf("推荐：%s · 每包%u金币",SNACK_GOODS[marketFeaturedId].name,(unsigned)SNACK_PACK_PRICE);
    for(int slot=0;slot<MARKET_GOODS_PER_PAGE;++slot) {
        int id=kitchenMarketItemAt(snackPage,slot);
        if(id>=0) kitchenDrawShelfCard(id,7+(slot%3)*104,65+(slot/3)*48,true);
    }
    if(hallNotice[0]) leisureText(9,158,hallNotice,KIT_INK);
    kitchenFooter("上一页",pastryMarketReturn?"回配方":"回厨房","下一页",nullptr);
}
void kitchenDrawOrder() {
    kitchenHeader("炉灶","冰箱");
    canvas.fillRoundRect(9,35,302,43,7,WHITE);
    if(recipeStep>=2) {
        canvas.setTextColor(KIT_INK);canvas.setCursor(18,40);canvas.printf("这次要做：%s",dishName(matchDish(recipe,recipeStep)));
        leisureText(18,60,dishCanMake(recipe,recipeStep)?"原料够用":"原料不足",dishCanMake(recipe,recipeStep)?KIT_GREEN:KIT_ROSE);
    }
    for(int i=0;i<3;++i) {
        int x=12+i*101;canvas.fillRoundRect(x,86,94,60,7,0xE5D2);
        canvas.fillEllipse(x+47,111,31,10,WHITE);canvas.fillEllipse(x+47,109,27,7,0xF7B5);
        if(i<recipeStep) {
            kitchenIngredientIcon(x+47,104,recipe[i],11);
            const char* name=SNACK_GOODS[recipe[i]].name;
            leisureText(x+47-canvas.textWidth(name)/2,127,name,KIT_INK);
        } else {leisureText(x+42,98,"+",0xAC4F);leisureText(x+26,127,"待取料",0xAC4F);}
    }
    leisureText(9,157,kitchenMessage,KIT_INK);
    kitchenFooter("确认下锅","回厨房","看食谱",nullptr);
}
void kitchenDrawHeat() {
    kitchenHeader(dishName(kitchenDish));leisureText(218,7,"掌勺中",KIT_ROSE);
    for(int i=0;i<recipeStep;++i) kitchenIngredientIcon(216+i*29,47,recipe[i],8);
    canvas.fillRoundRect(111,83,98,36,9,0x8D7A);
    canvas.drawFastHLine(98,98,14,KIT_INK);canvas.drawFastHLine(208,98,14,KIT_INK);
    canvas.fillEllipse(160,83,49,13,0x3988);
    for(int i=0;i<recipeStep;++i) {
        float angle=(millis()-heatStarted)*0.006f+i*2.0944f;
        kitchenIngredientIcon(160+(int)(cosf(angle)*29),82+(int)(sinf(angle)*7),recipe[i],7);
        int steam=(millis()/65+i*7)%17;
        canvas.drawLine(138+i*20,71-steam,143+i*20,64-steam,0xAD76);
    }
    int stir=(int)(sinf((millis()-heatStarted)*0.008f)*12);
    canvas.drawLine(173+stir,83,207+stir,58,KIT_WOOD);canvas.fillEllipse(173+stir,83,7,3,KIT_WOOD);
    canvas.fillTriangle(134,124,142,112,150,124,0xFD20);canvas.fillTriangle(170,124,178,111,186,124,0xF986);
    canvas.fillRoundRect(32,133,256,20,6,0xD365);
    canvas.fillRect(101,133,118,20,0xDF08);canvas.fillRect(137,133,46,20,0x5E93);
    int marker=32+heatPosition()*256/100;
    canvas.fillTriangle(marker-5,125,marker+5,125,marker,133,KIT_INK);
    kitchenFooter("起锅","回厨房","看冰箱",nullptr);
}
void kitchenDrawPlating() {
    kitchenHeader("料理出锅啦");leisureText(155,7,dishName(kitchenDish),KIT_ROSE);
    canvas.fillRect(0,137,320,37,0xE5D2);canvas.fillEllipse(213,134,57,12,WHITE);
    canvas.fillEllipse(213,132,49,9,0xF7B5);
    canvas.fillRoundRect(61,65,86,28,7,0x8D7A);canvas.fillEllipse(104,66,43,10,0x3988);
    canvas.drawFastHLine(49,77,13,KIT_INK);canvas.drawFastHLine(145,77,13,KIT_INK);
    uint32_t elapsed=millis()-platingStarted;
    for(int i=0;i<recipeStep;++i) {
        float p=constrain(((int)elapsed-i*55)/480.0f,0.0f,1.0f);
        int x=104+(int)((195+i*17-104)*p),y=66+(int)((126-66)*p)-(int)(sinf(p*PI)*48);
        kitchenIngredientIcon(x,y,recipe[i],10);
    }
    kitchenFooter("出锅中","回厨房","看冰箱",nullptr);
}
void kitchenDrawTable() {
    bool result=kitchenPhase==KITCHEN_RESULT;
    canvas.fillScreen(KIT_BG);canvas.setTextSize(1);
    drawDiningTable(dishName(kitchenDish),false,kitchenDish,result);
    if(result) {
        canvas.setTextColor(KIT_INK);canvas.setCursor(9,157);canvas.printf("饱腹 %+d    开心 %+d",mealSatietyGain,mealHappyGain);
        kitchenFooter("再做一餐","回厨房","看食谱",nullptr);
        canvas.setTextColor(KIT_INK);canvas.setCursor(12,216);canvas.printf("清洁 %+d    精力 %+d",mealCleanGain,mealEnergyGain);
    } else {
        leisureText(9,157,"饭菜已上桌",KIT_INK);
        kitchenFooter("喂小猪婷","回厨房","看冰箱",nullptr);
    }
}
void kitchenDrawGuide() {
    const auto& plan=DISH_GUIDES[kitchenGuidePage];
    kitchenPageHeader("家常菜谱",kitchenGuidePage,DISH_GUIDE_COUNT);
    canvas.fillRoundRect(9,35,302,117,7,WHITE);
    leisureText(20,42,dishName(plan.dish),KIT_ROSE);
    canvas.setTextColor(0x8BEE);canvas.setCursor(240,42);canvas.printf("%u份原料",(unsigned)plan.count);
    for(int slot=0;slot<plan.count;++slot) {
        int id=plan.ids[slot],y=68+slot*27;
        kitchenIngredientIcon(30,y+8,id,9);leisureText(49,y,SNACK_GOODS[id].name,KIT_INK);
        canvas.setTextColor(KIT_GREEN);canvas.setCursor(142,y);canvas.printf("1份 %u%s",(unsigned)savoryPortion(id),SNACK_GOODS[id].unit);
        bool enough=snackStock[id]>=dishNeed(plan.ids,plan.count,id);
        leisureText(266,y,enough?"够用":"缺料",enough?KIT_GREEN:KIT_ROSE);
    }
    kitchenFooter(savoryWaitingToFeed()?"回料理":"按这张配","回炉灶","下一道",nullptr);
}
void kitchenRemoveSelection(int slot) {
    if(kitchenPhase!=KITCHEN_ORDER || savoryIngredientsUsed || slot<0 || slot>=recipeStep) return;
    for(int i=slot;i<recipeStep-1;++i) recipe[i]=recipe[i+1];
    recipe[--recipeStep]=-1;flyingFood=-1;
    kitchenMessage="已放回备菜格；冰箱库存没有变";playSfx(SFX_MENU);
}
void kitchenPickIngredient(int id,int sourceX,int sourceY) {
    if(id<0 || id>=SNACK_GOOD_COUNT) return;
    if(savoryWaitingToFeed() || kitchenPhase==KITCHEN_RESULT) {
        kitchenMessage="这一餐已留好";playSfx(SFX_LOCKED);return;
    }
    if(!savoryPortion(id)) {
        kitchenMessage="这是点心原料";playSfx(SFX_MENU);return;
    }
    if(recipeStep>=3) {kitchenMessage="备菜已满";playSfx(SFX_FULL);return;}
    // dishNeed intentionally accepts complete 2..3-slot meals only. Count
    // manually here as the first selected slot is still an incomplete meal.
    unsigned required=savoryPortion(id);
    for(int i=0;i<recipeStep;++i) if(recipe[i]==id) required+=savoryPortion(id);
    if(snackStock[id]<required) {
        snprintf(kitchenNotice,sizeof(kitchenNotice),"%s不足一份",SNACK_GOODS[id].name);
        kitchenMessage=kitchenNotice;playSfx(SFX_LOCKED);return;
    }
    flyingFood=id;foodFlySlot=recipeStep;foodFlyX=sourceX;foodFlyY=sourceY;foodFlyStarted=millis();
    recipe[recipeStep++]=id;
    if(recipeStep>=2) {
        snprintf(kitchenNotice,sizeof(kitchenNotice),"目标：%s",dishName(matchDish(recipe,recipeStep)));
        kitchenMessage=kitchenNotice;
    } else kitchenMessage="已取一份";
    playSfx(SFX_MENU);
}
void kitchenBeginCook() {
    if(kitchenPhase!=KITCHEN_ORDER || savoryIngredientsUsed) return;
    if(recipeStep<2 || recipeStep>3) {
        kitchenMessage="需要2～3份原料";playSfx(SFX_LOCKED);return;
    }
    if(!dishCanMake(recipe,recipeStep)) {
        kitchenMessage="原料不足；不会扣库存";playSfx(SFX_LOCKED);return;
    }
    if(!prepareDish(recipe,recipeStep)) {
        kitchenMessage="库存保存失败，原料未扣；请重试";playSfx(SFX_LOCKED);marketTouchGuard();return;
    }
    savoryIngredientsUsed=true;kitchenDish=matchDish(recipe,recipeStep);
    kitchenPhase=KITCHEN_HEAT;heatStarted=millis();flyingFood=-1;
    kitchenMessage="";marketTouchGuard();playSfx(SFX_MENU);
}
void kitchenLiftPan() {
    if(kitchenPhase!=KITCHEN_HEAT || !savoryIngredientsUsed) return;
    int distance=abs(heatPosition()-50);
    heatQuality=distance<=9?3:distance<=23?2:1;
    kitchenPhase=KITCHEN_PLATE;platingStarted=millis();
    kitchenMessage="";marketTouchGuard();playSfx(SFX_CLEAN);
}
void finishMeal() {
    if(kitchenPhase!=KITCHEN_SERVE || !savoryIngredientsUsed || mealRewarded) return;
    mealRewarded=true;kitchenPhase=KITCHEN_RESULT;mealFinishedAt=millis();
    settleTableMeal(kitchenDish==DISH_MYSTERY_STEW,heatQuality*8);
    mealSatietyGain=lastTableMeal.hunger;mealHappyGain=lastTableMeal.happy;
    mealCleanGain=lastTableMeal.clean;mealEnergyGain=lastTableMeal.energy;
    kitchenMessage=dishName(kitchenDish);
    marketTouchGuard();playSfx(SFX_FEED);
}
void kitchenUseGuide() {
    if(savoryWaitingToFeed()) {kitchenSetScene(KITCHEN_STOVE);return;}
    const auto& plan=DISH_GUIDES[kitchenGuidePage];
    if(kitchenPhase==KITCHEN_RESULT) resetSavoryBasket();
    recipeStep=plan.count;memcpy(recipe,plan.ids,sizeof(recipe));
    kitchenMessage=dishCanMake(recipe,recipeStep)?"已按菜谱备菜":"已按菜谱备菜，原料不足";
    kitchenSetScene(KITCHEN_STOVE);playSfx(SFX_MENU);
}
void kitchenHandleHome(int button,bool pressed,int x,int y) {
    if(button==1) {switchTo(STATE_IDLE);return;}
    if(button==0 || (pressed && kitchenInside(x,y,249,35,63,118))) {
        kitchenSetScene(KITCHEN_FRIDGE);playSfx(SFX_MENU);
    } else if(button==2) openKitchenMarket();
    else if(pressed && kitchenInside(x,y,9,58,109,95)) {
        kitchenSetScene(KITCHEN_STOVE);playSfx(SFX_MENU);
    } else if(pressed && kitchenInside(x,y,122,57,121,96)) openPastry();
}
void kitchenHandleFridge(int button,bool pressed,int x,int y) {
    if(button==1) {returnToKitchen();return;}
    if(button==0) {kitchenSetScene(KITCHEN_STOVE);playSfx(SFX_MENU);return;}
    if(button==2) {openKitchenMarket();return;}
    if(!pressed) return;
    if(kitchenInside(x,y,232,3,54,23)) {
        fridgePage=(fridgePage+1)%FRIDGE_PAGE_COUNT;flyingFood=-1;marketTouchGuard();playSfx(SFX_MENU);return;
    }
    if(kitchenInside(x,y,83,146,202,24)) {
        int slot=(x-83)/70;
        if((x-83)%70<62) kitchenRemoveSelection(slot);
        return;
    }
    int slot=kitchenShelfSlotAt(x,y,false);
    if(slot>=0) kitchenPickIngredient(kitchenFridgeItemAt(fridgePage,slot),23+(slot%3)*104,59+(slot/3)*52);
}
void kitchenHandleMarket(int button,bool pressed,int x,int y) {
    if(button==1) {
        if(pastryMarketReturn) {
            pastryMarketReturn=false;marketHall=false;kitchenScene=KITCHEN_HOME;openPastry();
        } else returnToKitchen();
        return;
    }
    if(button==0 || button==2 || (pressed && kitchenInside(x,y,232,3,54,23))) {
        snackPage=(snackPage+(button==0?MARKET_PAGE_COUNT-1:1))%MARKET_PAGE_COUNT;
        hallNotice[0]=0;marketTouchGuard();playSfx(SFX_MENU);return;
    }
    if(!pressed) return;
    int slot=kitchenShelfSlotAt(x,y,true),id=slot>=0?kitchenMarketItemAt(snackPage,slot):-1;
    if(id<0) return;
    if(!coinWalletAvailable()) {
        snprintf(hallNotice,sizeof(hallNotice),"钱包读取失败，未扣金币，请重启检查");
        playSfx(SFX_LOCKED);return;
    }
    if(coinBalance()<SNACK_PACK_PRICE) {
        snprintf(hallNotice,sizeof(hallNotice),"金币不足：去书房学满5分钟赚100金币");
        playSfx(SFX_LOCKED);return;
    }
    if(buySnackPack(id)) {
        const auto& good=SNACK_GOODS[id];
        snprintf(hallNotice,sizeof(hallNotice),"花%u金币：%s +%u%s，已放入冰箱",(unsigned)SNACK_PACK_PRICE,good.name,(unsigned)good.pack,good.unit);
        playSfx(SFX_MENU);
    } else {snprintf(hallNotice,sizeof(hallNotice),"未能入库：请检查库存余量或稍后重试");playSfx(SFX_LOCKED);}
}
void kitchenHandleStove(int button,bool pressed,int x,int y) {
    if(button==1) {returnToKitchen();return;}
    if(kitchenPhase==KITCHEN_ORDER) {
        if(button==0) kitchenBeginCook();
        else if(button==2) {kitchenSetScene(KITCHEN_RECIPES);playSfx(SFX_MENU);}
        else if(pressed && kitchenInside(x,y,232,3,54,23)) {kitchenSetScene(KITCHEN_FRIDGE);playSfx(SFX_MENU);}
        else if(pressed && kitchenInside(x,y,12,86,296,60)) {
            int slot=(x-12)/101;if((x-12)%101<94) kitchenRemoveSelection(slot);
        }
    } else if(kitchenPhase==KITCHEN_HEAT) {
        if(button==0 || (pressed && kitchenInside(x,y,32,125,256,28))) kitchenLiftPan();
        else if(button==2) {kitchenSetScene(KITCHEN_FRIDGE);playSfx(SFX_MENU);}
    } else if(kitchenPhase==KITCHEN_PLATE) {
        if(button==2) {kitchenSetScene(KITCHEN_FRIDGE);playSfx(SFX_MENU);}
    } else if(kitchenPhase==KITCHEN_SERVE) {
        if(button==0 || (pressed && diningHit(x,y))) finishMeal();
        else if(button==2) {kitchenSetScene(KITCHEN_FRIDGE);playSfx(SFX_MENU);}
    } else if(kitchenPhase==KITCHEN_RESULT) {
        if(button==0) {resetSavoryBasket();marketTouchGuard();playSfx(SFX_MENU);}
        else if(button==2) {kitchenSetScene(KITCHEN_RECIPES);playSfx(SFX_MENU);}
    }
}
void kitchenHandleGuide(int button,bool pressed,int x,int y) {
    if(button==1) {kitchenSetScene(KITCHEN_STOVE);playSfx(SFX_MENU);return;}
    if(button==0) {kitchenUseGuide();return;}
    if(button==2 || (pressed && kitchenInside(x,y,232,3,54,23))) {
        kitchenGuidePage=(kitchenGuidePage+1)%DISH_GUIDE_COUNT;marketTouchGuard();playSfx(SFX_MENU);
    }
}
void drawKitchen() {
    if(pastryActive) {drawPastry();return;}
    needRedraw=false;
    int button=leisureButton();bool pressed=leisurePress();const auto& touch=M5.Touch.getDetail(0);
    if(pressed && kitchenInside(touch.x,touch.y,292,0,28,29) &&
       !(kitchenScene==KITCHEN_STOVE && (kitchenPhase==KITCHEN_SERVE || kitchenPhase==KITCHEN_RESULT))) {
        setMuted(!muted);pressed=false;button=-1;
    }
    // Automatic animation completion never reuses that frame's A/touch to feed.
    if(kitchenPhase==KITCHEN_PLATE && millis()-platingStarted>=KITCHEN_PLATE_MS) {
        kitchenPhase=KITCHEN_SERVE;kitchenMessage="饭菜已上桌";
        if(kitchenScene==KITCHEN_STOVE) {marketTouchGuard();button=-1;pressed=false;}
    }
    switch(kitchenScene) {
        case KITCHEN_HOME: kitchenHandleHome(button,pressed,touch.x,touch.y);break;
        case KITCHEN_FRIDGE: kitchenHandleFridge(button,pressed,touch.x,touch.y);break;
        case KITCHEN_MARKET: kitchenHandleMarket(button,pressed,touch.x,touch.y);break;
        case KITCHEN_STOVE: kitchenHandleStove(button,pressed,touch.x,touch.y);break;
        case KITCHEN_RECIPES: kitchenHandleGuide(button,pressed,touch.x,touch.y);break;
    }
    // A scene transition is rendered now, but its input handler waits until the
    // next released/new gesture. This prevents all A/B/C and card fall-through.
    if(currentState!=STATE_FEED) return;
    if(pastryActive) return;
    switch(kitchenScene) {
        case KITCHEN_HOME: kitchenDrawHome();break;
        case KITCHEN_FRIDGE: kitchenDrawFridge();break;
        case KITCHEN_MARKET: kitchenDrawMarket();break;
        case KITCHEN_RECIPES: kitchenDrawGuide();break;
        case KITCHEN_STOVE:
            if(kitchenPhase==KITCHEN_ORDER) kitchenDrawOrder();
            else if(kitchenPhase==KITCHEN_HEAT) kitchenDrawHeat();
            else if(kitchenPhase==KITCHEN_PLATE) kitchenDrawPlating();
            else kitchenDrawTable();
            break;
    }
    canvas.pushSprite(0,0);
}
