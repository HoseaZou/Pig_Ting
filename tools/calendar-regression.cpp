// Real sketch regression harness; isolated data, never the hardware NVS.
#include "M5Unified.h"
#include "../Pig_Ting.ino"
#include <iostream>

static void expect(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
    std::cout<<"PASS "<<message<<"\n";
}
static std::time_t localTime(int year,int month,int day,int hour,int minute,int second) {
    std::tm t{}; t.tm_year=year-1900; t.tm_mon=month-1; t.tm_mday=day;
    t.tm_hour=hour;t.tm_min=minute;t.tm_sec=second;t.tm_isdst=-1;
    return std::mktime(&t);
}
static void clockAt(int year,int month,int day,int hour=12,int minute=0,int second=0) {
    M5.Rtc.boot=localTime(year,month,day,hour,minute,second)-sim::elapsed/1000;
    refreshCalendarClock(true);
}
static void careDecayRegression() {
    // Each case loads through the real save boundary to reset every runtime
    // timer, then advances only the host clock and the real updateDecay().
    prefs.begin("care_decay_test",false);
    auto resetCare=[]() {
        currentState=STATE_IDLE;studyRunning=false;
        loadGame();
        pet.hunger=pet.energy=pet.happiness=pet.clean=100;
        pet.mood=MOOD_HAPPY;
        evtHead=evtTail=0;
    };
    auto elapse=[](uint32_t milliseconds) {
        sim::elapsed+=milliseconds;updateDecay();
    };

    resetCare();
    elapse(119999);
    expect(pet.energy==100,"awake energy is unchanged before two accumulated minutes");
    elapse(1);
    expect(pet.energy==99,"awake energy loses one point at exactly two minutes");
    elapse(240001);
    expect(pet.energy==97,"delayed awake updates catch up without discarding a partial interval");
    elapse(119998);
    expect(pet.energy==97,"awake energy retains the remaining millisecond before its next interval");
    elapse(1);
    expect(pet.energy==96,"awake energy consumes a retained fractional interval only once");

    resetCare();
    for(int frame=0;frame<7499;++frame) elapse(16);
    expect(pet.energy==100,"ordinary 16 ms frames do not lose partial awake minutes");
    elapse(16);
    expect(pet.energy==99,"ordinary frame updates still deduct exactly one energy per two minutes");

    resetCare();
    pet.energy=50;switchTo(STATE_SLEEP);
    elapse(9999);
    expect(pet.energy==50,"sleep restores no energy before ten accumulated seconds");
    elapse(1);
    expect(pet.energy==53,"sleep restores three energy at exactly ten seconds");
    elapse(20001);
    expect(pet.energy==59,"delayed sleep updates restore all complete ten-second intervals");
    elapse(9998);
    expect(pet.energy==59,"sleep recovery retains a partial interval without rounding it up");
    elapse(1);
    expect(pet.energy==62,"sleep recovery uses the retained final millisecond once");
    elapse(600000);
    expect(pet.energy==100 && pet.happiness==100,"long sleep caps energy at 100 without losing happiness");

    resetCare();pet.energy=50;
    elapse(119999);switchTo(STATE_SLEEP);
    elapse(9999);
    expect(pet.energy==50,"awake time cannot be credited as sleep recovery");
    elapse(1);
    expect(pet.energy==53,"sleep recovery begins from time actually spent sleeping");
    switchTo(STATE_IDLE);elapse(1);
    expect(pet.energy==52,"awake fractional minutes survive sleep without charging the sleeping time");
    switchTo(STATE_SLEEP);elapse(9999);switchTo(STATE_IDLE);elapse(120000);
    expect(pet.energy==51,"awake accumulation excludes time spent in a second sleep");
    switchTo(STATE_SLEEP);elapse(1);
    expect(pet.energy==54,"fractional sleep recovery survives a waking interval");

    resetCare();
    elapse(299999);
    expect(pet.happiness==100,"happiness is unchanged before five eligible minutes");
    elapse(1);
    expect(pet.happiness==99,"healthy recently accompanied care loses one happiness at exactly five minutes");

    struct HappyCase {
        int hunger,energy,clean;
        uint32_t priorQuiet;
        int expected;
        const char* message;
    };
    const HappyCase happyCases[]={
        {100,100,100,299999,99,"quiet time below ten minutes adds no happiness penalty"},
        {100,100,100,300000,98,"exactly ten quiet minutes add one happiness penalty"},
        {34,100,100,0,98,"satiety below 30 adds one happiness penalty"},
        {100,21,100,0,98,"energy below 20 adds one happiness penalty"},
        {100,100,29,0,98,"cleanliness below 30 adds one happiness penalty"},
        {35,22,30,0,99,"satiety 30, energy 20 and cleanliness 30 do not add penalties"},
        {34,21,29,300000,97,"all four extra happiness penalties are capped at three points total"}
    };
    for(const auto& test:happyCases) {
        resetCare();pet.hunger=test.hunger;pet.energy=test.energy;pet.clean=test.clean;
        pet.lastInteractTime=millis()-test.priorQuiet;
        elapse(300000);
        expect(pet.happiness==test.expected,test.message);
    }

    resetCare();pet.hunger=50;
    const auto beforeDecay=pet;
    const auto coinsBeforeDecay=coinBalance(),studyBeforeDecay=study.totalSeconds;
    elapse(1800000);
    expect(pet.happiness==87 && pet.hunger==20 && pet.energy==85 && pet.clean==97,
           "delayed care evaluates each five-minute window using needs at that window");
    expect(pet.level==beforeDecay.level && pet.exp==beforeDecay.exp &&
           pet.totalFeeds==beforeDecay.totalFeeds && pet.totalPlays==beforeDecay.totalPlays &&
           pet.totalPets==beforeDecay.totalPets && pet.totalInteracts==beforeDecay.totalInteracts &&
           coinBalance()==coinsBeforeDecay && study.totalSeconds==studyBeforeDecay,
           "passive care changes neither normal growth nor wallet, learning or interaction counts");
    resetCare();pet.hunger=50;
    for(int second=0;second<1800;++second) elapse(1000);
    expect(pet.happiness==87 && pet.hunger==20 && pet.energy==85 && pet.clean==97,
           "frequent and delayed updates produce the same half-hour care result");

    resetCare();elapse(299999);switchTo(STATE_SLEEP);elapse(900000);
    expect(pet.happiness==100,"sleep never advances or spends a partial five-minute happiness window");
    switchTo(STATE_IDLE);elapse(1);
    expect(pet.happiness==99,"waking resumes only the eligible fraction without a happiness backlog");

    resetCare();elapse(299999);switchTo(STATE_STUDY);
    studyRunning=true;updateDecay();elapse(900000);
    expect(pet.happiness==100 && pet.energy==91,
           "actual study excludes happiness loss but still uses awake energy");
    studyRunning=false;updateDecay();elapse(1);
    expect(pet.happiness==99,"pausing study resumes the preserved happiness fraction without back-charging learning");
    resetCare();switchTo(STATE_STUDY);elapse(300000);
    expect(pet.happiness==99,"a paused study page is not treated as actual studying");

    resetCare();elapse(599999);
    expect(pet.mood==MOOD_HAPPY,"healthy care stays happy just before ten minutes without interaction");
    elapse(1);
    expect(pet.mood==MOOD_BORED,"healthy care becomes bored at exactly ten quiet minutes");
    elapse(1199999);
    expect(pet.mood==MOOD_BORED,"healthy care remains bored just before thirty quiet minutes");
    elapse(1);
    expect(pet.mood==MOOD_SAD,"healthy care becomes sad at exactly thirty quiet minutes");
    resetCare();pet.happiness=21;updateDecay();
    expect(pet.mood==MOOD_HAPPY,"happiness above 20 is not the sad threshold");
    pet.happiness=20;updateDecay();
    expect(pet.mood==MOOD_SAD,"happiness of exactly 20 becomes sad even before prolonged neglect");

    resetCare();pet.hunger=29;pet.energy=19;pet.happiness=20;
    pet.lastInteractTime=millis()-1800000UL;updateDecay();
    expect(pet.mood==MOOD_HUNGRY,"hunger takes priority over low energy and sadness");
    pet.hunger=30;updateDecay();
    expect(pet.mood==MOOD_SLEEPY,"low energy takes priority over sadness when satiety is adequate");
    pet.energy=20;updateDecay();
    expect(pet.mood==MOOD_SAD,"sadness applies when hunger and energy no longer take priority");

    resetCare();pet.happiness=80;
    processEvent({EVT_PLAY_MISS,0});
    elapse(9999);
    expect(pet.mood==MOOD_SAD,"an actual short care reaction remains visible for ten seconds");
    elapse(1);
    expect(pet.mood==MOOD_HAPPY,"short care feedback yields to the current needs after ten seconds");

    resetCare();pet.hunger=pet.energy=pet.happiness=pet.clean=1;
    elapse(1200000);
    expect(pet.hunger==0 && pet.energy==0 && pet.happiness==0 && pet.clean==0,
           "all passive care attributes clamp at zero");
    resetCare();elapse(299999);saveGame();loadGame();elapse(1);
    expect(pet.energy==98 && pet.happiness==100,"loading a save clears pre-reboot energy and happiness fractions");
    elapse(119999);
    expect(pet.energy==97,"awake energy restarts its full two-minute clock after loading");
    elapse(179999);
    expect(pet.happiness==100,"reloaded happiness waits for five new eligible minutes");
    elapse(1);
    expect(pet.happiness==99,"reloaded happiness spends one point only at its new five-minute boundary");

    sim::elapsed=0xFFFFFFF0ULL;resetCare();elapse(119999);
    expect(pet.energy==100,"awake energy preserves its interval across millis rollover");
    elapse(1);
    expect(pet.energy==99,"the two-minute energy boundary remains exact across millis rollover");
}
int main() {
    try {
        sim::headless=true;
        sim::dataRoot=std::filesystem::path("simulator/build")/
            ("calendar-test-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
        M5.Rtc.boot=localTime(2026,11,17,23,59,59);
        setup(); bootAnimationActive=false;
        studyRunning=true;studySessionSeconds=0;studyTargetMinutes=25;studyTickMs=millis();
        study.totalSeconds=100;study.todaySeconds=100;study.lastDateKey=20261117;
        sim::elapsed+=2000; loop();
        expect(study.totalSeconds==102,"midnight preserves accumulated learning");
        expect(study.todaySeconds==1,"midnight credits only seconds after midnight to today");
        expect(study.lastDateKey==20261118,"daily learning records the actual new date");
        expect(diary::count==2 && diary::find(20261117) && diary::find(20261117)->seconds==101,
               "a real midnight preserves yesterday and checks in both studied days");
        studyRunning=false;
        int logins=pet.loginDays;
        checkNewDay();
        expect(pet.loginDays==logins,"same-day checks cannot duplicate login credit");
        clockAt(2026,11,17);checkNewDay();
        expect(pet.loginDays==logins,"clock rollback cannot duplicate login credit");
        clockAt(2026,11,19);checkNewDay();
        expect(pet.loginDays==logins+1 && loginStreak==3,"three consecutive dates produce three-day streak");
        clockAt(2026,11,20);checkNewDay();
        expect(pet.loginDays==logins+2 && loginStreak==4,"login count and streak are not capped at three");
        clockAt(2026,11,23);checkNewDay();
        expect(pet.loginDays==logins+3 && loginStreak==1,"missing days reset streak without awarding absent logins");
        checkStudyDay();
        expect(study.todaySeconds==0 && study.totalSeconds==102,"new date clears today only, not lifetime learning");
        expect(diary::count==2,"login-only and paused days never become study check-ins");

        clockAt(1970,1,1);checkNewDay();checkStudyDay();
        expect(rtcDateKey()==0 && pet.loginDays==logins+3 && study.lastDateKey==20261123,
               "invalid RTC neither invents a login nor wipes the previous daily record");
        expect(validCalendarDate(2024,2,29) && !validCalendarDate(2026,2,29) && !validCalendarDate(2026,4,31),
               "calendar validates leap days and month lengths");
        auto beforeSync=study.totalSeconds;
        auto beforeLevel=pet.level;auto beforeExp=pet.exp;
        handleClockCommand("TIME 2026-02-30 12:00:00");
        expect(rtcDateKey()==0,"malformed clock synchronization cannot normalize an impossible date");
        for(char ch:std::string("TIME 2026-11-17 15:04:05\n")) Serial.input.push_back(ch);
        updateClockSerial();
        expect(clockDate==20261117 && clockSecondOfDay==15*3600+4*60+5,
               "USB clock command sets and reads back a real local date/time");
        expect(study.totalSeconds==beforeSync && pet.level==beforeLevel && pet.exp==beforeExp &&
               pet.loginDays==logins+3 && prefs.getUInt(DAY_KEY)==20261123,
               "clock correction preserves total learning/growth and does not award a new login");
        expect(study.todaySeconds==101 && diary::count==2,"clock rollback recalls the real date without another check-in");

        clockAt(2026,11,18);checkNewDay();clockAt(2026,11,23);checkNewDay();
        expect(pet.loginDays==logins+3,"revisiting recorded dates after explicit clock correction grants no duplicate logins");
        M5.Rtc.voltageLow=true;refreshCalendarClock(true);
        expect(clockDate==0,"low-voltage RTC is untrusted even with a valid-looking date");
        M5.Rtc.voltageLow=false;
        clockAt(2026,11,23,23,59,59);checkStudyDay();
        studyRunning=true;sim::elapsed+=750;studyTickMs=millis();anchorStudyClock();
        sim::elapsed+=250;loop();sim::elapsed+=750;loop();
        expect(study.todaySeconds==0 && study.lastDateKey==20261124,"fractional tick spanning midnight is not a full new-day second");
        studyRunning=false;
        clockAt(2028,2,29,23,59,58);checkStudyDay();anchorStudyClock();
        studyRunning=true;studyTickMs=millis();studySessionSeconds=58;studyTargetMinutes=1;
        auto oldTotal=study.totalSeconds;auto oldCount=diary::count;
        sim::elapsed+=7000;updateStudyClock();
        expect(!studyRunning && study.totalSeconds==oldTotal+2 && study.todaySeconds==0 &&
               diary::find(20280229) && diary::find(20280229)->seconds==2 &&
               diary::count==oldCount+1 && !diary::marked(20280301),
               "target ending on leap-day midnight caps delayed ticks and never checks in March 1");
        loadStudyJournal();
        expect(diary::count==oldCount+1 && diary::marked(20280229) && study.todaySeconds==0,
               "check-in and daily history survive a reload without counting twice");
        clockAt(2028,3,1,11);checkStudyDay();anchorStudyClock();
        studyRunning=true;studySessionSeconds=0;studyTargetMinutes=25;studyTickMs=millis();
        M5.Rtc.voltageLow=true;sim::elapsed+=2000;updateStudyClock();
        expect(study.totalSeconds==oldTotal+4 && !diary::marked(20280301) && !rtcDateKey(),
               "an invalid RTC counts elapsed study only, not a dated receipt");
        M5.Rtc.voltageLow=false;sim::elapsed+=1000;updateStudyClock();
        expect(!diary::marked(20280301),"clock recovery does not retroactively date an untrusted interval");
        sim::elapsed+=1000;updateStudyClock();
        expect(diary::marked(20280301) && study.todaySeconds==1,"the next trusted second checks in once");
        clockAt(2028,3,4);sim::elapsed+=1000;updateStudyClock();
        expect(study.todaySeconds==0 && !diary::marked(20280304) && !diary::marked(20280302),
               "RTC jump is not replayed as real midnights or dated learning");
        studyRunning=false;
        pet.hunger=80;hungerTickMs=millis();pet.lastDecayTime=millis();
        sim::elapsed+=59999;updateDecay();
        expect(pet.hunger==80,"hunger does not decay before one minute");
        sim::elapsed++;updateDecay();
        expect(pet.hunger==79,"hunger loses exactly one point at one minute");
        sim::elapsed+=120000;updateDecay();
        expect(pet.hunger==77,"hunger catches up at one point per minute");
        sim::headless=false;
        auto realNow=std::time(nullptr);
        auto pcDate=*std::localtime(&realNow);
        auto displayed=M5.Rtc.getDateTime();
        expect(displayed.date.year==pcDate.tm_year+1900 && displayed.date.month==pcDate.tm_mon+1 &&
               displayed.date.date==pcDate.tm_mday && displayed.time.hours==pcDate.tm_hour,
               "interactive simulator date/time follows the real PC, not virtual elapsed time");
        sim::headless=true;
        // A pre-diary namespace contains one legacy blob and no dated history.
        static_assert(sizeof(StudyData)==28,"v1 study layout is part of the save contract");
        prefs.begin("legacy_diary");
        resetStudyData();study.totalSeconds=47000;study.todaySeconds=73;study.lastDateKey=20261008;
        prefs.putBytes(STUDY_KEY,&study,sizeof(study));loadStudyJournal();
        expect(diary::count==1 && diary::marked(20261008) && study.totalSeconds==47000 && study.todaySeconds==73,
               "legacy migration imports only the one proven study date and preserves original totals");
        loadStudyJournal();expect(diary::count==1,"loading the legacy date again is idempotent");
        prefs.begin("coin_midnight");loadStudyJournal();loadSnackBasket();resetStudyData();
        clockAt(2028,3,6,23,59,59);checkStudyDay();anchorStudyClock();
        study.todaySeconds=299;study.totalSeconds=299;
        studyRunning=true;studySessionSeconds=0;studyTargetMinutes=60;studyTickMs=millis();
        const auto startingCoins=coinBalance();
        prefs.failNextBlobKey=SNACK_WALLET_KEY;
        sim::elapsed+=301000;updateStudyClock();
        expect(study.todaySeconds==300 && coinBalance()==startingCoins && studyPay::failed,
               "failed final reward before midnight does not let a later date jump the queue");
        sim::elapsed+=5000;updateStudyClock();
        expect(!studyPay::failed && coinBalance()==startingCoins+200 && studyCoinsForDay(20280307)==100,
               "retry pays both days in order after a midnight split and temporary NVS failure");
        // No touches or explicit draw calls: the ordinary page refresh must notice the RTC.
        studyRunning=false;evtHead=evtTail;sim::rendering=true;
        for(bool preview:{false,true}) {
            currentState=preview?STATE_WARDROBE:STATE_IDLE;
            homeScene=draftScene=100;wardrobeSlot=SCENE_TAB;
            clockAt(2028,3,7,preview?5:17,59,59);
            needRedraw=true;loop();
            auto pane=[&](){
                std::vector<COLORREF> pixels;
                for(int y=0;y<16;++y) for(int x=0;x<95;++x)
                    pixels.push_back(GetPixel(M5.Display.dc(),(preview?14:100)+x,(preview?75:48)+y));
                return pixels;
            };
            const auto before=pane();
            sim::elapsed+=1000;loop();
            expect(pane()!=before && currentWindowNight()==!preview,
                   preview?"wardrobe repaints at sunrise without input":"living room repaints at sunset without input");
        }
        careDecayRegression();
        return 0;
    } catch(const std::exception& e) { std::cerr<<"FAIL "<<e.what()<<"\n"; return 1; }
}
