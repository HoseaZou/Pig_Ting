#pragma once
// RTC dated receipts live outside the legacy StudyData blob. One bit per
// civil day across the RTC's accepted range; only a changed block is written.
namespace diary {
constexpr int blocks=10, bytes=366, slots=32;
static uint8_t marks[blocks][bytes]={};
static uint16_t dirty=0, count=0;
struct Entry { uint32_t date, seconds; }; // High bit: restored date lacks an older archived duration.
static Entry history[slots]={};
static bool partial=false;
constexpr uint32_t partialBit=0x80000000UL;
inline int day(uint32_t date) {return calendarDayNumber(date);}
inline bool markedDay(int n) {return n>=0 && n<blocks*bytes*8 && (marks[n/(8*bytes)][n/8%bytes] & (1u<<(n%8)));}
inline bool marked(uint32_t date) {
    return markedDay(day(date));
}
inline void mark(uint32_t date) {
    int n=day(date);
    if(n<0 || marked(date)) return;
    int b=n/(8*bytes);marks[b][n/8%bytes]|=1u<<(n%8);
    ++count;dirty|=1u<<b;
}
inline void flushMarks() {
    for(int b=0;b<blocks;b++) if(dirty&(1u<<b)) {
        char key[12];snprintf(key,sizeof(key),"study_b%d",b);
        if(prefs.putBytes(key,marks[b],bytes)==bytes) dirty&=~(1u<<b);
    }
}
inline void load() {
    count=0;dirty=0;partial=false;
    memset(marks,0,sizeof(marks));memset(history,0,sizeof(history));
    for(int b=0;b<blocks;b++) {
        char key[12];snprintf(key,sizeof(key),"study_b%d",b);
        if(!prefs.isKey(key) || prefs.getBytesLength(key)!=bytes) continue;
        prefs.getBytes(key,marks[b],bytes);
        for(uint8_t x:marks[b]) for(;x;x&=x-1) ++count;
    }
    if(prefs.isKey("study_hist") && prefs.getBytesLength("study_hist")==sizeof(history))
        prefs.getBytes("study_hist",history,sizeof(history));
}
inline const Entry* find(uint32_t date) {
    int n=day(date);
    return n>=0 && history[n%slots].date==date ? &history[n%slots] : nullptr;
}
inline void archive(uint32_t date,uint32_t seconds) {
    int n=day(date);
    if(n<0 || !seconds) return;
    mark(date);
    auto &e=history[n%slots];uint32_t value=seconds|(partial ? partialBit : 0);
    if(e.date!=date || e.seconds!=value) {
        e={date,value};prefs.putBytes("study_hist",history,sizeof(history));
    }
}
}
