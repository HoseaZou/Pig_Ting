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
        return 0;
    } catch(const std::exception& e) { std::cerr<<"FAIL "<<e.what()<<"\n"; return 1; }
}
