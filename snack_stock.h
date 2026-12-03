#pragma once
#include <string.h>
#include "calendar_clock.h"
// Quantities are in grams, ml or individual pieces (see each good), not shelf
// slots. IDs 0..9 belong to the original pastry pantry and must stay stable.
// Egg has one ID and one balance, shared by savory cooking and pastry recipes.
enum PastryIngredient { PASTRY_FLOUR, PASTRY_EGG, PASTRY_MILK, PASTRY_SUGAR,
    PASTRY_CREAM, PASTRY_STRAWBERRY, PASTRY_TEA, PASTRY_PEARLS, PASTRY_BROWN_SUGAR,
    PASTRY_MATCHA_POWDER, PANTRY_TOMATO, PANTRY_POTATO, PANTRY_CARROT,
    PANTRY_GREENS, PANTRY_PEANUT, PANTRY_TOFU, PANTRY_PUMPKIN, PANTRY_FISH,
    PANTRY_CORN, SNACK_GOOD_COUNT };
constexpr int LEGACY_SNACK_GOOD_COUNT=10;
constexpr uint16_t SNACK_STOCK_LIMIT=9999;
constexpr uint32_t SNACK_PACK_PRICE=20;
constexpr uint32_t SNACK_INITIAL_COINS=100;
constexpr char SNACK_WALLET_KEY[]="pantry_wallet3";
constexpr char PANTRY_STOCK_KEY[]="pantry_stock2";
constexpr char LEGACY_SNACK_STOCK_KEY[]="snack_stock1";
struct SnackGood { const char* name; const char* unit; uint16_t pack; };
constexpr SnackGood SNACK_GOODS[]={
    {"低筋粉","g",100},{"鸡蛋","枚",2},{"鲜牛奶","ml",200},{"细砂糖","g",50},
    {"淡奶油","ml",60},{"草莓","颗",4},{"红茶包","包",2},{"生珍珠","g",50},
    {"黑糖","g",30},{"抹茶粉","g",5},
    {"番茄","g",200},{"土豆","g",200},{"胡萝卜","g",200},{"青菜","g",150},
    {"花生","g",100},{"豆腐","g",200},{"南瓜","g",300},{"鲜鱼","g",200},
    {"玉米","g",200}
};
// Omitted savory columns are zero, preserving every original pastry amount.
constexpr uint16_t SNACK_NEEDS[][SNACK_GOOD_COUNT]={
    {60,1,40,25,50,2,0,0,0,0}, {0,1,120,25,0,0,0,0,0,0},
    {0,0,120,0,0,0,1,40,20,0}, {0,0,150,10,30,3,0,0,0,3}
};
constexpr int SNACK_RECIPE_COUNT=sizeof(SNACK_NEEDS)/sizeof(SNACK_NEEDS[0]);
static_assert(PASTRY_FLOUR==0 && PASTRY_EGG==1 && PASTRY_MATCHA_POWDER==9,
    "legacy pantry IDs must stay stable");
static_assert(sizeof(uint16_t)*LEGACY_SNACK_GOOD_COUNT==20,"legacy pantry size changed");
static_assert(sizeof(SNACK_GOODS)/sizeof(SNACK_GOODS[0])==SNACK_GOOD_COUNT,"missing grocery");
uint16_t snackStock[SNACK_GOOD_COUNT]={};

// Inventory, wallet and the last issued study reward share one NVS transaction.
// Keep the two old inventory-only keys read-only, even after migration.
constexpr uint32_t SNACK_WALLET_MAGIC=0x33575450UL; // PTW3
struct SnackWalletBlob {
    uint32_t magic,coins,studyDate;
    uint16_t studyCoins,stock[SNACK_GOOD_COUNT];
};
static_assert(sizeof(SnackWalletBlob)==52,"wallet save layout changed; add a migration");
static uint32_t snackCoins=0,snackStudyDate=0;
static uint16_t snackStudyCoins=0;
static bool snackWalletReady=false;

uint32_t coinBalance() {return snackCoins;}
bool coinWalletAvailable() {return snackWalletReady;}
unsigned studyCoinsForDay(uint32_t date) {return date && date==snackStudyDate ? snackStudyCoins : 0;}
bool coinDateBehind(uint32_t date) {return date && date<snackStudyDate;}
unsigned studyCoinEntitlement(uint32_t seconds) {
    const unsigned steps=seconds/300u;return (steps<5 ? steps : 5)*100u;
}
static SnackWalletBlob currentSnackWallet() {
    SnackWalletBlob next={SNACK_WALLET_MAGIC,snackCoins,snackStudyDate,snackStudyCoins,{}};
    memcpy(next.stock,snackStock,sizeof(snackStock));return next;
}
static void publishSnackWallet(const SnackWalletBlob& next) {
    memcpy(snackStock,next.stock,sizeof(snackStock));
    snackCoins=next.coins;snackStudyDate=next.studyDate;snackStudyCoins=next.studyCoins;
}
static bool commitSnackWallet(const SnackWalletBlob& next) {
    // A zero/short write must not publish either half of a purchase or reward.
    if(!snackWalletReady || prefs.putBytes(SNACK_WALLET_KEY,&next,sizeof(next))!=sizeof(next)) return false;
    publishSnackWallet(next);return true;
}
bool saveSnackBasket() {
    return commitSnackWallet(currentSnackWallet());
}
void loadSnackBasket() {
    memset(snackStock,0,sizeof(snackStock));
    snackCoins=0;snackStudyDate=0;snackStudyCoins=0;snackWalletReady=false;
    SnackWalletBlob loaded={SNACK_WALLET_MAGIC,SNACK_INITIAL_COINS,0,0,{}};
    bool migrate=false;
    if(prefs.isKey(SNACK_WALLET_KEY)) {
        // Bad/short reads fail closed without overwriting the authoritative
        // blob, granting another starter wallet or resurrecting old stock.
        if(prefs.getBytesLength(SNACK_WALLET_KEY)!=sizeof(loaded) ||
           prefs.getBytes(SNACK_WALLET_KEY,&loaded,sizeof(loaded))!=sizeof(loaded) ||
           loaded.magic!=SNACK_WALLET_MAGIC) return;
        if(loaded.studyDate ? (calendarDayNumber(loaded.studyDate)<0 ||
           !loaded.studyCoins || loaded.studyCoins>500 || loaded.studyCoins%100) : loaded.studyCoins!=0) return;
    } else {
        // The 19-item pantry wins over the original 10-item pastry basket.
        // Presence of a newer key forbids falling back, even if it is damaged.
        const char* oldKey=prefs.isKey(PANTRY_STOCK_KEY) ? PANTRY_STOCK_KEY : LEGACY_SNACK_STOCK_KEY;
        if(prefs.isKey(oldKey)) {
            const size_t oldBytes=strcmp(oldKey,PANTRY_STOCK_KEY)==0 ? sizeof(snackStock) :
                sizeof(uint16_t)*LEGACY_SNACK_GOOD_COUNT;
            if(prefs.getBytesLength(oldKey)!=oldBytes ||
               prefs.getBytes(oldKey,loaded.stock,oldBytes)!=oldBytes) return;
            migrate=true;
        }
    }
    for(auto& quantity:loaded.stock) if(quantity>SNACK_STOCK_LIMIT) quantity=0;
    publishSnackWallet(loaded);snackWalletReady=true;
    // Migration failures leave the successfully read old state in RAM. A later
    // transaction/reload can retry. A brand-new empty wallet needs no idle write.
    if(migrate) saveSnackBasket();
}
static bool commitSnackBasket(const uint16_t* next) {
    SnackWalletBlob wallet=currentSnackWallet();
    memcpy(wallet.stock,next,sizeof(snackStock));return commitSnackWallet(wallet);
}
bool settleStudyCoins(uint32_t date,uint32_t totalTodaySeconds) {
    if(!snackWalletReady || calendarDayNumber(date)<0 || coinDateBehind(date)) return false;
    const unsigned earned=studyCoinEntitlement(totalTodaySeconds);
    const unsigned issued=studyCoinsForDay(date);
    if(earned<=issued) return true; // Same tier, cap or restored shorter duration.
    const unsigned add=earned-issued;
    if(snackCoins>UINT32_MAX-add) return false;
    SnackWalletBlob next=currentSnackWallet();
    next.coins+=add;next.studyDate=date;next.studyCoins=earned;
    return commitSnackWallet(next);
}
uint16_t snackNeed(int r,int id) {
    return r>=0 && r<SNACK_RECIPE_COUNT && id>=0 && id<SNACK_GOOD_COUNT ? SNACK_NEEDS[r][id] : 0;
}
bool buySnackPack(int id) {
    if(!snackWalletReady || id<0 || id>=SNACK_GOOD_COUNT || snackCoins<SNACK_PACK_PRICE ||
       snackStock[id]>SNACK_STOCK_LIMIT-SNACK_GOODS[id].pack) return false;
    SnackWalletBlob next=currentSnackWallet();
    next.stock[id]+=SNACK_GOODS[id].pack;next.coins-=SNACK_PACK_PRICE;
    return commitSnackWallet(next);
}
int snackMissingKinds(int r) {
    int missing=0;
    for(int id=0;id<SNACK_GOOD_COUNT;++id) if(snackStock[id]<snackNeed(r,id)) ++missing;
    return missing;
}
bool snackCanMake(int r) {return r>=0 && r<SNACK_RECIPE_COUNT && !snackMissingKinds(r);}
uint16_t snackTopUp(int r,int id) {
    uint16_t required=snackNeed(r,id);
    if(!required || snackStock[id]>=required) return 0;
    int pack=SNACK_GOODS[id].pack;
    return ((required-snackStock[id]+pack-1)/pack)*pack;
}
bool prepareSnack(int r) {
    if(!snackCanMake(r)) return false;
    uint16_t next[SNACK_GOOD_COUNT];memcpy(next,snackStock,sizeof(next));
    for(int id=0;id<SNACK_GOOD_COUNT;++id) next[id]-=snackNeed(r,id);
    return commitSnackBasket(next);
}

// A selected savory slot is one measured portion. Repeats consume repeated
// portions of the same balance; a recipe never changes the ingredient's unit.
constexpr int SAVORY_INGREDIENT_IDS[]={PANTRY_CARROT,PANTRY_POTATO,PANTRY_GREENS,
    PASTRY_EGG,PANTRY_PEANUT,PANTRY_TOFU,PANTRY_TOMATO,PANTRY_PUMPKIN,PANTRY_FISH,PANTRY_CORN};
constexpr int SAVORY_INGREDIENT_COUNT=sizeof(SAVORY_INGREDIENT_IDS)/sizeof(SAVORY_INGREDIENT_IDS[0]);
constexpr uint16_t SAVORY_PORTIONS[SNACK_GOOD_COUNT]={
    0,1,0,0,0,0,0,0,0,0,100,100,100,75,50,100,150,100,100
};
uint16_t savoryPortion(int id) {
    return id>=0 && id<SNACK_GOOD_COUNT ? SAVORY_PORTIONS[id] : 0;
}
enum SavoryDish {
    DISH_MYSTERY_STEW,
    DISH_TOMATO_EGG_SOUP,
    DISH_TOMATO_SCRAMBLED_EGGS,
    DISH_GREENS_TOFU,
    DISH_PUMPKIN_CORN_SOUP,
    DISH_TOMATO_FISH_SOUP,
    DISH_PEANUT_GREENS,
    DISH_GARDEN_STEW,
    DISH_POTATO_CARROT,
    DISH_COUNT
};
const char* dishName(int dish) {
    static const char* const names[]={"谜之炖菜","西红柿鸡蛋汤","番茄炒蛋","青菜豆腐",
        "南瓜玉米羹","番茄鲜鱼汤","花生拌青菜","田园炖菜","土豆炖胡萝卜"};
    static_assert(sizeof(names)/sizeof(names[0])==DISH_COUNT,"missing dish name");
    return names[dish>=0 && dish<DISH_COUNT ? dish : DISH_MYSTERY_STEW];
}
// Optional guide only: cooking accepts any valid 2..3 savory portions. IDs are
// shared fridge IDs, not the old market's local icon indices.
struct DishGuide { SavoryDish dish; uint8_t count; int ids[3]; };
constexpr DishGuide DISH_GUIDES[]={
    {DISH_TOMATO_EGG_SOUP,2,{PANTRY_TOMATO,PASTRY_EGG,-1}},
    {DISH_TOMATO_SCRAMBLED_EGGS,3,{PANTRY_TOMATO,PASTRY_EGG,PASTRY_EGG}},
    {DISH_GREENS_TOFU,2,{PANTRY_GREENS,PANTRY_TOFU,-1}},
    {DISH_PUMPKIN_CORN_SOUP,2,{PANTRY_PUMPKIN,PANTRY_CORN,-1}},
    {DISH_TOMATO_FISH_SOUP,2,{PANTRY_TOMATO,PANTRY_FISH,-1}},
    {DISH_PEANUT_GREENS,2,{PANTRY_PEANUT,PANTRY_GREENS,-1}},
    {DISH_GARDEN_STEW,3,{PANTRY_POTATO,PANTRY_CARROT,PANTRY_CORN}},
    {DISH_POTATO_CARROT,3,{PANTRY_POTATO,PANTRY_POTATO,PANTRY_CARROT}}
};
constexpr int DISH_GUIDE_COUNT=sizeof(DISH_GUIDES)/sizeof(DISH_GUIDES[0]);
static_assert(DISH_GUIDE_COUNT+1==DISH_COUNT,"missing dish guide");
bool validDishSelection(const int* ids,int n) {
    if(!ids || n<2 || n>3) return false;
    for(int i=0;i<n;++i) if(!savoryPortion(ids[i])) return false;
    return true;
}
SavoryDish matchDish(const int* ids,int n) {
    if(!validDishSelection(ids,n)) return DISH_MYSTERY_STEW;
    for(const auto& guide:DISH_GUIDES) {
        if(guide.count!=n) continue;
        bool used[3]={},matches=true;
        for(int i=0;i<n;++i) {
            bool found=false;
            for(int j=0;j<n;++j) if(!used[j] && ids[j]==guide.ids[i]) {
                used[j]=true;found=true;break;
            }
            if(!found) {matches=false;break;}
        }
        if(matches) return guide.dish;
    }
    return DISH_MYSTERY_STEW;
}
uint16_t dishNeed(const int* ids,int n,int id) {
    if(!validDishSelection(ids,n) || !savoryPortion(id)) return 0;
    uint16_t amount=0;
    for(int i=0;i<n;++i) if(ids[i]==id) amount+=savoryPortion(id);
    return amount;
}
int dishMissingKinds(const int* ids,int n) {
    if(!validDishSelection(ids,n)) return 0;
    int missing=0;
    for(int id=0;id<SNACK_GOOD_COUNT;++id) if(snackStock[id]<dishNeed(ids,n,id)) ++missing;
    return missing;
}
bool dishCanMake(const int* ids,int n) {
    return validDishSelection(ids,n) && !dishMissingKinds(ids,n);
}
bool prepareDish(const int* ids,int n) {
    if(!dishCanMake(ids,n)) return false;
    uint16_t next[SNACK_GOOD_COUNT];memcpy(next,snackStock,sizeof(next));
    for(int id=0;id<SNACK_GOOD_COUNT;++id) next[id]-=dishNeed(ids,n,id);
    return commitSnackBasket(next);
}
