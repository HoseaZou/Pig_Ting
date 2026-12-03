// Standalone fault-injection harness for the device's shared fridge and wallet.
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
struct FakePrefs {
    std::map<std::string,std::vector<uint8_t>> blobs;
    bool writable=true,shortRead=false,shortWrite=false;
    unsigned writeAttempts=0,writes=0,legacyWriteAttempts=0;
    bool isKey(const char* key) const {return blobs.find(key)!=blobs.end();}
    size_t getBytesLength(const char* key) const {
        auto found=blobs.find(key);return found==blobs.end() ? 0 : found->second.size();
    }
    size_t getBytes(const char* key,void* out,size_t n) const {
        auto found=blobs.find(key);
        if(found==blobs.end()) return 0;
        size_t copied=std::min(n,found->second.size());
        if(shortRead && copied) --copied;
        memcpy(out,found->second.data(),copied);return copied;
    }
    void seed(const char* key,const void* in,size_t n) {
        const auto* bytes=static_cast<const uint8_t*>(in);
        blobs[key]=std::vector<uint8_t>(bytes,bytes+n);
    }
    size_t putBytes(const char* key,const void* in,size_t n) {
        ++writeAttempts;
        if(strcmp(key,"snack_stock1")==0 || strcmp(key,"pantry_stock2")==0) ++legacyWriteAttempts;
        // A Preferences write is atomic: failed/short writes keep the old blob.
        if(!writable) return 0;
        if(shortWrite) return n ? n-1 : 0;
        seed(key,in,n);++writes;return n;
    }
} prefs;
#include "../snack_stock.h"

using Stock=std::array<uint16_t,SNACK_GOOD_COUNT>;
Stock currentStock() {
    Stock stock{};memcpy(stock.data(),snackStock,sizeof(snackStock));return stock;
}
void resetPantry() {prefs=FakePrefs{};loadSnackBasket();}
void assertEmpty() {for(auto quantity:currentStock()) assert(quantity==0);}
void assertReloaded(const Stock& expected) {
    const SnackWalletBlob before=currentSnackWallet();
    memset(snackStock,0xA5,sizeof(snackStock));
    snackCoins=UINT32_MAX;snackStudyDate=0;snackStudyCoins=0;
    loadSnackBasket();assert(currentStock()==expected && coinWalletAvailable());
    assert(coinBalance()==before.coins && studyCoinsForDay(before.studyDate)==before.studyCoins);
    assert(snackStudyDate==before.studyDate);
}
void assertWalletUnchanged(const SnackWalletBlob& before) {
    const SnackWalletBlob after=currentSnackWallet();assert(memcmp(&before,&after,sizeof(before))==0);
}
void assertUnavailableWithoutWrites() {
    assertEmpty();assert(coinBalance()==0 && !coinWalletAvailable());
    const auto durable=prefs.blobs;const unsigned attempts=prefs.writeAttempts;
    assert(!saveSnackBasket() && !buySnackPack(PASTRY_EGG) && !settleStudyCoins(20261128,1500));
    const int soup[]={PASTRY_EGG,PANTRY_TOMATO};
    assert(!prepareSnack(1) && !prepareDish(soup,2));
    assert(prefs.blobs==durable && prefs.writeAttempts==attempts);
}
void buyForDish(const int* ids,int n) {
    for(int id=0;id<SNACK_GOOD_COUNT;++id)
        while(snackStock[id]<dishNeed(ids,n,id)) assert(buySnackPack(id));
}

void testLegacyContract() {
    static_assert(PASTRY_FLOUR==0 && PASTRY_EGG==1 && PASTRY_MILK==2 && PASTRY_SUGAR==3 &&
        PASTRY_CREAM==4 && PASTRY_STRAWBERRY==5 && PASTRY_TEA==6 && PASTRY_PEARLS==7 &&
        PASTRY_BROWN_SUGAR==8 && PASTRY_MATCHA_POWDER==9,"old IDs moved");
    static_assert(SNACK_GOOD_COUNT==19 && SAVORY_INGREDIENT_COUNT==10,"unexpected food catalog");
    static_assert(SNACK_PACK_PRICE==20 && SNACK_INITIAL_COINS==100,"wallet policy changed");
    static_assert(sizeof(SNACK_WALLET_KEY)<=16,"ESP32 NVS key exceeds 15 characters");
    const uint16_t packs[]={100,2,200,50,60,4,2,50,30,5};
    const char* const units[]={"g","枚","ml","g","ml","颗","包","g","g","g"};
    const uint16_t needs[][10]={
        {60,1,40,25,50,2,0,0,0,0},{0,1,120,25,0,0,0,0,0,0},
        {0,0,120,0,0,0,1,40,20,0},{0,0,150,10,30,3,0,0,0,3}
    };
    for(int id=0;id<10;++id) {
        assert(SNACK_GOODS[id].pack==packs[id] && strcmp(SNACK_GOODS[id].unit,units[id])==0);
        for(int r=0;r<SNACK_RECIPE_COUNT;++r) assert(snackNeed(r,id)==needs[r][id]);
    }
    for(int id=10;id<SNACK_GOOD_COUNT;++id)
        for(int r=0;r<SNACK_RECIPE_COUNT;++r) assert(snackNeed(r,id)==0);
    unsigned eggKinds=0;
    for(int id=0;id<SNACK_GOOD_COUNT;++id) {
        assert(strstr(SNACK_GOODS[id].name,"蘑菇")==nullptr);
        if(strcmp(SNACK_GOODS[id].name,"鸡蛋")==0) ++eggKinds;
    }
    assert(eggKinds==1);
    for(int id:SAVORY_INGREDIENT_IDS) {
        assert(savoryPortion(id)>0 && SNACK_GOODS[id].pack==2*savoryPortion(id));
    }
    puts("PASS stable pastry IDs, units and amounts; 19 shared groceries, one egg balance");
}

void testReadOnlyMigration() {
    resetPantry();assertEmpty();assert(coinBalance()==100 && coinWalletAvailable() && prefs.writeAttempts==0);
    const uint16_t old[]={100,2,350,45,30,4,2,60,30,5};
    prefs.seed(LEGACY_SNACK_STOCK_KEY,old,sizeof(old));
    const auto legacy=prefs.blobs.at(LEGACY_SNACK_STOCK_KEY);
    loadSnackBasket();
    for(int id=0;id<10;++id) assert(snackStock[id]==old[id]);
    for(int id=10;id<SNACK_GOOD_COUNT;++id) assert(snackStock[id]==0);
    assert(prefs.isKey(SNACK_WALLET_KEY) && prefs.getBytesLength(SNACK_WALLET_KEY)==sizeof(SnackWalletBlob));
    assert(!prefs.isKey(PANTRY_STOCK_KEY) && coinBalance()==100);
    assert(prefs.writes==1 && prefs.legacyWriteAttempts==0);
    Stock migrated=currentStock();assertReloaded(migrated);assert(prefs.writes==1);
    assert(buySnackPack(PANTRY_TOMATO));
    const int soup[]={PANTRY_TOMATO,PASTRY_EGG};
    assert(prepareDish(soup,2));
    Stock consumed=currentStock();assert(consumed[PASTRY_EGG]==1 && consumed[PANTRY_TOMATO]==100 && coinBalance()==80);
    assertReloaded(consumed);
    assert(prefs.blobs.at(LEGACY_SNACK_STOCK_KEY)==legacy && prefs.legacyWriteAttempts==0);
    // An emptied new pantry must not import the still-untouched old eggs again.
    SnackWalletBlob empty=currentSnackWallet();memset(empty.stock,0,sizeof(empty.stock));
    prefs.seed(SNACK_WALLET_KEY,&empty,sizeof(empty));loadSnackBasket();assertEmpty();assert(coinBalance()==80);
    assert(prefs.blobs.at(LEGACY_SNACK_STOCK_KEY)==legacy);

    resetPantry();prefs.seed(LEGACY_SNACK_STOCK_KEY,old,sizeof(old));prefs.writable=false;
    loadSnackBasket();assert(currentStock()==migrated);
    assert(!prefs.isKey(SNACK_WALLET_KEY) && prefs.writes==0 && prefs.legacyWriteAttempts==0);
    assert(coinBalance()==100 && coinWalletAvailable());
    assert(!prepareSnack(1));assert(currentStock()==migrated);
    prefs.writable=true;
    assert(prepareSnack(1)); // First successful transaction also commits migration.
    Stock pudding=currentStock();assert(pudding[PASTRY_EGG]==1 && pudding[PASTRY_MILK]==230);
    assertReloaded(pudding);
    assert(prefs.blobs.at(LEGACY_SNACK_STOCK_KEY)==legacy && prefs.legacyWriteAttempts==0);

    resetPantry();Stock pantry{};pantry[PASTRY_EGG]=7;pantry[PANTRY_TOFU]=450;pantry[PANTRY_FISH]=100;
    prefs.seed(LEGACY_SNACK_STOCK_KEY,old,sizeof(old));
    prefs.seed(PANTRY_STOCK_KEY,pantry.data(),sizeof(pantry));
    const auto pantryBlob=prefs.blobs.at(PANTRY_STOCK_KEY);
    prefs.shortWrite=true;loadSnackBasket(); // A short migration is retryable too.
    assert(currentStock()==pantry && coinBalance()==100 && coinWalletAvailable());
    assert(!prefs.isKey(SNACK_WALLET_KEY) && prefs.writes==0);
    const auto before=currentSnackWallet();
    assert(!buySnackPack(PANTRY_CORN));assertWalletUnchanged(before);
    prefs.shortWrite=false;
    assert(buySnackPack(PANTRY_CORN) && coinBalance()==80);assertReloaded(currentStock());
    assert(snackStock[PASTRY_EGG]==7 && snackStock[PANTRY_TOFU]==450 && snackStock[PANTRY_FISH]==100);
    assert(prefs.blobs.at(PANTRY_STOCK_KEY)==pantryBlob && prefs.blobs.at(LEGACY_SNACK_STOCK_KEY)==legacy);
    assert(prefs.legacyWriteAttempts==0 && prefs.writes==1);
    puts("PASS read-only 20/38-byte migration, latest-key precedence, retry and no stock/starter resurrection");
}

void testMalformedStorage() {
    const uint16_t old[]={100,2,350,45,30,4,2,60,30,5};
    resetPantry();prefs.seed(LEGACY_SNACK_STOCK_KEY,old,sizeof(old)-1);loadSnackBasket();
    assertUnavailableWithoutWrites();assert(prefs.writeAttempts==0);
    resetPantry();prefs.seed(LEGACY_SNACK_STOCK_KEY,old,sizeof(old));prefs.shortRead=true;
    loadSnackBasket();assertUnavailableWithoutWrites();assert(prefs.writeAttempts==0);
    // A bad new key is not permission to resurrect a valid old pantry.
    resetPantry();prefs.seed(LEGACY_SNACK_STOCK_KEY,old,sizeof(old));
    prefs.seed(PANTRY_STOCK_KEY,old,sizeof(old));loadSnackBasket();
    assertUnavailableWithoutWrites();assert(prefs.writeAttempts==0);
    Stock fresh{};fresh[PASTRY_EGG]=2;fresh[PANTRY_TOFU]=200;
    prefs.seed(PANTRY_STOCK_KEY,fresh.data(),sizeof(fresh));prefs.shortRead=true;
    loadSnackBasket();assertUnavailableWithoutWrites();assert(prefs.writeAttempts==0);
    prefs.shortRead=false;loadSnackBasket();assert(currentStock()==fresh && coinBalance()==100);

    // A failed first migration followed by a bad read cannot overwrite the old
    // inventory or turn an unavailable wallet into a fresh 100-coin account.
    resetPantry();prefs.seed(LEGACY_SNACK_STOCK_KEY,old,sizeof(old));prefs.writable=false;
    loadSnackBasket();assert(coinBalance()==100 && !prefs.isKey(SNACK_WALLET_KEY));
    prefs.writable=true;prefs.shortRead=true;loadSnackBasket();
    assertUnavailableWithoutWrites();assert(prefs.writeAttempts==1 && !prefs.isKey(SNACK_WALLET_KEY));
    prefs.shortRead=false;loadSnackBasket();assert(coinBalance()==100 && prefs.writes==1);
    assert(buySnackPack(PANTRY_TOMATO) && coinBalance()==80);
    const auto durable=prefs.blobs;const unsigned attempts=prefs.writeAttempts;
    prefs.shortRead=true;loadSnackBasket();assertUnavailableWithoutWrites();
    assert(prefs.blobs==durable && prefs.writeAttempts==attempts);
    prefs.shortRead=false;loadSnackBasket();assert(coinBalance()==80 && snackStock[PANTRY_TOMATO]==200);

    // An authoritative wallet wins over both older inventories, even if its
    // length, version or reward receipt is invalid. Successful reread recovers.
    const SnackWalletBlob valid=currentSnackWallet();
    for(unsigned fault=0;fault<6;++fault) {
        SnackWalletBlob bad=valid;
        if(fault==1) bad.magic=0;
        if(fault==2) bad.studyCoins=100;
        if(fault==3) {bad.studyDate=20260230;bad.studyCoins=100;}
        if(fault==4) {bad.studyDate=20261128;bad.studyCoins=600;}
        if(fault==5) {bad.studyDate=20261128;bad.studyCoins=101;}
        prefs.seed(SNACK_WALLET_KEY,&bad,sizeof(bad)-(fault==0 ? 1 : 0));
        const auto broken=prefs.blobs;loadSnackBasket();assertUnavailableWithoutWrites();
        assert(prefs.blobs==broken && prefs.writeAttempts==attempts);
    }
    prefs.seed(SNACK_WALLET_KEY,&valid,sizeof(valid));loadSnackBasket();
    assert(coinBalance()==80 && coinWalletAvailable() && snackStock[PANTRY_TOMATO]==200);

    uint16_t corruptOld[]={10000,2,65535,45,30,4,2,60,30,5};
    resetPantry();prefs.seed(LEGACY_SNACK_STOCK_KEY,corruptOld,sizeof(corruptOld));loadSnackBasket();
    assert(snackStock[PASTRY_FLOUR]==0 && snackStock[PASTRY_MILK]==0 && snackStock[PASTRY_EGG]==2);
    resetPantry();
    fresh={};fresh[PANTRY_CORN]=10000;fresh[PANTRY_CARROT]=9999;
    prefs.seed(PANTRY_STOCK_KEY,fresh.data(),sizeof(fresh));loadSnackBasket();
    assert(snackStock[PANTRY_CORN]==0 && snackStock[PANTRY_CARROT]==9999);
    SnackWalletBlob badStock=currentSnackWallet();badStock.stock[PASTRY_FLOUR]=65535;
    prefs.seed(SNACK_WALLET_KEY,&badStock,sizeof(badStock));loadSnackBasket();
    assert(snackStock[PASTRY_FLOUR]==0 && snackStock[PANTRY_CARROT]==9999 && coinBalance()==100);
    assert(prefs.legacyWriteAttempts==0);
    puts("PASS all-generation bad lengths/reads, invalid wallet receipts, fail-closed and later recovery");
}

void testWalletPurchases() {
    for(int id=0;id<SNACK_GOOD_COUNT;++id) {
        resetPantry();assert(coinBalance()==100 && prefs.writeAttempts==0);
        assert(buySnackPack(id) && coinBalance()==80 && snackStock[id]==SNACK_GOODS[id].pack);
        assert(prefs.writes==1 && prefs.blobs.size()==1 && prefs.isKey(SNACK_WALLET_KEY));
        assert(prefs.getBytesLength(SNACK_WALLET_KEY)==sizeof(SnackWalletBlob));
        assertReloaded(currentStock());assert(prefs.writes==1 && prefs.legacyWriteAttempts==0);
    }

    resetPantry();prefs.writable=false;
    assert(!buySnackPack(PASTRY_EGG));assertEmpty();assert(coinBalance()==100 && prefs.blobs.empty());
    loadSnackBasket();assert(coinBalance()==100 && prefs.blobs.empty());
    prefs.writable=true;prefs.shortWrite=true;
    assert(!buySnackPack(PASTRY_EGG));assertEmpty();assert(coinBalance()==100 && prefs.blobs.empty());
    prefs.shortWrite=false;
    for(unsigned n=1;n<=5;++n) {
        assert(buySnackPack(PASTRY_EGG) && coinBalance()==100-n*20 && snackStock[PASTRY_EGG]==n*2);
        assertReloaded(currentStock());
    }
    const auto emptyWallet=currentSnackWallet();const auto durable=prefs.blobs;
    const unsigned attempts=prefs.writeAttempts;
    for(int id=0;id<SNACK_GOOD_COUNT;++id) assert(!buySnackPack(id));
    assertWalletUnchanged(emptyWallet);assert(prefs.blobs==durable && prefs.writeAttempts==attempts);
    assert(coinBalance()==0 && snackStock[PASTRY_EGG]==10 && prefs.writes==5);

    SnackWalletBlob low=emptyWallet;low.coins=19;
    prefs.seed(SNACK_WALLET_KEY,&low,sizeof(low));loadSnackBasket();
    assert(!buySnackPack(PANTRY_TOMATO) && coinBalance()==19 && prefs.writeAttempts==attempts);
    assertReloaded(currentStock());
    puts("PASS all 19 packs cost 20; 100 starter coins, exact spend/reload, insufficient and failed purchases atomic");
}

void testStudyCoinRewards() {
    const uint32_t today=20261128,tomorrow=20261129;
    assert(studyCoinEntitlement(0)==0 && studyCoinEntitlement(299)==0 && studyCoinEntitlement(300)==100);
    assert(studyCoinEntitlement(1499)==400 && studyCoinEntitlement(1500)==500 && studyCoinEntitlement(UINT32_MAX)==500);
    resetPantry();
    assert(!settleStudyCoins(0,1500) && !settleStudyCoins(20260230,1500));
    assert(!settleStudyCoins(20191231,1500) && !settleStudyCoins(21000101,1500));
    assert(!coinDateBehind(0) && studyCoinsForDay(0)==0 && prefs.writeAttempts==0);
    assert(settleStudyCoins(today,0) && settleStudyCoins(today,299));
    assert(coinBalance()==100 && studyCoinsForDay(today)==0 && prefs.writeAttempts==0);
    for(unsigned tier=1;tier<=5;++tier) {
        assert(settleStudyCoins(today,tier*300) && coinBalance()==100+tier*100);
        assert(studyCoinsForDay(today)==tier*100 && prefs.writes==tier);
        const unsigned attempts=prefs.writeAttempts;assertReloaded(currentStock());
        assert(settleStudyCoins(today,tier*300) && settleStudyCoins(today,tier*300+299));
        assert(settleStudyCoins(today,0) && prefs.writeAttempts==attempts);
    }
    unsigned attempts=prefs.writeAttempts;
    assert(settleStudyCoins(today,UINT32_MAX) && studyCoinsForDay(today)==500 && coinBalance()==600);
    assert(settleStudyCoins(tomorrow,299) && prefs.writeAttempts==attempts);
    assert(studyCoinsForDay(today)==500 && studyCoinsForDay(tomorrow)==0);
    // Observing a future day without issuing coins must not prohibit a later
    // same-day retry, nor write a new receipt every second while idle.
    assert(!coinDateBehind(today) && coinDateBehind(today-1) && !coinDateBehind(tomorrow));
    assert(buySnackPack(PASTRY_EGG) && coinBalance()==580);
    assert(settleStudyCoins(today,1500) && coinBalance()==580); // Spending never resets the daily cap.
    assert(settleStudyCoins(tomorrow,600) && coinBalance()==780 && studyCoinsForDay(tomorrow)==200);
    assert(studyCoinsForDay(today)==0 && coinDateBehind(today));
    const auto before=currentSnackWallet();const auto durable=prefs.blobs;attempts=prefs.writeAttempts;
    assert(!settleStudyCoins(today,UINT32_MAX) && !settleStudyCoins(today-1,1500));
    assertWalletUnchanged(before);assert(prefs.blobs==durable && prefs.writeAttempts==attempts);
    assertReloaded(currentStock());
    assert(!settleStudyCoins(today,1500) && settleStudyCoins(tomorrow,300));
    assert(coinBalance()==780 && studyCoinsForDay(tomorrow)==200 && prefs.writeAttempts==attempts);
    assert(settleStudyCoins(tomorrow,1500) && coinBalance()==1080 && studyCoinsForDay(tomorrow)==500);
    assertReloaded(currentStock());
    puts("PASS 5-minute tiers, 500/day cap, idle no-writes, spent rewards, next day and rollback receipts survive reload");
}

void testStudyCoinRetryAndUpgrade() {
    const uint32_t today=20261128,tomorrow=20261129;
    resetPantry();prefs.writable=false;
    assert(!settleStudyCoins(today,1500) && coinBalance()==100 && studyCoinsForDay(today)==0);
    assert(!coinDateBehind(today-1) && !prefs.isKey(SNACK_WALLET_KEY));
    prefs.writable=true;prefs.shortWrite=true;
    assert(!settleStudyCoins(today,1500) && coinBalance()==100 && studyCoinsForDay(today)==0);
    prefs.shortWrite=false;assert(settleStudyCoins(today,300));
    assert(buySnackPack(PASTRY_EGG) && coinBalance()==180);
    const auto before=currentSnackWallet();const auto durable=prefs.blobs;
    prefs.writable=false;assert(!settleStudyCoins(today,600));
    assertWalletUnchanged(before);assert(prefs.blobs==durable);assertReloaded(currentStock());
    assert(coinBalance()==180 && studyCoinsForDay(today)==100);
    prefs.writable=true;prefs.shortWrite=true;
    assert(!settleStudyCoins(today,900));assertWalletUnchanged(before);assert(prefs.blobs==durable);
    prefs.shortWrite=false;assert(settleStudyCoins(today,900)); // Catch up two missed tiers in one commit.
    assert(coinBalance()==380 && studyCoinsForDay(today)==300 && snackStock[PASTRY_EGG]==2);
    assert(settleStudyCoins(today,1500) && coinBalance()==580);
    prefs.writable=false;assert(!settleStudyCoins(tomorrow,300));
    assert(coinBalance()==580 && studyCoinsForDay(today)==500 && !coinDateBehind(today));
    assertReloaded(currentStock());assert(!coinDateBehind(today));
    prefs.writable=true;assert(settleStudyCoins(tomorrow,300) && coinBalance()==680);
    unsigned attempts=prefs.writeAttempts;
    assert(settleStudyCoins(tomorrow,300) && prefs.writeAttempts==attempts);assertReloaded(currentStock());

    // Existing StudyData supplies today's duration to this API after either
    // inventory-only format upgrades; no lifetime study total is inferred.
    for(unsigned generation=0;generation<2;++generation) {
        resetPantry();Stock old{};old[PASTRY_EGG]=4;
        if(generation) old[PANTRY_TOFU]=200;
        const char* key=generation ? PANTRY_STOCK_KEY : LEGACY_SNACK_STOCK_KEY;
        prefs.seed(key,old.data(),generation ? sizeof(old) : sizeof(uint16_t)*LEGACY_SNACK_GOOD_COUNT);
        const auto legacy=prefs.blobs;prefs.shortWrite=true;loadSnackBasket();
        assert(coinBalance()==100 && currentStock()==old && !prefs.isKey(SNACK_WALLET_KEY));
        assert(!settleStudyCoins(today,900) && studyCoinsForDay(today)==0 && prefs.blobs==legacy);
        prefs.shortWrite=false;assert(settleStudyCoins(today,900));
        assert(coinBalance()==400 && studyCoinsForDay(today)==300 && currentStock()==old && prefs.writes==1);
        assertReloaded(old);attempts=prefs.writeAttempts;
        assert(settleStudyCoins(today,900) && prefs.writeAttempts==attempts && coinBalance()==400);
        assert(settleStudyCoins(today,1500) && coinBalance()==600 && studyCoinsForDay(today)==500);
        assertReloaded(old);assert(prefs.blobs.at(key)==legacy.at(key) && prefs.legacyWriteAttempts==0);
    }

    // Reject corrupted oversized balances instead of wrapping a coin credit.
    SnackWalletBlob overflow=currentSnackWallet();overflow.coins=UINT32_MAX-50;overflow.studyDate=0;overflow.studyCoins=0;
    prefs.seed(SNACK_WALLET_KEY,&overflow,sizeof(overflow));loadSnackBasket();attempts=prefs.writeAttempts;
    assert(!settleStudyCoins(today,300) && coinBalance()==UINT32_MAX-50 && studyCoinsForDay(today)==0);
    assert(prefs.writeAttempts==attempts);assertReloaded(currentStock());
    puts("PASS zero/short-write reward retry, multi-tier catch-up, same-day old-save grants and overflow protection");
}

void testPastryTransactions() {
    resetPantry();
    for(int r=0;r<SNACK_RECIPE_COUNT;++r) assert(!prepareSnack(r));
    assertEmpty();assert(prefs.writeAttempts==0); // No automatic/free top-ups.
    assert(buySnackPack(PASTRY_MILK) && snackStock[PASTRY_MILK]==200);
    Stock milk=currentStock();const auto milkBlob=prefs.blobs;unsigned attempts=prefs.writeAttempts;
    assert(!prepareSnack(1));assert(currentStock()==milk && prefs.blobs==milkBlob);
    assert(prefs.writeAttempts==attempts && snackMissingKinds(1)==2);
    assert(snackTopUp(1,PASTRY_EGG)==2 && snackTopUp(1,PASTRY_SUGAR)==50);
    assert(buySnackPack(PASTRY_EGG) && buySnackPack(PASTRY_SUGAR) && snackCanMake(1));
    Stock before=currentStock();const auto walletBefore=currentSnackWallet();const auto durable=prefs.blobs;
    prefs.writable=false;
    assert(!buySnackPack(PASTRY_FLOUR) && !prepareSnack(1));
    assert(currentStock()==before && prefs.blobs==durable);assertWalletUnchanged(walletBefore);
    prefs.writable=true;prefs.shortWrite=true;
    assert(!prepareSnack(1));assert(currentStock()==before && prefs.blobs==durable);assertWalletUnchanged(walletBefore);
    prefs.shortWrite=false;
    attempts=prefs.writeAttempts;assert(prepareSnack(1));assert(prefs.writeAttempts==attempts+1);
    assert(coinBalance()==walletBefore.coins); // Cooking consumes ingredients, never coins.
    assert(snackStock[PASTRY_MILK]==80 && snackStock[PASTRY_EGG]==1 && snackStock[PASTRY_SUGAR]==25);
    Stock pudding=currentStock();assertReloaded(pudding);
    assert(snackTopUp(1,PASTRY_MILK)==200 && snackTopUp(1,PASTRY_SUGAR)==0);
    attempts=prefs.writeAttempts;assert(!prepareSnack(1));assert(currentStock()==pudding);
    assert(prefs.writeAttempts==attempts);
    assert(!prepareSnack(-1) && !prepareSnack(SNACK_RECIPE_COUNT));
    assert(!buySnackPack(-1) && !buySnackPack(SNACK_GOOD_COUNT));
    assert(snackNeed(-1,0)==0 && snackNeed(0,-1)==0 && snackNeed(0,SNACK_GOOD_COUNT)==0);
    assert(snackTopUp(0,-1)==0 && snackTopUp(0,SNACK_GOOD_COUNT)==0);
    assert(prefs.writeAttempts==attempts && currentStock()==pudding);
    puts("PASS pastry shortages never top up or consume; zero/short-write rollback and exact leftovers");
}

void testSharedConsumption() {
    resetPantry();
    assert(settleStudyCoins(20261128,1500));
    for(int id:{PASTRY_EGG,PASTRY_MILK,PASTRY_SUGAR,PANTRY_TOMATO}) assert(buySnackPack(id));
    const int soup[]={PANTRY_TOMATO,PASTRY_EGG};
    assert(prepareDish(soup,2) && prepareSnack(1));
    assert(snackStock[PASTRY_EGG]==0 && snackStock[PANTRY_TOMATO]==100);
    assert(snackStock[PASTRY_MILK]==80 && snackStock[PASTRY_SUGAR]==25);
    Stock shared=currentStock();assertReloaded(shared);
    const auto saved=prefs.blobs;unsigned attempts=prefs.writeAttempts;
    assert(!prepareDish(soup,2) && !prepareSnack(1));
    assert(dishMissingKinds(soup,2)==1 && currentStock()==shared && prefs.blobs==saved);
    assert(prefs.writeAttempts==attempts);
    assert(buySnackPack(PASTRY_EGG));
    shared=currentStock();const auto walletBefore=currentSnackWallet();const auto replenished=prefs.blobs;
    prefs.writable=false;
    assert(!prepareDish(soup,2) && !buySnackPack(PANTRY_TOMATO));
    assert(currentStock()==shared && prefs.blobs==replenished);assertWalletUnchanged(walletBefore);
    prefs.writable=true;prefs.shortWrite=true;
    assert(!prepareDish(soup,2));assert(currentStock()==shared && prefs.blobs==replenished);assertWalletUnchanged(walletBefore);
    prefs.shortWrite=false;
    attempts=prefs.writeAttempts;assert(prepareDish(soup,2));assert(prefs.writeAttempts==attempts+1);
    assert(coinBalance()==walletBefore.coins);
    assert(snackStock[PASTRY_EGG]==1 && snackStock[PANTRY_TOMATO]==0);
    assert(buySnackPack(PANTRY_TOMATO));
    const int scrambled[]={PASTRY_EGG,PANTRY_TOMATO,PASTRY_EGG};
    shared=currentStock();attempts=prefs.writeAttempts;
    assert(!prepareDish(scrambled,3)); // Repeated eggs require two, not one.
    assert(currentStock()==shared && prefs.writeAttempts==attempts);
    assert(buySnackPack(PASTRY_EGG) && prepareDish(scrambled,3));
    assert(snackStock[PASTRY_EGG]==1 && snackStock[PANTRY_TOMATO]==100);
    shared=currentStock();assertReloaded(shared);
    puts("PASS savory and pastry use the same eggs; mixed leftovers, repeated demand and write rollback");
}

void testDishRecognition() {
    assert(DISH_GUIDE_COUNT>=6);
    bool seen[DISH_COUNT]={};seen[DISH_MYSTERY_STEW]=true;
    for(const auto& guide:DISH_GUIDES) {
        assert(guide.dish>DISH_MYSTERY_STEW && guide.dish<DISH_COUNT && !seen[guide.dish]);
        seen[guide.dish]=true;assert(validDishSelection(guide.ids,guide.count));
        int order[3];std::copy(guide.ids,guide.ids+guide.count,order);
        // At most three items: avoid GCC's optimized std::sort false-positive
        // about its 16-item insertion-sort threshold on this small array.
        for(int i=0;i<guide.count;++i) for(int j=i+1;j<guide.count;++j)
            if(order[j]<order[i]) std::swap(order[i],order[j]);
        do {assert(matchDish(order,guide.count)==guide.dish);} while(std::next_permutation(order,order+guide.count));
        assert(strcmp(dishName(guide.dish),dishName(DISH_MYSTERY_STEW))!=0);
        resetPantry();buyForDish(guide.ids,guide.count);
        Stock expected=currentStock();
        for(int id=0;id<SNACK_GOOD_COUNT;++id) expected[id]-=dishNeed(guide.ids,guide.count,id);
        assert(prepareDish(guide.ids,guide.count) && currentStock()==expected);assertReloaded(expected);
    }
    for(bool present:seen) assert(present);
    const int soup[]={PASTRY_EGG,PANTRY_TOMATO};
    const int scrambled[]={PASTRY_EGG,PASTRY_EGG,PANTRY_TOMATO};
    const int extraTomato[]={PASTRY_EGG,PANTRY_TOMATO,PANTRY_TOMATO};
    const int potato[]={PANTRY_CARROT,PANTRY_POTATO,PANTRY_POTATO};
    const int extraCarrot[]={PANTRY_CARROT,PANTRY_CARROT,PANTRY_POTATO};
    assert(matchDish(soup,2)==DISH_TOMATO_EGG_SOUP && matchDish(scrambled,3)==DISH_TOMATO_SCRAMBLED_EGGS);
    assert(matchDish(extraTomato,3)==DISH_MYSTERY_STEW);
    assert(matchDish(potato,3)==DISH_POTATO_CARROT && matchDish(extraCarrot,3)==DISH_MYSTERY_STEW);
    assert(dishNeed(scrambled,3,PASTRY_EGG)==2 && dishNeed(scrambled,3,PANTRY_TOMATO)==100);
    assert(dishNeed(potato,3,PANTRY_POTATO)==200);
    assert(strcmp(dishName(-1),dishName(DISH_MYSTERY_STEW))==0);
    assert(strcmp(dishName(DISH_COUNT),dishName(DISH_MYSTERY_STEW))==0);

    resetPantry();const int mystery[]={PANTRY_FISH,PANTRY_CORN,PANTRY_PEANUT};
    buyForDish(mystery,3);assert(matchDish(mystery,3)==DISH_MYSTERY_STEW);
    assert(prepareDish(mystery,3)); // The guide never restricts free combinations.
    puts("PASS eight dishes, all guide permutations, multiplicities and free mystery dishes");
}

void testInvalidSelectionsAndLimits() {
    resetPantry();
    const int valid[]={PASTRY_EGG,PANTRY_TOMATO,PASTRY_EGG,PANTRY_CORN};
    const int pastry[]={PASTRY_MILK,PASTRY_EGG};
    const int negative[]={-1,PASTRY_EGG};
    const int tooLarge[]={SNACK_GOOD_COUNT,PASTRY_EGG};
    assert(!prepareDish(nullptr,2) && !prepareDish(valid,-1) && !prepareDish(valid,0));
    assert(!prepareDish(valid,1) && !prepareDish(valid,4));
    assert(!prepareDish(pastry,2) && !prepareDish(negative,2) && !prepareDish(tooLarge,2));
    assert(matchDish(nullptr,2)==DISH_MYSTERY_STEW && matchDish(pastry,2)==DISH_MYSTERY_STEW);
    assert(dishNeed(valid,4,PASTRY_EGG)==0 && dishNeed(valid,2,-1)==0);
    assert(savoryPortion(-1)==0 && savoryPortion(SNACK_GOOD_COUNT)==0 && savoryPortion(PASTRY_MILK)==0);
    assertEmpty();assert(prefs.writeAttempts==0);
    for(int id=0;id<SNACK_GOOD_COUNT;++id) {
        resetPantry();Stock nearLimit{};nearLimit[id]=SNACK_STOCK_LIMIT-SNACK_GOODS[id].pack;
        prefs.seed(PANTRY_STOCK_KEY,nearLimit.data(),sizeof(nearLimit));loadSnackBasket();
        assert(buySnackPack(id) && snackStock[id]==SNACK_STOCK_LIMIT);
        Stock full=currentStock();const auto durable=prefs.blobs;unsigned attempts=prefs.writeAttempts;
        assert(!buySnackPack(id) && currentStock()==full && prefs.blobs==durable);
        assert(prefs.writeAttempts==attempts);assertReloaded(full);
    }
    puts("PASS invalid selections rejected without writes; all grocery caps prevent overflow");
}

int main() {
    testLegacyContract();testReadOnlyMigration();testMalformedStorage();testWalletPurchases();
    testStudyCoinRewards();testStudyCoinRetryAndUpgrade();testPastryTransactions();
    testSharedConsumption();testDishRecognition();testInvalidSelectionsAndLimits();
    puts("PASS shared-fridge regression suite");
}
