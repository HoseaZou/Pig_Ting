// Exercise actual touch navigation for all four desserts, with deliberately
// insufficient supplies on first entry. No simulated shopping outside the market.
{
    auto previousPet=pet;
    // All four desserts need more than the starter wallet. Earn the shortfall
    // through real study loops; never inject free coins or fridge ingredients.
    pet.level=MAX_LEVEL;pet.exp=0;switchTo(STATE_IDLE);advance(300);
    for(int segment=0;segment<2;++segment) {
        openRoom(1,STATE_STUDY);
        const auto beforeCoins=coinBalance(),beforeStudy=study.totalSeconds;
        click(53,191);advance(300000);
        require(currentState==STATE_IDLE && !studyRunning && study.totalSeconds==beforeStudy+300 &&
                coinBalance()==beforeCoins+100,"dessert shopping earns each extra 100 coins by studying five real minutes");
    }
    auto previousStudy=study.totalSeconds;
    pet.level=1;pet.exp=0;study.totalSeconds=0;switchTo(STATE_IDLE);advance(300);
    openRoom(0,STATE_FEED);click(179,103);
    require(pastryActive && pastryPhase==PASTRY_MENU,"the dessert counter works at level one with no study");
    click(53,191);key(0);
    require(pastryActive && pastryPhase==PASTRY_MENU,"former recommendation slot and A cannot select a recipe");
    refresh();screenshot(root/L"screenshots"/L"test-pastry-menu.png");
    for(int r=0;r<SNACK_RECIPE_COUNT;++r) {
        pastryClipActive=(r==0);pet.exp=0;
        const int feeds=pet.totalFeeds;
        click(r%2?230:65,r/2?105:60);
        require(pastryPhase==PASTRY_DETAIL && pastrySelection==r,"recipe cards open measured ingredient lists");
        uint16_t prior[SNACK_GOOD_COUNT];memcpy(prior,snackStock,sizeof(prior));
        if(!snackCanMake(r)) {
            click(53,191);
            require(kitchenScene==KITCHEN_MARKET && !pastryActive && !memcmp(prior,snackStock,sizeof(prior)) &&
                    pet.totalFeeds==feeds,"missing ingredients navigate to market without changing the fridge or feeding");
            for(int id=0;id<SNACK_GOOD_COUNT;++id)
                while(snackStock[id]<snackNeed(r,id)) buyAtMarket(id);
            click(160,191);
            require(pastryActive && pastryPhase==PASTRY_DETAIL && pastrySelection==r,"return from shopping keeps the selected recipe");
        }
        if(!r) {refresh();screenshot(root/L"screenshots"/L"test-snack-detail.png");}
        memcpy(prior,snackStock,sizeof(prior));click(53,191);
        require(pastryPhase==PASTRY_MAKE && pet.totalFeeds==feeds,"starting a dessert consumes only ingredients, not the feeding reward");
        for(int id=0;id<SNACK_GOOD_COUNT;++id)
            require(snackStock[id]+snackNeed(r,id)==prior[id],"pastry uses the exact same fridge as savory dishes");
        click(53,191);advance(400);refresh();
        screenshot(root/L"screenshots"/("test-snack-make-"+std::to_string(r+1)+".png"));
        advance(PASTRY_MAKE_MS);
        require(pastryPhase==PASTRY_SERVE && !pastryRewarded && pet.totalFeeds==feeds,"cooking finishes at a dining table, not in the pig's mouth");
        if(!r) {
            click(160,191);click(65,103);click(160,191);click(179,103);
            require(pastryPhase==PASTRY_SERVE && pastrySelection==0,"visiting the stove does not discard a plated dessert");
        }
        pet.hunger=r==1?95:10;pet.happiness=80;
        refresh();screenshot(root/L"screenshots"/("test-snack-table-"+std::to_string(r+1)+".png"));
        click(15,35);require(pastryPhase==PASTRY_SERVE,"tapping the wall cannot consume a dessert");
        if(r%2) click(53,191);else click(225,90);
        require(pastryPhase==PASTRY_RESULT && pastryRewarded && pet.totalFeeds==feeds+1 &&
                pet.hunger==(r==1?100:75) && pastrySatietyGain==(r==1?5:65) && pet.happiness==90,
                "the feed button and pig both deliver 65 satiety capped at full hunger");
        click(114,125);refresh();require(pet.totalFeeds==feeds+1,"the empty dessert plate cannot feed twice");
        pastryClipActive=false;if(r+1<SNACK_RECIPE_COUNT) click(53,191);
    }
    click(160,191);click(160,191);uint16_t stored[SNACK_GOOD_COUNT];memcpy(stored,snackStock,sizeof(stored));
    loadSnackBasket();require(!memcmp(stored,snackStock,sizeof(stored)),"reloading after dishes and desserts restores the exact shared fridge");
    // Saturating the notification queue must not make an already consumed meal vanish.
    GameEvent savedEvents[EVT_QUEUE_SIZE];memcpy(savedEvents,eventQueue,sizeof(savedEvents));
    int savedHead=evtHead,savedTail=evtTail;evtHead=0;evtTail=EVT_QUEUE_SIZE-1;
    pet.level=MAX_LEVEL;pet.hunger=99;pet.clean=0;pet.energy=100;pet.happiness=0;
    int beforeTaste=pet.totalFeeds;settleTableMeal(true,0);
    require(pet.totalFeeds==beforeTaste+1 && lastTableMeal.hunger==1 && lastTableMeal.clean==pet.clean &&
            pet.clean>=0 && pet.energy<=100 && lastTableMeal.energy==pet.energy-100 && lastTableMeal.happy==pet.happiness,
            "a busy event queue never drops a meal; mystery feedback reports actual clamped changes");
    memcpy(eventQueue,savedEvents,sizeof(savedEvents));evtHead=savedHead;evtTail=savedTail;
    pet=previousPet;study.totalSeconds=previousStudy;
}
