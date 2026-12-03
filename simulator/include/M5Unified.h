#pragma once
// Desktop-only compatibility layer. Arduino builds never include this directory.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <random>
#include <string>
#include <vector>
#include <stdexcept>

using std::min;
using std::max;
constexpr double PI = 3.14159265358979323846;
template<class T> T constrain(T v, T lo, T hi) { return min(hi, max(lo, v)); }
inline long map(long v, long a, long b, long c, long d) { return c + (v-a)*(d-c)/(b-a); }

namespace sim {
inline uint64_t elapsed = 0;
inline bool rendering = true;
inline bool headless = false;
inline bool audioEnabled = true;
inline std::filesystem::path dataRoot;
inline std::mt19937 rng{42};
inline HWND window = nullptr;
inline uint64_t frames = 0;
inline std::deque<std::string> logs;
inline void log(const std::string& text) {
    logs.push_back(text);
    if (logs.size() > 10) logs.pop_front();
}
inline std::wstring wide(const char* text) {
    int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
    if (n <= 1) return {};
    std::wstring result(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text, -1, result.data(), n);
    result.pop_back();
    return result;
}
inline COLORREF rgb(uint16_t c) {
    return RGB(((c>>11)&31)*255/31, ((c>>5)&63)*255/63, (c&31)*255/31);
}
struct Input { enum Kind { Down, Move, Up, Key } kind; int x; int y; };
inline std::deque<Input> inputs;
inline void input(Input::Kind kind, int x, int y=0) { inputs.push_back({kind,x,y}); }
}
inline unsigned long millis() { return static_cast<uint32_t>(sim::elapsed); }
// The host drives virtual time and pacing; sketch delay() never blocks the UI.
inline void delay(unsigned long) {}
inline uint32_t esp_random() { return sim::rng(); }
inline void randomSeed(unsigned long seed) { sim::rng.seed(seed); }
inline long random(long lo, long hi) {
    return hi <= lo ? lo : std::uniform_int_distribution<long>(lo,hi-1)(sim::rng);
}
inline long random(long hi) { return random(0,hi); }
namespace fonts { inline int efontCN_14 = 0; }

class M5Canvas {
    HDC dc_ = nullptr;
    HBITMAP bitmap_ = nullptr;
    HGDIOBJ oldBitmap_ = nullptr;
    uint32_t* dibPixels_=nullptr;
    int dibWidth_=0,dibHeight_=0;
    std::array<HFONT, 5> fonts_{};
    int x_ = 0, y_ = 0, size_ = 1;
    uint16_t textColor_ = 0xffff;
    void shape(bool fill, uint16_t color, const std::function<void(HDC)>& draw);
public:
    explicit M5Canvas(void* = nullptr) {}
    ~M5Canvas();
    M5Canvas(const M5Canvas&) = delete;
    M5Canvas& operator=(const M5Canvas&) = delete;
    bool createSprite(int w, int h);
    HDC dc() const { return dc_; }
    void setFont(const void*) {}
    void setTextWrap(bool) {}
    void setColorDepth(int) {}
    void setRotation(int) {}
    int getColorDepth() const { return 16; }
    void setTextColor(uint16_t color) { textColor_ = color; }
    void setTextSize(int s) { size_ = constrain(s,1,4); }
    void setCursor(int x,int y) { x_=x; y_=y; }
    int textWidth(const char* s) const;
    void print(const char* s);
    void print(int n) { print(std::to_string(n).c_str()); }
    void printf(const char* fmt, ...);
    void fillScreen(uint16_t color) { fillRect(0,0,320,240,color); }
    void fillRect(int x,int y,int w,int h,uint16_t color);
    void fillRectAlpha(int x,int y,int w,int h,uint8_t alpha,uint16_t color);
    void drawRect(int x,int y,int w,int h,uint16_t color);
    void fillRoundRect(int x,int y,int w,int h,int r,uint16_t color);
    void drawRoundRect(int x,int y,int w,int h,int r,uint16_t color);
    void fillEllipse(int x,int y,int rx,int ry,uint16_t color);
    void fillCircle(int x,int y,int r,uint16_t color) { fillEllipse(x,y,r,r,color); }
    void drawCircle(int x,int y,int r,uint16_t color);
    void drawLine(int x,int y,int x2,int y2,uint16_t color);
    void drawFastHLine(int x,int y,int w,uint16_t color) { drawLine(x,y,x+w-1,y,color); }
    void drawFastVLine(int x,int y,int h,uint16_t color) { drawLine(x,y,x,y+h-1,color); }
    void drawPixel(int x,int y,uint16_t color) { if(sim::rendering) SetPixelV(dc_,x,y,sim::rgb(color)); }
    void fillTriangle(int x,int y,int x2,int y2,int x3,int y3,uint16_t color);
    void pushSprite(int,int);
};

struct TouchDetail {
    int x=0,y=0;
    bool down=false, pressed=false, released=false;
    bool isPressed() const { return down; }
    bool wasPressed() const { return pressed; }
    bool wasReleased() const { return released; }
};
struct SimTouch {
    TouchDetail detail;
    int getCount() const { return detail.down ? 1 : 0; }
    const TouchDetail& getDetail(int) const { return detail; }
};
struct SimButton { bool clicked=false; bool wasClicked() const { return clicked; } };
class SimSpeaker {
    HWAVEOUT device_=nullptr;
    WAVEHDR header_{};
    std::vector<int16_t> samples_;
    uint8_t volume_=64;
    bool submit(std::vector<int16_t> samples);
public:
    uint64_t calls=0;
    uint64_t rawCalls=0;
    size_t lastRawSamples=0;
    ~SimSpeaker() { stop(); if(device_) waveOutClose(device_); }
    void setVolume(uint8_t v) { volume_=v; }
    void tone(uint16_t freq, uint32_t duration);
    bool playRaw(const int16_t* data,size_t count,uint32_t rate=44100,bool stereo=false,
                 uint32_t repeat=1,int channel=-1,bool stopCurrent=false);
    void stop();
};
struct SimRtc {
    bool voltageLow=false;
    bool getVoltLow() const { return voltageLow; }
    struct Date { int year,month,date; };
    struct Time { int hours,minutes,seconds; };
    struct DateTime { Date date; Time time; };
    std::time_t boot=std::time(nullptr);
    std::time_t localClockOffset=0;
    void begin() {}
    Date getDate() const {
        return getDateTime().date;
    }
    DateTime getDateTime() const {
        // Interactive date/time follows the PC clock even when gameplay is
        // paused or accelerated. Headless fixtures retain an injectable clock.
        auto now=sim::headless ? boot+static_cast<std::time_t>(sim::elapsed/1000) :
                                std::time(nullptr)+localClockOffset;
        auto d=*std::localtime(&now);
        return {{d.tm_year+1900,d.tm_mon+1,d.tm_mday},{d.tm_hour,d.tm_min,d.tm_sec}};
    }
    void setDateTime(const std::tm* value) {
        voltageLow=false;
        auto stamp=*value;stamp.tm_isdst=-1;
        auto requested=std::mktime(&stamp);
        if(sim::headless) boot=requested-static_cast<std::time_t>(sim::elapsed/1000);
        else localClockOffset=requested-std::time(nullptr);
    }
};
struct M5Device {
    M5Canvas Display;
    SimTouch Touch;
    SimButton BtnA,BtnB,BtnC;
    SimSpeaker Speaker;
    SimRtc Rtc;
    struct Config { int serial_baudrate=115200; };
    int touchHeight=32, bottomPressed=-1;
    Config config() { return {}; }
    void begin(Config) { Display.createSprite(320,240); }
    void setTouchButtonHeight(int h) { touchHeight=h; }
    void update();
};
inline M5Device M5;
struct SerialDevice {
    std::deque<unsigned char> input;
    int available() const { return static_cast<int>(input.size()); }
    int read() { if(input.empty()) return -1; int ch=input.front();input.pop_front();return ch; }
    void println(const char* s) { sim::log(s); }
    void printf(const char* fmt,...) {
        char b[512]; va_list a; va_start(a,fmt); vsnprintf(b,sizeof(b),fmt,a); va_end(a); sim::log(b);
    }
};
inline SerialDevice Serial;
