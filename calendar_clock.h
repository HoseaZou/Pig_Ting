#pragma once
#include <stdint.h>

// RTC and the desktop synchronization tool both use local civil time.
// No timezone conversion or build timestamp masquerading as today's date.
inline bool validCalendarDate(int year,int month,int day) {
    if(year<2020 || year>2099 || month<1 || month>12 || day<1) return false;
    static const int lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    int length=lengths[month-1];
    if(month==2 && year%4==0 && (year%100!=0 || year%400==0)) ++length;
    return day<=length;
}
inline bool validCalendarTime(int hour,int minute,int second) {
    return hour>=0 && hour<24 && minute>=0 && minute<60 && second>=0 && second<60;
}
inline uint32_t calendarDateKey(int year,int month,int day) {
    return validCalendarDate(year,month,day) ? year*10000u+month*100u+day : 0;
}
inline int calendarDayNumber(uint32_t key) {
    int year=key/10000,month=(key/100)%100,day=key%100;
    if(!validCalendarDate(year,month,day)) return -1;
    int days=day-1;
    for(int y=2020;y<year;++y) days+=(y%4==0 && (y%100!=0 || y%400==0)) ? 366 : 365;
    static const int lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    for(int m=1;m<month;++m) days+=lengths[m-1]+(m==2 && year%4==0 && (year%100!=0 || year%400==0));
    return days;
}

// Inverse used for local calendar labels and midnight splits. Invalid indices
// never wrap outside the trusted RTC range.
inline uint32_t dateFromDayNumber(int n) {
    if(n<0) return 0;
    for(int year=2020;year<=2099;++year) {
        int length=365+(year%4==0);
        if(n>=length) {n-=length;continue;}
        const int months[]={31,28+(year%4==0),31,30,31,30,31,31,30,31,30,31};
        for(int m=0;m<12;++m) {
            if(n<months[m]) return calendarDateKey(year,m+1,n+1);
            n-=months[m];
        }
    }
    return 0;
}
