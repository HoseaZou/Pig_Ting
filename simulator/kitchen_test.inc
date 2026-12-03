// Input helpers for the real paged shelf. Even an assisted recipe must buy
// through the same market: none of these tests seeds the fridge directly.
auto tapShelf=[&](bool market,int id) {
    int pages=market?MARKET_PAGE_COUNT:FRIDGE_PAGE_COUNT;
    for(int n=0;n<pages;++n) {
        int page=market?snackPage:fridgePage;
        for(int slot=0;slot<6;++slot) if((market?kitchenMarketItemAt(page,slot):kitchenFridgeItemAt(page,slot))==id) {
            click(57+103*(slot%3),70+50*(slot/3));return true;
        }
        click(263,16);
    }
    return false;
};
auto buyAtMarket=[&](int id) {
    const auto before=snackStock[id];
    const auto beforeCoins=coinBalance();
    require(kitchenScene==KITCHEN_MARKET && tapShelf(true,id) && snackStock[id]==before+SNACK_GOODS[id].pack,
            "buying one actual shelf pack increases only the shared fridge item");
    require(beforeCoins>=20 && coinBalance()==beforeCoins-20,"savory and pastry shopping both debit 20 coins per real pack");
};
auto chooseFromFridge=[&](int id) {
    int chosen=recipeStep;auto before=snackStock[id];
    require(kitchenScene==KITCHEN_FRIDGE && tapShelf(false,id) && recipeStep==chosen+1 &&
            recipe[chosen]==id && snackStock[id]==before,"selection from the fridge is a draft, not a purchase or deduction");
};
{
    openRoom(0,STATE_FEED);
    require(kitchenScene==KITCHEN_HOME,"the kitchen room card opens the kitchen, not the market");
    careClipActive=true;refresh();screenshot(root/L"screenshots"/L"test-kitchen.png");
    click(65,103);click(267,191);require(kitchenScene==KITCHEN_RECIPES,"the stove has a browsable savory recipe guide");
    click(53,191);click(53,191);
    require(kitchenPhase==KITCHEN_ORDER && !savoryIngredientsUsed && !snackStock[PASTRY_EGG],"recipe guide cannot create food or autofill a missing egg");
    click(160,191);click(267,191);require(kitchenScene==KITCHEN_MARKET,"the kitchen door opens the common market");
    bool seen[SNACK_GOOD_COUNT]={};
    for(int p=0;p<MARKET_PAGE_COUNT;++p) for(int i=0;i<6;++i) {
        int id=kitchenMarketItemAt(p,i);if(id>=0) {require(id<SNACK_GOOD_COUNT && !seen[id],"each market shelf entry is unique");seen[id]=true;}
    }
    for(bool exists:seen) require(exists,"every cooking and pastry ingredient is obtainable at the same market");
    refresh();screenshot(root/L"screenshots"/L"test-market.png");
    buyAtMarket(PANTRY_TOMATO);buyAtMarket(PASTRY_EGG);buyAtMarket(PASTRY_MILK);buyAtMarket(PANTRY_CARROT);
    click(160,191);click(279,91);require(kitchenScene==KITCHEN_FRIDGE,"touching the refrigerator opens stored groceries");
    // The guide drafted two ingredients; remove them and hand-pick in the opposite order.
    click(107,158);click(107,158);require(recipeStep==0,"ingredients may be put back before cooking");
    chooseFromFridge(PASTRY_EGG);chooseFromFridge(PANTRY_TOMATO);
    refresh();screenshot(root/L"screenshots"/L"test-house-fridge.png");
    int beforeFeeds=pet.totalFeeds;pet.hunger=10;pet.happiness=70;
    click(53,191);click(53,191);
    require(kitchenPhase==KITCHEN_HEAT && kitchenDish==DISH_TOMATO_EGG_SOUP &&
            snackStock[PASTRY_EGG]==1 && pet.totalFeeds==beforeFeeds,"one egg and one tomato start soup; nothing is fed early");
    refresh();screenshot(root/L"screenshots"/L"test-kitchen-cooking.png");
    heatStarted=millis()-600;click(53,191);
    require(kitchenPhase==KITCHEN_PLATE && heatQuality==3,"lifting the pot in the green zone plates the soup");
    refresh();screenshot(root/L"screenshots"/L"test-kitchen-plating.png");
    advance(KITCHEN_PLATE_MS+160);click(160,191);click(160,191);
    require(currentState==STATE_IDLE && pet.totalFeeds==beforeFeeds,"leaving a completed meal neither loses nor feeds it");
    openRoom(0,STATE_FEED);click(65,103);
    require(kitchenPhase==KITCHEN_SERVE && kitchenDish==DISH_TOMATO_EGG_SOUP && snackStock[PASTRY_EGG]==1,"unfinished dinner survives returning home");
    refresh();screenshot(root/L"screenshots"/L"test-kitchen-serve.png");
    click(10,44);require(pet.totalFeeds==beforeFeeds,"the menu board is not a feed hotspot");
    click(114,125);require(kitchenPhase==KITCHEN_RESULT && pet.hunger==75 && mealSatietyGain==65 && pet.totalFeeds==beforeFeeds+1,"tapping soup on the table feeds once for 65 satiety");
    click(114,125);require(pet.totalFeeds==beforeFeeds+1,"tapping a used plate cannot repeat rewards");
    refresh();screenshot(root/L"screenshots"/L"test-kitchen-result.png");careClipActive=false;
    click(53,191);click(263,16);chooseFromFridge(PANTRY_CARROT);chooseFromFridge(PANTRY_CARROT);
    click(53,191);click(53,191);require(kitchenDish==DISH_MYSTERY_STEW && !snackStock[PANTRY_CARROT],"unlisted pair of portions makes mystery stew");
    click(53,191);advance(KITCHEN_PLATE_MS+160);
    pet.hunger=30;pet.happiness=pet.clean=pet.energy=50;
    click(53,191);
    require(kitchenPhase==KITCHEN_RESULT && pet.totalFeeds==beforeFeeds+2 && pet.hunger-30==mealSatietyGain &&
            mealSatietyGain>=35 && mealSatietyGain<=60 && pet.happiness-50==mealHappyGain && abs(mealHappyGain)<=12 &&
            pet.clean-50==mealCleanGain && abs(mealCleanGain)<=12 && pet.energy-50==mealEnergyGain && abs(mealEnergyGain)<=12,
            "actual mystery effects include three independent signed attributes and satiety, displayed after feeding");
    refresh();screenshot(root/L"screenshots"/L"test-mystery-meal.png");
    click(114,125);require(pet.totalFeeds==beforeFeeds+2 && pet.energy==50+mealEnergyGain,"a redraw or repeated taste does not reroll mystery effects");
    click(53,191);click(160,191);click(160,191);
}
