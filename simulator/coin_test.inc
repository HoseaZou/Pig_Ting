// Exercise the same setup()/loop(), buttons and shelf as the desktop app.
// The subprocess owns an isolated save; only the external RTC is injected.
void setTestClock(int day) {
    std::tm wall{};
    wall.tm_year=126;wall.tm_mon=10;wall.tm_mday=day;wall.tm_hour=12;
    M5.Rtc.setDateTime(&wall);clockReadOnce=false;
}

int coinTest(const std::string& checkpoint) {
    setTestClock(checkpoint=="next-day" ? 29 : 28);
    setup();advance(BOOT_ANIMATION_MS+200);
    if(!checkpoint.empty()) {
        require(!studyRunning,"a fresh coin-check process never resumes an abandoned study clock");
        if(checkpoint=="partial")
            require(coinBalance()==0 && study.totalSeconds==299 && study.todaySeconds==299 &&
                    studyCoinsForDay(20261128)==0 && snackStock[PASTRY_MILK]==200 && !snackStock[PANTRY_TOMATO],
                    "restarting below five minutes keeps the spent wallet, fridge and unpaid daily progress");
        else if(checkpoint=="reward")
            require(coinBalance()==80 && study.totalSeconds==300 && study.todaySeconds==300 &&
                    studyCoinsForDay(20261128)==100 && snackStock[PASTRY_MILK]==200 && snackStock[PANTRY_TOMATO]==200,
                    "restarting restores the 100-coin study receipt and the subsequent 20-coin purchase together");
        else if(checkpoint=="cap")
            require(coinBalance()==100 && study.totalSeconds==1800 && study.todaySeconds==1800 &&
                    studyCoinsForDay(20261128)==500 && snackStock[PASTRY_MILK]==400 && snackStock[PANTRY_TOMATO]==400,
                    "restarting preserves a capped day and the full catalog bought from its earnings");
        else if(checkpoint=="next-day")
            require(coinBalance()==200 && study.totalSeconds==2100 && study.todaySeconds==300 &&
                    studyCoinsForDay(20261129)==100 && snackStock[PASTRY_MILK]==400 && snackStock[PANTRY_TOMATO]==400,
                    "restarting on the next day retains its independent reward and the previous inventory");
        else throw std::runtime_error("Unknown coin persistence checkpoint");
        const auto balance=coinBalance();
        for(int i=0;i<3;++i) {
            settleStudyCoins(rtcDateKey(),study.todaySeconds);checkStudyDay();advance(1000);
        }
        require(coinBalance()==balance && !studyRunning,
                "reloading and repeated settlement never mint the same study reward twice");
        return 0;
    }
    require(coinBalance()==100 && studyCoinsForDay(20261128)==0,
            "a fresh save starts with 100 coins and no issued study reward");
    auto openCoinRoom=[&](int card,GameState expected) {
        require(currentState==STATE_IDLE,"coin walkthrough starts room navigation at home");
        key(2);click(card%2?240:80,card/2?130:75);
        require(currentState==expected,"coin walkthrough enters the real room card");
    };
    auto shelfPosition=[&](int id) {
        for(int n=0;n<MARKET_PAGE_COUNT;++n) {
            for(int slot=0;slot<6;++slot) if(kitchenMarketItemAt(snackPage,slot)==id)
                return std::pair<int,int>{57+103*(slot%3),70+50*(slot/3)};
            click(263,16);
        }
        throw std::runtime_error("Coin test cannot find requested market item");
    };
    auto buyCoinPack=[&](int id) {
        uint16_t before[SNACK_GOOD_COUNT];memcpy(before,snackStock,sizeof(before));
        const auto balance=coinBalance();auto point=shelfPosition(id);
        click(point.first,point.second);
        require(balance>=20 && coinBalance()==balance-20,
                "one real market purchase spends exactly 20 coins");
        bool onlyRequested=true;
        for(int item=0;item<SNACK_GOOD_COUNT;++item)
            onlyRequested&=snackStock[item]==before[item]+(item==id?SNACK_GOODS[id].pack:0);
        require(onlyRequested,"a paid shelf pack changes only its requested fridge balance");
    };
    auto settledHome=[&]() {
        if(currentState==STATE_LEVELUP) {advance(3100);click(160,100);}
        require(currentState==STATE_IDLE && !studyRunning,"finishing a real study segment returns home");
    };
    openCoinRoom(0,STATE_FEED);click(267,191);
    require(kitchenScene==KITCHEN_MARKET,"coin walkthrough opens the real grocery market");
    refresh();screenshot(root/L"screenshots"/L"test-coins-market-initial.png");
    auto milk=shelfPosition(PASTRY_MILK);
    sim::input(sim::Input::Down,milk.first,milk.second);tick();advance(1500);
    require(coinBalance()==80 && snackStock[PASTRY_MILK]==200,
            "holding a shelf buys one pack once, not another pack every frame");
    sim::input(sim::Input::Up,milk.first,milk.second);tick();advance(120);
    require(coinBalance()==80 && snackStock[PASTRY_MILK]==200,
            "releasing a purchased shelf does not charge a second time");
    for(int id:{PASTRY_FLOUR,PASTRY_EGG,PASTRY_SUGAR,PASTRY_CREAM}) buyCoinPack(id);
    require(coinBalance()==0,"the 100 starter coins buy exactly five 20-coin packs");
    uint16_t emptyWalletStock[SNACK_GOOD_COUNT];memcpy(emptyWalletStock,snackStock,sizeof(emptyWalletStock));
    auto tomato=shelfPosition(PANTRY_TOMATO);click(tomato.first,tomato.second);
    require(coinBalance()==0 && !memcmp(emptyWalletStock,snackStock,sizeof(emptyWalletStock)) &&
            std::string(hallNotice).find("金币不足")!=std::string::npos &&
            std::string(hallNotice).find("5分钟")!=std::string::npos,
            "an unfunded purchase changes neither coins nor stock and points to studying");
    refresh();screenshot(root/L"screenshots"/L"test-coins-market-insufficient.png");
    key(1);key(1);advance(300000);
    require(currentState==STATE_IDLE && coinBalance()==0 && study.totalSeconds==0,
            "five idle minutes do not earn study coins");
    openCoinRoom(1,STATE_STUDY);click(267,191);
    for(int i=0;i<4;++i) click(53,191);
    click(160,191);require(studyTargetMinutes==5 && !studyEditingTarget,"coin walkthrough sets its target through real study controls");
    click(53,191);advance(299000);click(53,191);
    require(!studyRunning && study.totalSeconds==299 && study.todaySeconds==299 &&
            coinBalance()==0 && studyCoinsForDay(20261128)==0,
            "4 minutes 59 seconds of actual study cannot pay the five-minute reward");
    refresh();screenshot(root/L"screenshots"/L"test-coins-study-under-five.png");
    advance(10000);
    require(study.totalSeconds==299 && coinBalance()==0,"paused time cannot cross a coin reward threshold");
    runTestProcess(L"--verify-coins partial","a new process preserves sub-threshold study without gifting starter coins again");
    click(160,191);settledHome();
    openCoinRoom(1,STATE_STUDY);click(53,191);advance(1000);click(53,191);
    require(!studyRunning && study.totalSeconds==300 && study.todaySeconds==300 &&
            coinBalance()==100 && studyCoinsForDay(20261128)==100,
            "separate real study segments accumulate to exactly five minutes and award 100 coins");
    refresh();screenshot(root/L"screenshots"/L"test-coins-study-reward.png");
    click(160,191);settledHome();
    openCoinRoom(0,STATE_FEED);click(267,191);buyCoinPack(PANTRY_TOMATO);
    require(coinBalance()==80,"the freshly earned study coins can buy real groceries immediately");
    refresh();screenshot(root/L"screenshots"/L"test-coins-market-after-study.png");
    settleStudyCoins(20261128,300);settleStudyCoins(20261128,299);checkStudyDay();
    require(coinBalance()==80 && studyCoinsForDay(20261128)==100,
            "repeating a receipt or presenting a shorter saved duration cannot issue another reward");
    runTestProcess(L"--verify-coins reward","a new process restores paid groceries without repeating the study reward");
    key(1);key(1);
    auto studyFiveMinutes=[&]() {
        openCoinRoom(1,STATE_STUDY);
        const auto total=study.totalSeconds;
        click(53,191);advance(300000);
        require(!studyRunning && study.totalSeconds==total+300,
                "a complete five-minute target credits 300 actual study seconds");
        settledHome();
    };
    const unsigned dailyRewards[]={200,300,400,500};
    const uint32_t afterReward[]={180,280,380,480};
    for(int segment=0;segment<4;++segment) {
        studyFiveMinutes();
        require(studyCoinsForDay(20261128)==dailyRewards[segment] && coinBalance()==afterReward[segment],
                "each subsequent real five-minute segment awards another 100 coins up to 500 per day");
    }
    studyFiveMinutes();
    require(study.totalSeconds==1800 && study.todaySeconds==1800 &&
            studyCoinsForDay(20261128)==500 && coinBalance()==480,
            "studying beyond 25 daily minutes keeps the day's coin award capped at 500");
    openCoinRoom(1,STATE_STUDY);refresh();screenshot(root/L"screenshots"/L"test-coins-study-daily-cap.png");
    click(160,191);settledHome();
    openCoinRoom(0,STATE_FEED);click(267,191);
    for(int id=0;id<SNACK_GOOD_COUNT;++id) buyCoinPack(id);
    require(coinBalance()==100,"all 19 savory and pastry shelf packs use the same 20-coin price");
    runTestProcess(L"--verify-coins cap","a new process preserves the daily cap after buying every market ingredient");
    key(1);key(1);
    setTestClock(29);advance(1000);checkStudyDay();
    require(study.todaySeconds==0 && studyCoinsForDay(20261129)==0 && coinBalance()==100,
            "a new calendar day resets daily progress without gifting a reward or resetting the wallet");
    studyFiveMinutes();
    require(study.totalSeconds==2100 && study.todaySeconds==300 &&
            studyCoinsForDay(20261129)==100 && coinBalance()==200,
            "the next day's first real five minutes can earn 100 coins after the prior day's cap");
    openCoinRoom(1,STATE_STUDY);refresh();screenshot(root/L"screenshots"/L"test-coins-study-next-day.png");
    click(160,191);settledHome();
    setTestClock(28);advance(1000);checkStudyDay();
    settleStudyCoins(20261128,1800);settleStudyCoins(0,3600);settleStudyCoins(20260230,3600);
    require(coinBalance()==200 && studyCoinsForDay(20261129)==100,
            "rolling the RTC back or presenting an invalid date cannot replay an old study reward");
    setTestClock(29);advance(1000);checkStudyDay();
    runTestProcess(L"--verify-coins next-day","a new process restores the next day's paid receipt without replaying the prior day");
    std::cout<<"Coin integration scenarios passed. Isolated test data: "<<sim::dataRoot.u8string()<<"\n";
    return 0;
}
