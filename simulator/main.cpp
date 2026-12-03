#include "M5Unified.h"
#include <gdiplus.h>
#include <iostream>
#include <sstream>
#include <windowsx.h>

// This IS the firmware's setup()/loop(), not a second implementation of the game.
#include "../Pig_Ting.ino"
static_assert(sizeof(unsigned long)==4 && sizeof(int)==4,
              "Simulator requires Windows 32-bit integer layout");

namespace host {
constexpr int screenX=20, screenY=62, scale=2;
int speed=1;
bool paused=false, restart=false;
bool demoMode=false;
std::filesystem::path executable, root;
ULONG_PTR gdiplus=0;
HFONT font=nullptr;
std::string notice="Ready";
uint64_t lastWallTime=0, pendingMs=0;
void require(bool condition,const char* message);

void screenshot(const std::filesystem::path& path);
// Only record the first complete walkthrough, not later negative tests/replays.
bool careClipActive=false,wakeClipActive=false,pastryClipActive=false;
void tick(uint32_t ms=16) {
    static bool record=sim::headless && std::getenv("PIG_TING_RECORD_CARE")!=nullptr;
    static uint64_t nextCapture=0;
    static unsigned captured[4]={};
    static const char* dirs[]={"market-frames","bath-frames","wake-frames","pastry-frames"};
    sim::elapsed+=ms;
    bool previousRendering=sim::rendering;
    bool capture=wakeClipActive || pastryClipActive || careClipActive;
    if(record && capture) sim::rendering=true;
    loop();
    if(record && capture && (wakeClipActive || currentState==STATE_FEED || currentState==STATE_BATH) && sim::elapsed>=nextCapture) {
        int scene=wakeClipActive ? 2 : pastryClipActive ? 3 : currentState==STATE_FEED ? 0 : 1;
        char frame[24];
        snprintf(frame,sizeof(frame),"%05u.png",captured[scene]++);
        screenshot(sim::dataRoot/dirs[scene]/frame);
        nextCapture=sim::elapsed+110;
    }
    sim::rendering=previousRendering;
}
void advance(uint32_t ms) {
    bool wasRendering=sim::rendering;
    sim::rendering=false;
    while(ms>0) { uint32_t n=std::min(ms,16u); tick(n); ms-=n; }
    sim::rendering=wasRendering;
}
void click(int x,int y) {
    sim::input(sim::Input::Down,x,y); tick();
    sim::input(sim::Input::Up,x,y); tick();
    advance(120);
}
void key(int n) { sim::input(sim::Input::Key,n); tick(); advance(120); }
void refresh() {
    // Do not set needRedraw here: the sketch also uses it to initialise games.
    lastDrawTime=millis()-1000;
    tick();
}
void saveImage(HDC source,int width,int height,const std::filesystem::path& path) {
    std::filesystem::create_directories(path.parent_path());
    HBITMAP bitmap=CreateCompatibleBitmap(source,width,height);
    HDC d=CreateCompatibleDC(source); auto old=SelectObject(d,bitmap);
    BitBlt(d,0,0,width,height,source,0,0,SRCCOPY);
    SelectObject(d,old); DeleteDC(d);
    {
        Gdiplus::Bitmap image(bitmap,nullptr);
        CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        if(image.Save(path.c_str(),&png,nullptr)!=Gdiplus::Ok) {
            DeleteObject(bitmap); throw std::runtime_error("Screenshot failed");
        }
    }
    DeleteObject(bitmap);
}
void screenshot(const std::filesystem::path& path) { saveImage(M5.Display.dc(),320,240,path); }

std::vector<uint32_t> framebuffer() {
    // Read the actual top-down display DIB after flushing queued GDI drawing.
    GdiFlush();
    DIBSECTION section{};
    auto bitmap=GetCurrentObject(M5.Display.dc(),OBJ_BITMAP);
    if(GetObjectW(bitmap,sizeof(section),&section)!=static_cast<int>(sizeof(section)) ||
       !section.dsBm.bmBits || section.dsBm.bmWidth!=320 || section.dsBm.bmHeight!=240 ||
       section.dsBm.bmBitsPixel!=32)
        throw std::runtime_error("Unexpected simulator framebuffer layout");
    auto pixels=static_cast<const uint32_t*>(section.dsBm.bmBits);
    std::vector<uint32_t> result(pixels,pixels+320*240);
    for(auto& pixel:result) pixel&=0x00FFFFFF; // GDI's reserved alpha byte is not displayed.
    return result;
}

void runTestProcess(const wchar_t* mode,const char* message,DWORD timeout=10000) {
    // Use an inherited UTF-16 environment variable, avoiding command-line path encoding issues.
    SetEnvironmentVariableW(L"PIG_TING_TEST_SAVE",sim::dataRoot.c_str());
    std::wstring cmd=L"\""+executable.wstring()+L"\" "+mode;
    STARTUPINFOW si{}; si.cb=sizeof(si); PROCESS_INFORMATION pi{};
    BOOL started=CreateProcessW(nullptr,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi);
    SetEnvironmentVariableW(L"PIG_TING_TEST_SAVE",nullptr);
    if(!started) throw std::runtime_error("Unable to start persistence test process");
    DWORD wait=WaitForSingleObject(pi.hProcess,timeout), code=1;
    if(wait==WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess,&code);
    else TerminateProcess(pi.hProcess,1); // Only this owned, timed-out test child.
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    require(wait==WAIT_OBJECT_0 && code==0,message);
}
void verifySaveInNewProcess() {
    runTestProcess(L"--verify-save","fresh executable process restores saved study, target and mute");
}
void label(HDC dc,int x,int y,const std::string& text,COLORREF color=RGB(218,226,237)) {
    SetTextColor(dc,color); auto w=sim::wide(text.c_str()); TextOutW(dc,x,y,w.c_str(),static_cast<int>(w.size()));
}
void drawWindow(HWND window,HDC target) {
    RECT area; GetClientRect(window,&area);
    HDC d=CreateCompatibleDC(target); HBITMAP bitmap=CreateCompatibleBitmap(target,area.right,area.bottom);
    auto old=SelectObject(d,bitmap); auto brush=CreateSolidBrush(RGB(19,25,35));
    FillRect(d,&area,brush); DeleteObject(brush); SetBkMode(d,TRANSPARENT); SelectObject(d,font);
    label(d,20,20,"小猪婷 v" PIG_TING_VERSION "  /  桌面开发仿真器",RGB(255,173,198));
    label(d,690,20,"直接运行 Pig_Ting.ino",RGB(135,222,203));
    SetStretchBltMode(d,COLORONCOLOR);
    StretchBlt(d,screenX,screenY,640,480,M5.Display.dc(),0,0,320,240,SRCCOPY);
    label(d,20,604,"鼠标点击 / 拖动屏幕 · A / B / C = 屏幕外实体按键");
    label(d,20,632,"F5 重启  ·  F6 快进 1 分钟  ·  F9 保存屏幕截图");
    label(d,20,660,"空格暂停仿真  ·  M 静音  ·  1 / 2 / 3 = 1x / 10x / 60x");
    label(d,690,62,std::string("页面：")+stateName(currentState));
    label(d,690,88,"仿真速度："+std::to_string(speed)+"x"+(paused ? "  [暂停]" : ""));
    label(d,690,114,"累计学习："+std::to_string(study.totalSeconds)+" 秒");
    label(d,690,140,"本次学习："+std::to_string(studySessionSeconds)+" 秒");
    label(d,690,166,"目标："+std::to_string(studyTargetMinutes)+" 分钟");
    label(d,690,192,std::string("计时：")+(studyRunning ? "进行中" : "未开始 / 暂停"));
    label(d,690,218,std::string("声音：")+(muted ? "静音" : "开启"));
    label(d,690,244,"等级："+std::to_string(pet.level)+"  精力："+std::to_string(pet.energy));
    label(d,690,270,"虚拟时间："+std::to_string(sim::elapsed/1000)+" 秒");
    label(d,690,444,"最近事件 / 音效（Hz / ms）",RGB(135,222,203));
    int y=472;
    for(const auto& entry:sim::logs) { label(d,690,y,entry); y+=19; }
    label(d,20,696,notice,RGB(151,162,182));
    BitBlt(target,0,0,area.right,area.bottom,d,0,0,SRCCOPY);
    SelectObject(d,old); DeleteObject(bitmap); DeleteDC(d);
}
void paint(HWND window) {
    PAINTSTRUCT ps; HDC target=BeginPaint(window,&ps);
    drawWindow(window,target); EndPaint(window,&ps);
}
void command(int id) {
    if(id>=100 && id<=102) { sim::input(sim::Input::Key,id-100); return; }
    if(id==110) speed=1;
    if(id==111) speed=10;
    if(id==112) speed=60;
    if(id>=110 && id<=112) {
        sim::audioEnabled=speed==1; if(speed!=1) M5.Speaker.stop();
        lastWallTime=GetTickCount64(); pendingMs=0;
    }
    if(id==113) {
        paused=!paused; lastWallTime=GetTickCount64(); pendingMs=0;
        if(paused) M5.Speaker.stop();
    }
    if(id==114) {
        bool audio=sim::audioEnabled;
        M5.Speaker.stop(); sim::audioEnabled=false; advance(60000); refresh(); sim::audioEnabled=audio;
        lastWallTime=GetTickCount64();
        notice="已快进 1 分钟（逐帧执行，快进期间不播放声音）";
    }
    if(id==115) setMuted(!muted);
    if(id==116) { restart=true; PostMessageW(sim::window,WM_CLOSE,0,0); }
    if(id==117) {
        auto name=L"screen-"+std::to_wstring(GetTickCount64())+L".png";
        screenshot(root/L"screenshots"/name); notice="截图已保存至 simulator/screenshots";
    }
    if(sim::window) InvalidateRect(sim::window,nullptr,FALSE);
}
LRESULT CALLBACK windowProc(HWND w,UINT message,WPARAM wp,LPARAM lp) {
    try {
        switch(message) {
        case WM_PAINT: paint(w); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_TIMER: {
            uint64_t now=GetTickCount64();
            uint64_t delta=std::min<uint64_t>(now-lastWallTime,250);
            lastWallTime=now;
            if(!paused) {
                // Run fixed 16 ms frames; acceleration never skips game logic.
                pendingMs+=delta*speed;
                while(pendingMs>=16) { sim::rendering=(pendingMs<32); tick(); pendingMs-=16; }
                sim::rendering=true;
                // Static pages may have rendered only on a suppressed frame.
                if(speed>1) {
                    if(currentState==STATE_IDLE) drawIdleScreen();
                    else if(currentState==STATE_STUDY) drawStudyScreen();
                    else if(currentState==STATE_STATUS) drawStatusScreen();
                    else if(currentState==STATE_QUESTS) drawQuestsScreen();
                    else if(currentState==STATE_ACHIEVEMENTS) drawAchievementsScreen();
                    else if(currentState==STATE_SLEEP) drawSleepScreen();
                    else if(currentState==STATE_WARDROBE) drawWardrobeScreen();
                    else if(currentState==STATE_PROFILE) drawProfileScreen();
                    else if(currentState==STATE_ROOMS || currentState==STATE_HOME_TOOLS) drawHomePicker();
                }
            }
            InvalidateRect(w,nullptr,FALSE); return 0;
        }
        case WM_COMMAND: command(LOWORD(wp)); SetFocus(w); return 0;
        case WM_KEYDOWN:
            if(lp&(1L<<30)) return 0;
            if(wp>='A' && wp<='C') command(100+wp-'A');
            else if(wp=='1') command(110);
            else if(wp=='2') command(111);
            else if(wp=='3') command(112);
            else if(wp==VK_SPACE) command(113);
            else if(wp==VK_F6) command(114);
            else if(wp=='M') command(115);
            else if(wp==VK_F5) command(116);
            else if(wp==VK_F9) command(117);
            return 0;
        case WM_LBUTTONDOWN: {
            int x=(GET_X_LPARAM(lp)-screenX), y=(GET_Y_LPARAM(lp)-screenY);
            if(x>=0 && x<640 && y>=0 && y<480) {
                SetCapture(w); sim::input(sim::Input::Down,x/scale,y/scale);
            }
            return 0;
        }
        case WM_MOUSEMOVE:
        case WM_LBUTTONUP:
            if(GetCapture()==w) {
                int x=constrain((GET_X_LPARAM(lp)-screenX)/scale,0,319);
                int y=constrain((GET_Y_LPARAM(lp)-screenY)/scale,0,239);
                auto kind=message==WM_LBUTTONUP ? sim::Input::Up : sim::Input::Move;
                // Coalesce drag moves so a fast mouse cannot delay release.
                if(kind==sim::Input::Move && !sim::inputs.empty() && sim::inputs.back().kind==kind)
                    sim::inputs.back()={kind,x,y};
                else sim::input(kind,x,y);
                if(message==WM_LBUTTONUP) ReleaseCapture();
            }
            return 0;
        case WM_KILLFOCUS:
            if(M5.Touch.detail.down) sim::input(sim::Input::Up,M5.Touch.detail.x,M5.Touch.detail.y);
            ReleaseCapture(); return 0;
        case WM_CLOSE:
            if(!restart) { updateStudyClock(); saveGame(); saveStudy(); saveQuests(); saveAchievements(); }
            M5.Speaker.stop(); DestroyWindow(w); return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
        }
    } catch(const std::exception& e) {
        KillTimer(w,1); MessageBoxA(w,e.what(),"Simulator error",MB_ICONERROR);
        DestroyWindow(w); return 0;
    }
    return DefWindowProcW(w,message,wp,lp);
}
void button(HWND parent,const wchar_t* text,int id,int x,int y,int width) {
    HWND b=CreateWindowW(L"BUTTON",text,WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,
                        x,y,width,34,parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),nullptr,nullptr);
    SendMessageW(b,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
}
void runWindow(bool smoke=false) {
    SetProcessDPIAware();
    font=CreateFontW(-17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                     OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei");
    WNDCLASSW wc{}; wc.lpfnWndProc=windowProc; wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpszClassName=L"PigTingDesktopSimulator"; wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    RegisterClassW(&wc);
    RECT r{0,0,1020,728}; DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    AdjustWindowRect(&r,style,FALSE);
    sim::window=CreateWindowW(wc.lpszClassName,L"小猪婷 · INO 桌面仿真",style,
        CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,wc.hInstance,nullptr);
    if(!sim::window) throw std::runtime_error("Unable to create simulator window");
    button(sim::window,L"A · 生活手册",100,20,554,202);
    button(sim::window,L"B · 游乐园",101,239,554,202);
    button(sim::window,L"C · 切换房间",102,458,554,202);
    button(sim::window,L"1x",110,690,308,90); button(sim::window,L"10x",111,790,308,90);
    button(sim::window,L"60x",112,890,308,90);
    button(sim::window,L"暂停 / 继续",113,690,352,140); button(sim::window,L"快进 1 分钟",114,840,352,140);
    button(sim::window,L"静音 / 恢复",115,690,396,140); button(sim::window,L"保存截图",117,840,396,140);
    if(smoke) {
        switchTo(STATE_IDLE); advance(200); refresh();
        auto keyboard=[&](WPARAM key) {
            SendMessageW(sim::window,WM_KEYDOWN,key,0); tick(); advance(120);
        };
        auto pointer=[&](int screenPixelX,int screenPixelY) {
            int x=screenX+screenPixelX*scale,y=screenY+screenPixelY*scale;
            SendMessageW(sim::window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y)); tick();
            SendMessageW(sim::window,WM_LBUTTONUP,0,MAKELPARAM(x,y)); tick(); advance(120);
        };
        auto captureDesktop=[&](const wchar_t* name) {
            refresh();
            HDC dc=GetDC(nullptr); HDC buffer=CreateCompatibleDC(dc);
            HBITMAP bitmap=CreateCompatibleBitmap(dc,1020,728); auto old=SelectObject(buffer,bitmap);
            drawWindow(sim::window,buffer);
            EnumChildWindows(sim::window,[](HWND child,LPARAM context)->BOOL {
                HDC dc=reinterpret_cast<HDC>(context);
                RECT r; GetWindowRect(child,&r);
                MapWindowPoints(HWND_DESKTOP,GetParent(child),reinterpret_cast<POINT*>(&r),2);
                int saved=SaveDC(dc); SetViewportOrgEx(dc,r.left,r.top,nullptr);
                SendMessageW(child,WM_PRINT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT|PRF_ERASEBKGND);
                RestoreDC(dc,saved); return TRUE;
            },reinterpret_cast<LPARAM>(buffer));
            saveImage(buffer,1020,728,root/L"screenshots"/name);
            SelectObject(buffer,old); DeleteObject(bitmap); DeleteDC(buffer); ReleaseDC(nullptr,dc);
        };
        const auto beforeFooterPets=pet.totalPets;
        for(int y:{191,208,221,239}) for(int x:{0,53,106,107,160,213,214,267,319}) pointer(x,y);
        require(currentState==STATE_IDLE && M5.touchHeight==0 && pet.totalPets==beforeFooterPets,
                "Windows display clicks on removed controls and footer hints never become hardware buttons");
        captureDesktop(L"test-desktop-home.png");
        keyboard('A');
        require(currentState==STATE_HOME_TOOLS,"Windows A opens the life handbook through the hardware input");
        keyboard('B');require(currentState==STATE_IDLE,"Windows B returns from the life handbook");
        keyboard('C');require(currentState==STATE_ROOMS,"Windows C opens the room picker");
        keyboard('B');require(currentState==STATE_IDLE,"Windows B returns from the room picker");
        SendMessageW(sim::window,WM_COMMAND,101,0); tick(); advance(120);
        require(currentState==STATE_PLAY,"Windows native B control opens the unlocked arcade");
        keyboard('B');require(currentState==STATE_IDLE,"Windows B leaves the arcade selector");
        SendMessageW(sim::window,WM_COMMAND,100,0); tick(); advance(120);
        require(currentState==STATE_HOME_TOOLS,"Windows screen-external A control opens the life handbook");
        pointer(160,239);
        require(currentState==STATE_IDLE && M5.touchHeight==0,"Windows pointer retains the subpage bottom B and restores home mapping");
        SendMessageW(sim::window,WM_COMMAND,102,0); tick(); advance(120);
        require(currentState==STATE_ROOMS,"Windows screen-external C control opens the room picker");
        pointer(240,75);
        require(currentState==STATE_STUDY,"Windows pointer coordinates enter the study through its room card");
        SendMessageW(sim::window,WM_COMMAND,111,0);
        require(speed==10 && !sim::audioEnabled,"desktop speed controls set time acceleration and suppress fast audio");
        for(int homeButton:{0,2}) {
            switchTo(STATE_IDLE);advance(200);
            M5.Display.fillScreen(MAGENTA);
            const auto beforeMenu=sim::frames;
            SendMessageW(sim::window,WM_COMMAND,100+homeButton,0);
            lastWallTime=GetTickCount64()-32;pendingMs=0;
            SendMessageW(sim::window,WM_TIMER,1,0);
            require(currentState==(homeButton==0?STATE_HOME_TOOLS:STATE_ROOMS) &&
                    sim::frames>beforeMenu && GetPixel(M5.Display.dc(),0,239)!=sim::rgb(MAGENTA),
                    "10x Windows timer presents a new menu even when its transition was on a suppressed frame");
        }
        SendMessageW(sim::window,WM_COMMAND,110,0);
        pointer(160,191);keyboard('C');pointer(240,75);
        require(currentState==STATE_STUDY,"accelerated menu smoke leaves the desktop screenshot in the study");
        bool previousMute=muted;
        SendMessageW(sim::window,WM_KEYDOWN,'M',0);
        require(muted!=previousMute,"desktop M key switches persisted sketch mute mode");
        captureDesktop(L"test-desktop.png");
        DestroyWindow(sim::window); sim::window=nullptr; DeleteObject(font); return;
    }
    ShowWindow(sim::window,SW_SHOW); lastWallTime=GetTickCount64(); SetTimer(sim::window,1,16,nullptr);
    MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    DeleteObject(font);
    if(restart) {
        std::wstring cmd=L"\""+executable.wstring()+L"\""+(demoMode ? L" --demo" : L"");
        STARTUPINFOW si{}; si.cb=sizeof(si); PROCESS_INFORMATION pi{};
        if(CreateProcessW(nullptr,cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)) {
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        } else throw std::runtime_error("Restart failed; launch the simulator again");
    }
}

int selfTest();
int coinTest(const std::string& checkpoint);
void setTestClock(int day=28);
} // namespace host

int main(int argc,char** argv) {
    try {
        wchar_t exe[32768]; GetModuleFileNameW(nullptr,exe,32768);
        host::executable=exe; host::root=host::executable.parent_path().parent_path();
        sim::dataRoot=host::root/L"data";
        Gdiplus::GdiplusStartupInput input;
        if(Gdiplus::GdiplusStartup(&host::gdiplus,&input,nullptr)!=Gdiplus::Ok)
            throw std::runtime_error("GDI+ startup failed");
        bool test=argc>1 && std::string(argv[1])=="--self-test";
        bool verify=argc>1 && std::string(argv[1])=="--verify-save";
        bool coins=argc>1 && std::string(argv[1])=="--coin-test";
        bool verifyCoins=argc>1 && std::string(argv[1])=="--verify-coins";
        host::demoMode=argc>1 && std::string(argv[1])=="--demo";
        if(argc>1 && !test && !verify && !coins && !verifyCoins && !host::demoMode) throw std::runtime_error("Usage: PigTingSimulator.exe [--self-test|--demo]");
        int result=0;
        if(verify || coins || verifyCoins) {
            sim::headless=true;
            wchar_t testPath[32768];
            DWORD n=GetEnvironmentVariableW(L"PIG_TING_TEST_SAVE",testPath,32768);
            if(n==0 || n>=32768) throw std::runtime_error("Internal test save path missing");
            sim::dataRoot=testPath;
            if(coins || verifyCoins) {
                result=host::coinTest(verifyCoins && argc>2 ? argv[2] : "");
                Gdiplus::GdiplusShutdown(host::gdiplus);
                return result;
            }
            host::setTestClock();
            setup();
            host::require(study.totalSeconds==300 && study.completedSessions==1 &&
                          studyTargetMinutes==5 && muted && !studyRunning,
                          "setup loads durable data and does not resume abandoned session");
            host::require(equippedCostumes[0]==prefs.getUShort("wear_head",0) &&
                          equippedCostumes[1]==prefs.getUShort("wear_outfit",0) &&
                          equippedCostumes[2]==prefs.getUShort("wear_chain",0),
                          "fresh process restores all three equipped stable IDs");
            host::require(homeScene==homeSceneIdAt(1),"fresh process restores selected scenery independently of outfits");
            host::require(read2048Best()==65540,"a fresh process sees the live 2048 record from an unfinished round");
            host::require(snackStock[PASTRY_MILK]==SNACK_GOODS[PASTRY_MILK].pack,
                          "fresh process finds the milk bought at the main market without opening a recipe");
            host::require(coinBalance()==120 && studyCoinsForDay(20261128)==100,
                          "fresh process restores 100 starter plus 100 study coins minus four 20-coin packs");
            const auto bootSounds=M5.Speaker.calls;
            host::advance(BOOT_ANIMATION_MS+32);
            host::require(!bootAnimationActive && M5.Speaker.calls==bootSounds,
                          "saved mute remains silent through opening and welcome");
        }
        else if(test) result=host::selfTest();
        else {
            FreeConsole();
            if(host::demoMode) sim::dataRoot=host::root/L"build"/(L"demo-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
            setup(); host::tick();
            if(host::demoMode) {
                // Isolated example data unlocks leisure while the demo starts in the living room.
                host::advance(BOOT_ANIMATION_MS+200);
                study.totalSeconds=900; study.todaySeconds=120;
                host::refresh();
                host::notice="演示存档 · 实体 A 生活手册 / B 游乐园 / C 切换房间；点小猪可抚摸。";
            }
            host::runWindow();
        }
        Gdiplus::GdiplusShutdown(host::gdiplus);
        return result;
    } catch(const std::exception& e) {
        std::cerr<<"ERROR: "<<e.what()<<"\n";
        if(!sim::headless) MessageBoxA(nullptr,e.what(),"Pig Ting Simulator",MB_ICONERROR);
        return 1;
    }
}

namespace host {
void require(bool condition,const char* message) {
    if(!condition) throw std::runtime_error(std::string("TEST FAILED: ")+message);
    std::cout<<"PASS "<<message<<"\n";
}
#include "coin_test.inc"
int selfTest() {
    sim::headless=true;
    sim::dataRoot=root/L"build"/(L"test-data-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    const auto walkthroughSave=sim::dataRoot;
    sim::dataRoot/=L"coin-scenarios";
    runTestProcess(L"--coin-test","isolated study and grocery coin scenarios pass",30000);
    sim::dataRoot=walkthroughSave;
    setTestClock(); // Daily coin assertions must not depend on the PC's launch time.
    setup();
    require(coinBalance()==100,"the full walkthrough begins with the unchanged 100-coin starter wallet");
    require(bootAnimationActive,"startup begins the opening animation after loading saves");
    const PetState beforeOpening=pet;
    const auto bootSounds=M5.Speaker.calls;
    advance(BOOT_ANIMATION_MS-1);
    require(bootAnimationActive && M5.Speaker.calls==bootSounds,
            "opening stays active for its duration without new audio");
    require(memcmp(&pet,&beforeOpening,sizeof(pet))==0 && study.totalSeconds==0,
            "opening does not change pet growth, attributes or learning time");
    tick(1);
    require(!bootAnimationActive && currentState==STATE_IDLE && isSpeechVisible(),
            "opening ends at 2700 ms and starts the home welcome");

    HDC bootGallery=CreateCompatibleDC(M5.Display.dc());
    HBITMAP bootBitmap=CreateCompatibleBitmap(M5.Display.dc(),640,480);
    auto bootOld=SelectObject(bootGallery,bootBitmap);
    const uint32_t previewTimes[]={0,360,1080,2400};
    for(int frame=0;frame<4;++frame) {
        drawBootAnimation(previewTimes[frame]);
        BitBlt(bootGallery,(frame%2)*320,(frame/2)*240,320,240,M5.Display.dc(),0,0,SRCCOPY);
    }
    saveImage(bootGallery,640,480,root/L"screenshots"/L"test-opening.png");
    SelectObject(bootGallery,bootOld); DeleteObject(bootBitmap); DeleteDC(bootGallery);

    startBootAnimation();
    sim::input(sim::Input::Down,HOME_PIG_X,HOME_PIG_Y); tick();
    require(!bootAnimationActive && ignoreTouchUntilRelease,"touch skips opening and guards the held gesture");
    advance(350);
    sim::input(sim::Input::Up,HOME_PIG_X,HOME_PIG_Y); tick();
    require(pet.totalPets==beforeOpening.totalPets && currentState==STATE_IDLE,
            "skip gesture cannot also pet the pig or open a page");
    for(int button=0;button<3;++button) {
        startBootAnimation(); key(button);
        require(!bootAnimationActive && currentState==STATE_IDLE,
                "A/B/C skips opening without triggering a shortcut");
    }
    tick(); advance(1000); refresh();
    require(std::string(PIG_TING_VERSION)=="1.0","application identifies the v1.0 release baseline");
    require(currentState==STATE_IDLE && pet.level==1,"fresh boot executes sketch setup and loop");
    require(sim::frames>0,"sketch presents real drawing calls to framebuffer");

    // All walkthroughs enter through hardware A/C, then touch row-major menu cards.
    auto openTool=[&](int card,GameState expected) {
        require(currentState==STATE_IDLE,"life handbook navigation starts in the living room");
        key(0);require(currentState==STATE_HOME_TOOLS,"hardware A opens the life handbook");
        click(card%2?240:80,card/2?130:75);
        require(currentState==expected,"life handbook card opens its advertised page");
    };
    auto openRoom=[&](int card,GameState expected) {
        require(currentState==STATE_IDLE,"room navigation starts in the living room");
        key(2);require(currentState==STATE_ROOMS,"hardware C opens the room picker");
        click(card%2?240:80,card/2?130:75);
        require(currentState==expected,"room card enters its advertised room");
    };

    require(M5.touchHeight==0,"fresh home keeps all 240 display rows outside hardware A/B/C mapping");
    // Exercise the adapter itself for every visible pixel in its former 32px
    // hardware-key strip, then exercise representative taps through setup/loop.
    bool displayMappedToKey=false;
    for(int y=208;y<240;++y) for(int x=0;x<320;++x) {
        sim::input(sim::Input::Down,x,y);M5.update();
        displayMappedToKey|=M5.bottomPressed!=-1;
        sim::input(sim::Input::Up,x,y);M5.update();
        displayMappedToKey|=M5.BtnA.wasClicked() || M5.BtnB.wasClicked() || M5.BtnC.wasClicked();
    }
    tick();
    require(!displayMappedToKey && !M5.Touch.getCount(),
            "no pixel in home display rows 208 through 239 synthesizes a hardware button");

    // The RTC appliance and the former bath shortcut are decoration, not links.
    {
        auto savedRtc=M5.Rtc; auto savedMs=sim::elapsed;
        std::tm wall{};wall.tm_year=126;wall.tm_mon=10;wall.tm_mday=27;
        wall.tm_hour=10;wall.tm_min=59;wall.tm_sec=59;
        M5.Rtc.setDateTime(&wall);clockReadOnce=false;
        auto refreshClock=[](){drawHomeClock();canvas.pushSprite(0,0);};
        auto lit=[](int x,int y){return GetPixel(M5.Display.dc(),x,y)==sim::rgb(0xCFF4);};
        refreshClock();require(!lit(61,68),"10:59 draws the minute tens digit five");
        sim::elapsed+=1000;refreshClock();
        require(clockSecondOfDay==11*3600 && lit(61,68),"cached RTC refresh rolls the display forward to 11:00");
        M5.Rtc.voltageLow=true;sim::elapsed+=1000;refreshClock();
        require(clockDate==0 && !lit(61,68) && lit(54,73),"invalid RTC displays dashes, not midnight");
        M5.Rtc=savedRtc;sim::elapsed=savedMs;refreshCalendarClock(true);
    }
    int untouchedPets=pet.totalPets,untouchedInteractions=pet.totalInteracts;
    const int clockPoints[][2]={{6,56},{87,56},{6,108},{87,108},{47,82},{28,61},{28,93},{28,125}};
    for(const auto& point:clockPoints) click(point[0],point[1]);
    sim::input(sim::Input::Down,47,82);tick();advance(800);
    sim::input(sim::Input::Up,47,82);tick();advance(120);
    click(272,158);
    require(currentState==STATE_IDLE && pet.totalPets==untouchedPets && pet.totalInteracts==untouchedInteractions,
            "RTC corners, digits, old shortcuts and cleanliness bar never navigate or pet the pig");

    for(int y:{191,208,221,239}) for(int x:{0,53,106,107,160,213,214,267,319}) click(x,y);
    sim::input(sim::Input::Down,53,221);tick();advance(600);
    sim::input(sim::Input::Move,267,239);tick();advance(600);
    sim::input(sim::Input::Up,267,239);tick();advance(120);
    require(currentState==STATE_IDLE && pet.totalPets==untouchedPets && pet.totalInteracts==untouchedInteractions,
            "removed home buttons and Chinese footer hints ignore taps, holds and drags");

    // Only physical home B opens the arcade, with the exact five-minute lock.
    key(1);
    require(currentState==STATE_IDLE && study.totalSeconds==0,"physical B stays home before the arcade unlock");
    study.totalSeconds=299;key(1);
    require(currentState==STATE_IDLE,"physical B remains locked at 4 minutes 59 seconds");
    study.totalSeconds=300;
    click(160,191);click(160,221);click(160,239);
    require(currentState==STATE_IDLE,"unlocked arcade still cannot open through home display taps");
    key(1);require(currentState==STATE_PLAY && arcadeMode==ARCADE_MENU,"physical B opens the arcade at exactly five minutes");
    click(160,191);require(currentState==STATE_IDLE,"arcade selector returns to the living room");
    key(1);require(currentState==STATE_PLAY && arcadeMode==ARCADE_MENU,"physical B reopens the unlocked arcade");
    key(1);require(currentState==STATE_IDLE,"physical B returns from the arcade selector");

    // Core2 bezel electrodes begin just below the LCD at raw y=240, not y=208.
    const GameState bezelPages[]={STATE_HOME_TOOLS,STATE_PLAY,STATE_ROOMS};
    for(int n=0;n<3;++n) {
        sim::input(sim::Input::Down,53+107*n,240);tick();
        require(currentState==STATE_IDLE && M5.bottomPressed==n,"raw y=240 starts a bezel-key gesture below the home display");
        sim::input(sim::Input::Up,53+107*n,240);tick();advance(120);
        require(currentState==bezelPages[n] && M5.touchHeight==32,"a released bezel key opens its page and restores subpage mapping");
        click(160,239);
        require(currentState==STATE_IDLE && M5.touchHeight==0,"subpage bottom B returns home and disables the display key strip again");
    }
    study.totalSeconds=0;

    key(0);require(currentState==STATE_HOME_TOOLS,"physical A opens the life handbook without a display hotspot");
    click(160,191);require(currentState==STATE_IDLE,"life handbook screen B returns to the living room");
    key(2);require(currentState==STATE_ROOMS,"physical C opens the room picker without a display hotspot");
    refresh();screenshot(root/L"screenshots"/L"test-room-picker.png");
    click(160,191);require(currentState==STATE_IDLE,"room picker screen B returns to the living room");

    // A display touch held while hardware A/C opens a menu cannot select a card.
    for(int homeButton:{0,2}) {
        GameState menu=homeButton==0?STATE_HOME_TOOLS:STATE_ROOMS;
        sim::input(sim::Input::Down,homeButton==0?53:267,221);tick();
        sim::input(sim::Input::Key,homeButton);tick();
        advance(350);sim::input(sim::Input::Move,80,75);tick();advance(350);
        require(currentState==menu,"holding and dragging a home touch cannot penetrate a hardware-opened menu");
        sim::input(sim::Input::Up,80,75);tick();advance(120);
        click(160,104); // The gap between cards overlays the home pig, but is not a card.
        require(currentState==menu && pet.totalPets==untouchedPets && pet.totalInteracts==untouchedInteractions,
                "menu gaps neither activate a card nor pet the living-room pig underneath");
        click(160,191);require(currentState==STATE_IDLE,"menu back returns home after the guarded gesture");
    }

    // The fourth handbook card retains its independent fifteen-minute lock.
    key(0);click(240,130);
    require(currentState==STATE_HOME_TOOLS && study.totalSeconds==0,"daily tasks remain locked for a new pet");
    study.totalSeconds=899;click(240,130);
    require(currentState==STATE_HOME_TOOLS,"daily tasks stay locked at 14 minutes 59 seconds");
    study.totalSeconds=900;click(240,130);
    require(currentState==STATE_QUESTS,"daily tasks open at exactly fifteen minutes");
    click(160,191);require(currentState==STATE_IDLE,"daily tasks return to the living room");
    study.totalSeconds=0;
    require(std::string(PROFILE_BIRTHDAY)=="4月16日" && std::string(PROFILE_FAVORITE)=="花生和小蛋糕",
            "profile contains the requested birthday and favorite foods");
    bool hasFavoriteLine=false;
    for(const auto& line:CUSTOM_LINES)
        if(line.stage==0 && std::string(line.text)=="最喜欢可爱生了！") hasFavoriteLine=true;
    require(hasFavoriteLine,"new favorite dialogue is available without study unlocks");
    int petsBefore=pet.totalPets;
    click(HOME_PIG_X+52,HOME_PIG_Y);
    require(pet.totalPets==petsBefore+1,"petting follows the shifted home sprite");
    refresh();
    auto cheek=[](){return GetPixel(M5.Display.dc(),HOME_PIG_X-23,HOME_PIG_Y-7)==sim::rgb(0xFB4E);};
    require(cheek(),"actual petting input draws the contented face");
    screenshot(root/L"screenshots"/L"test-petted.png");
    advance(1550);refresh();
    require(!cheek(),"petting expression expires without another touch");
    say("最喜欢可爱生了！",4200); refresh();
    require(isSpeechVisible(),"active speech overlays the home status card");
    require(GetPixel(M5.Display.dc(),217,100)==sim::rgb(0x18C5),
            "lower status card remains visible while speech is shown");
    screenshot(root/L"screenshots"/L"test-home.png");
    auto previousToday=study.todaySeconds;
    study.todaySeconds=25*60;
    speechUntil=millis(); refresh();
    require(!isSpeechVisible(),"expired speech returns to the home status card");
    require(GetPixel(M5.Display.dc(),217,100)==sim::rgb(0x18C5),
            "quiet home draws the status card background");
    screenshot(root/L"screenshots"/L"test-home-quiet.png");
    std::vector<COLORREF> studyPixels;
    for(int y=99;y<143;++y) for(int x=212;x<314;++x)
        studyPixels.push_back(GetPixel(M5.Display.dc(),x,y));
    say("最喜欢可爱生了！",4200); refresh();
    bool lowerCardUnchanged=true;
    size_t pixelIndex=0;
    for(int y=99;y<143;++y) for(int x=212;x<314;++x)
        if(studyPixels[pixelIndex++]!=GetPixel(M5.Display.dc(),x,y)) lowerCardUnchanged=false;
    require(lowerCardUnchanged,"speech overlay preserves every pixel of today's study section");
    screenshot(root/L"screenshots"/L"test-home.png");
    speechUntil=millis(); refresh();
    auto heartPixels=[]() {
        int count=0;
        for(int y=55;y<75;++y) for(int x=217;x<240;++x)
            if(GetPixel(M5.Display.dc(),x,y)==sim::rgb(0xF9D1)) ++count;
        return count;
    };
    int smallOrLargeHeart=heartPixels();
    advance(600); refresh();
    require(heartPixels()!=smallOrLargeHeart,"quiet heart pulses without blocking the game loop");
    require(std::string(homeMoodCaption())=="开心陪你","status card reflects the current happy mood");
    study.todaySeconds=previousToday;

    // Each home gauge responds to its own live value, without changing the room.
    const auto homePet=pet;
    int PetState::* const homeStats[]={&PetState::hunger,&PetState::happiness,&PetState::energy,&PetState::clean};
    for(int i=0;i<4;++i) {
        pet.*homeStats[i]=0;drawIdleScreen();const auto low=framebuffer();
        pet.*homeStats[i]=100;drawIdleScreen();const auto high=framebuffer();
        int bar=0,glyph=0; bool local=true; int x0=9+78*i;
        for(int y=0;y<240;++y) for(int x=0;x<320;++x) if(low[y*320+x]!=high[y*320+x]) {
            if(x<x0 || x>=x0+66 || y<195 || y>=218) local=false;
            else if(y>=215) ++bar; else ++glyph;
        }
        require(local && bar==66*3 && glyph>0,"home stat updates its own number and full progress bar");
        pet=homePet;
    }
    pet=homePet;
    drawHomeScenery(canvas,homeScene,currentWindowNight());canvas.pushSprite(0,0);
    const auto bareFloor=framebuffer();
    drawIdleScreen();const auto homeWithHints=framebuffer();
    const char* const footerLabels[]={"生活手册","游乐园","切换房间"};
    bool textOnlyFooter=true;int footerInk[3]={};
    for(int y=220;y<240;++y) for(int x=0;x<320;++x) {
        const size_t at=y*320+x;
        if(homeWithHints[at]==bareFloor[at]) continue;
        int label=-1;
        for(int n=0;n<3;++n) {
            int width=canvas.textWidth(footerLabels[n]),left=BTN_X[n]-width/2;
            // The Windows font includes descent beyond its nominal 14px cell.
            if(y>=221 && x>=left-1 && x<=left+width) label=n;
        }
        if(label<0) {
            if(textOnlyFooter) std::cerr<<"Unexpected home footer pixel at "<<x<<","<<y<<"\n";
            textOnlyFooter=false;
        } else ++footerInk[label];
    }
    require(textOnlyFooter && footerInk[0]>0 && footerInk[1]>0 && footerInk[2]>0,
            "home floor reaches the last display row with only three Chinese captions and no button frames");

    require(equippedCostumes[0]==101 && equippedCostumes[1]==201 && equippedCostumes[2]==301,
            "fresh wardrobe equips three free starter items");
    openTool(0,STATE_WARDROBE);
    click(267,191); // Bow -> locked crown.
    require(draftCostumes[0]==102 && equippedCostumes[0]==101,"preview never changes equipped costume");
    click(160,191);
    require(equippedCostumes[0]==101,"locked costume cannot be saved");
    click(287,13); require(currentState==STATE_IDLE && equippedCostumes[0]==101,"back cancels wardrobe preview");
    openTool(0,STATE_WARDROBE); click(53,191); // Bow -> none.
    click(160,191); require(equippedCostumes[0]==0,"unequip is saved");
    loadWardrobe(); require(equippedCostumes[0]==0,"explicit unequip survives preference reload");
    click(267,191); click(160,191); // None -> bow.
    refresh(); drawWardrobeScreen(); screenshot(root/L"screenshots"/L"test-wardrobe.png");
    click(287,13);
    openTool(1,STATE_PROFILE);
    drawProfileScreen();screenshot(root/L"screenshots"/L"test-profile.png");
    click(53,191);require(currentState==STATE_STATUS && isSpeechVisible(),"profile chat opens detailed status with dialogue");
    click(53,191);require(currentState==STATE_STATUS && isSpeechVisible(),"chat can speak again while showing stats");
    int PetState::* const statusFields[]={&PetState::hunger,&PetState::happiness,&PetState::energy,&PetState::clean};
    const int statusNumbers[][2]={{51,94},{51,111},{209,94},{209,111}};
    for(int n=0;n<4;++n) {
        drawStatusScreen();const auto beforeNumbers=framebuffer();
        const int saved=pet.*statusFields[n];pet.*statusFields[n]=saved==13?87:13;
        drawStatusScreen();const auto changedNumbers=framebuffer();
        bool changed=false;
        for(int y=statusNumbers[n][1];y<statusNumbers[n][1]+14;++y)
            for(int x=statusNumbers[n][0];x<statusNumbers[n][0]+28;++x)
                if(beforeNumbers[y*320+x]!=changedNumbers[y*320+x]) changed=true;
        require(changed,"profile chat still draws each of the four live attribute numbers");
        pet.*statusFields[n]=saved;
    }
    refresh();screenshot(root/L"screenshots"/L"test-profile-chat.png");
    click(267,191);require(currentState==STATE_STATUS,"locked achievements keep user in chat");
    auto beforeUnlockCheck=study.totalSeconds;study.totalSeconds=1800;
    click(267,191);require(currentState==STATE_ACHIEVEMENTS,"unlocked achievements can be reached from chat");
    click(160,191);require(currentState==STATE_STATUS,"achievements return to chat");
    study.totalSeconds=beforeUnlockCheck;
    click(160,191);require(currentState==STATE_PROFILE,"chat goes back to profile");
    click(160,191);require(currentState==STATE_IDLE,"profile goes back home");

    require(homeScene==0 && !prefs.isKey("home_scene"),"existing saves default to classic without a migration write");
    #include "home_scene_test.inc"
    homeScene=0;
    canvas.fillScreen(0x2104);canvas.setTextSize(1);canvas.setTextColor(WHITE);
    for(int i=0;i<3;++i) {
        const uint8_t id=uint8_t(70+i*10);const int x=i==2?96:16+i*160,y=i==2?125:12;
        drawSceneSwatch(canvas,x,y,id,currentWindowNight());
        const char* name=homeSceneName(id);canvas.setCursor(x+(128-canvas.textWidth(name))/2,y+81);canvas.print(name);
    }
    canvas.pushSprite(0,0);screenshot(root/L"screenshots"/L"test-new-window-views.png");
    openTool(0,STATE_WARDROBE);click(280,42);click(267,191);
    require(wardrobeSlot==SCENE_TAB && draftScene!=homeScene,"scene preview is independent of saved scene");
    click(287,13);openTool(0,STATE_WARDROBE);click(267,191);click(280,42); // Leave an uncommitted outfit preview.
    require(draftScene==0 && !prefs.isKey("home_scene"),"return discards unconfirmed scenery");
    uint16_t outfitBeforeScene[3];memcpy(outfitBeforeScene,equippedCostumes,sizeof(outfitBeforeScene));
    HDC sceneSheet=CreateCompatibleDC(M5.Display.dc());
    int sceneRows=(HOME_SCENE_COUNT+1)/2;
    HBITMAP sceneBitmap=CreateCompatibleBitmap(M5.Display.dc(),640,sceneRows*240);
    HGDIOBJ oldSceneBitmap=SelectObject(sceneSheet,sceneBitmap);
    speechUntil=millis();drawIdleScreen();BitBlt(sceneSheet,0,0,320,240,M5.Display.dc(),0,0,SRCCOPY);
    for(int scene=1;scene<HOME_SCENE_COUNT;++scene) {
        click(267,191);
        if(scene==1) {refresh();screenshot(root/L"screenshots"/L"test-scene-picker.png");}
        click(160,191);click(287,13);loadWardrobe();speechUntil=millis();drawIdleScreen();
        require(currentState==STATE_IDLE && homeScene==homeSceneIdAt(scene) &&
                !memcmp(outfitBeforeScene,equippedCostumes,sizeof(outfitBeforeScene)),
                "applying a scene survives reload and preserves all equipment");
        screenshot(root/L"screenshots"/("test-home-scene-"+std::to_string(scene)+".png"));
        BitBlt(sceneSheet,(scene%2)*320,(scene/2)*240,320,240,M5.Display.dc(),0,0,SRCCOPY);
        openTool(0,STATE_WARDROBE);click(280,42);
    }
    saveImage(sceneSheet,640,sceneRows*240,root/L"screenshots"/L"test-home-scenes.png");
    SelectObject(sceneSheet,oldSceneBitmap);DeleteObject(sceneBitmap);DeleteDC(sceneSheet);
    click(287,13);prefs.putUShort("home_scene",65535);loadWardrobe();
    require(homeScene==0 && prefs.getUShort("home_scene")==65535,"unknown scene safely falls back to classic without rewriting the saved ID");
    prefs.putUShort("home_scene",20);loadWardrobe();
    require(homeScene==0 && prefs.getUShort("home_scene")==20,"retired florist saves display the classic courtyard without a migration write");
    for(int id:{0,10,30,40,50,60,70,80,90,100})
        require(homeSceneIdAt(homeSceneIndex(id))==id,"old and new selectable scene IDs round trip");
    prefs.putUShort("home_scene",homeSceneIdAt(1));loadWardrobe();

    memset(dialogueUsed,0,sizeof(dialogueUsed)); lastDialogueIndex=-1;
    size_t available=0; for(const auto& line:CUSTOM_LINES) if(line.stage==0) available++;
    std::vector<int> spoken;
    for(size_t i=0;i<available;i++) {
        sayRandom(1000);
        require(std::find(spoken.begin(),spoken.end(),lastDialogueIndex)==spoken.end(),"dialogue pool does not repeat within a round");
        spoken.push_back(lastDialogueIndex);
    }

    openRoom(1,STATE_STUDY);
    refresh();screenshot(root/L"screenshots"/L"test-study-room.png");
    click(267,191);
    require(studyEditingTarget,"touch opens target editor");
    for(int i=0;i<4;++i) click(53,191);
    click(160,191);
    require(studyTargetMinutes==5 && !studyEditingTarget,"target editor saves five minutes");
    refresh(); screenshot(root/L"screenshots"/L"test-study.png");
    click(53,191); advance(60000);
    require(studyRunning && studySessionSeconds>=60 && studySessionSeconds<=61,"real loop advances study timer");
    click(150,219);require(studyCalendarOpen && studyRunning && diary::count==1,"study diary shows a real check-in without pausing");
    refresh();screenshot(root/L"screenshots"/L"test-study-diary.png");click(160,191);
    click(53,191); auto pausedTime=study.totalSeconds; advance(10000);
    require(!studyRunning && study.totalSeconds==pausedTime,"pause excludes elapsed time");
    click(53,191); advance(250000);
    require(!studyRunning && study.completedSessions==1,"target automatically completes exactly one session");
    require(study.totalSeconds==300 && study.longestSession==300,"target credits exactly 300 seconds");
    require(coinBalance()==200 && studyCoinsForDay(20261128)==100,
            "the walkthrough's actual five-minute study target adds 100 coins to its starter wallet");
    require(studyUnlocked(5),"learning unlocks first game");
    if(currentState==STATE_LEVELUP) { advance(3100); click(160,100); }
    require(currentState==STATE_IDLE,"completion or level-up returns to home");

    openTool(0,STATE_WARDROBE); click(267,191); click(267,191); // Newly unlocked beret.
    click(160,191);
    require(equippedCostumes[0]==103,"learning unlocks a costume for equipping");
    click(287,13);

    pet.level=10;pet.exp=0; // Keep level-up celebrations out of deterministic scene tests.
    key(1); require(currentState==STATE_PLAY && arcadeMode==ARCADE_MENU,"B opens game selection");
    refresh(); screenshot(root/L"screenshots"/L"test-arcade.png");
    {
        int l=320,r=-1,t=240,b=-1;
        for(int y=35;y<150;++y) for(int x=9;x<154;++x)
            if(GetPixel(M5.Display.dc(),x,y)==sim::rgb(0x2924)) {
                l=std::min(l,x);r=std::max(r,x);t=std::min(t,y);b=std::max(b,y);
            }
        require(r>=l && l+r==2*81 && t+b==2*92,"2048 logo ink is centered on both card axes");
    }
    click(235,90); require(arcadeMode==ARCADE_PAIRS,"choose pair-matching game");
    advance(1700); setMuted(true); tick();
    require(arcadeMode==ARCADE_PAIRS,"mute does not reset new game");
    uint64_t mutedGameCalls=M5.Speaker.calls;
    int plays=pet.totalPlays;
    int other=1;while(pairCards[other]==pairCards[0])other++;
    auto cardClick=[](int i){click(45+(i%4)*76,60+(i/4)*37);};
    cardClick(0);cardClick(other);
    require(pairSecond>=0 && pairMoves==1,"mismatch remains visible without blocking input");
    cardClick(2); require(pairMoves==1,"third tap cannot bypass mismatch delay");
    advance(900);require(pairFirst<0 && pairSecond<0,"mismatch hides after feedback delay");
    refresh();screenshot(root/L"screenshots"/L"test-pairs.png");
    for(int value=0;value<6;value++) for(int i=0;i<12;i++) if(pairCards[i]==value) cardClick(i);
    tick();
    require(arcadeMode==ARCADE_RESULT && arcadeWon && pet.totalPlays==plays+1,"six pairs settle exactly one play reward");
    require(M5.Speaker.calls==mutedGameCalls,"new games respect mute");
    finishArcade(true);tick();require(pet.totalPlays==plays+1,"result cannot duplicate play reward");
    require(prefs.getUShort("best_pairs",0)==arcadeBest,"best pair score persists");
    const auto savedPairRecord=arcadeBest;
    prefs.putUShort("best_2048",24); // Fixture: upgrade from the released firmware.
    prefs.watchedUIntKey=BEST_2048_KEY;
    screenshot(root/L"screenshots"/L"test-game-result.png");
    click(267,191);click(70,90);
    require(arcadeMode==ARCADE_2048,"result returns to selector and starts 2048");
    require(arcadeBest==24 && !prefs.isKey(BEST_2048_KEY),"2048 loads the legacy 16-bit best without a migration write");
    memset(board2048,0,sizeof(board2048));board2048[0][0]=2;board2048[0][1]=2;arcadeScore=0;
    require(move2048(0,-1) && board2048[0][0]==4 && arcadeScore==4,"2048 merges equal tiles and scores");
    require(moves2048==1,"2048 counts valid moves");
    require(arcadeBest==24 && !prefs.isKey(BEST_2048_KEY),"a lower-scoring merge never replaces the existing record");
    // A successful move spawns a random tile which may itself move left.
    // Use a known left-packed board for the separate no-op assertion.
    memset(board2048,0,sizeof(board2048));board2048[0][0]=4;
    int beforeMoves=moves2048;require(!move2048(0,-1) && moves2048==beforeMoves,"2048 ignores moves with no board change");
    auto swipe2048=[](int x0,int y0,int x1,int y1) {
        sim::input(sim::Input::Down,x0,y0);tick();
        sim::input(sim::Input::Move,x1,y1);tick();
        sim::input(sim::Input::Up,x1,y1);tick();advance(120);
    };
    memset(board2048,0,sizeof(board2048));board2048[1][0]=2;board2048[0][0]=2;arcadeScore=0;game2048Over=false;game2048Won=false;
    swipe2048(160,188,160,45);require(board2048[0][0]==4 && currentState==STATE_PLAY,
            "2048 upward swipe starts in enlarged bottom row without triggering old return button");
    memset(board2048,0,sizeof(board2048));board2048[0][1]=2;board2048[1][1]=2;arcadeScore=0;game2048Over=false;game2048Won=false;
    swipe2048(160,45,160,188);require(board2048[3][1]==4,"2048 downward swipe merges toward bottom row");
    memset(board2048,0,sizeof(board2048));board2048[0][0]=2;board2048[0][1]=2;arcadeScore=0;
    swipe2048(275,90,40,90);require(board2048[0][0]==4,"2048 left swipe merges toward left edge");
    memset(board2048,0,sizeof(board2048));board2048[0][0]=2;board2048[0][1]=2;arcadeScore=0;
    swipe2048(40,90,275,90);require(board2048[0][3]==4,"2048 right swipe merges toward right edge");
    beforeMoves=moves2048;
    click(116,164);click(202,164);click(53,191);click(160,191);click(267,191);
    key(0);key(2);
    require(moves2048==beforeMoves && currentState==STATE_PLAY,
            "removed direction controls, physical A/C and board taps do not move tiles or exit");
    swipe2048(120,90,126,95);
    swipe2048(120,12,120,100);
    require(moves2048==beforeMoves,"short taps and gestures starting outside board are ignored");
    require(TILE_2048_W==72 && TILE_2048_H==40,"2048 tiles grow from 70x27 to 72x40 pixels");

    int demo2048[4][4]={{2,2,4,8},{0,4,4,16},{2,0,8,32},{0,16,16,64}};
    memcpy(board2048,demo2048,sizeof(board2048));arcadeScore=0;moves2048=0;
    refresh();screenshot(root/L"screenshots"/L"test-2048-before.png");
    swipe2048(275,110,40,110);
    require(board2048[0][0]==4 && board2048[1][0]==8 && board2048[3][0]==32,
            "2048 demonstration uses real swipe input and merges all rows once");
    require(prefs.watchedUIntWrites==1 && arcadeBest==44 && read2048Best()==44,
            "multiple merges save the mid-round best once; lower scores and no-op moves do not write");
    refresh();screenshot(root/L"screenshots"/L"test-2048-after.png");
    refresh();screenshot(root/L"screenshots"/L"test-2048.png");
    memset(board2048,0,sizeof(board2048));
    int checker[4][4]={{2,4,2,4},{4,2,4,2},{2,4,2,4},{4,2,4,2}};
    memcpy(board2048,checker,sizeof(checker));game2048Over=false;
    require(!canMove2048(),"2048 detects a full board with no legal move");
    int playsBeforeLoss=pet.totalPlays;
    require(!move2048(0,1) && arcadeMode==ARCADE_RESULT && !arcadeWon && pet.totalPlays==playsBeforeLoss &&
            read2048Best()==44 && prefs.watchedUIntWrites==1,"a stalled round ends without doubling the record write or rewarding a loss");
    click(53,191);
    require(arcadeMode==ARCADE_2048 && arcadeBest==44 && arcadeScore==0,"retrying from the loss screen carries only the record forward");
    memset(board2048,0,sizeof(board2048));board2048[0][0]=1024;board2048[0][1]=1024;arcadeScore=0;
    int playsBefore2048=pet.totalPlays;require(move2048(0,-1),"2048 accepts a winning merge");
    tick();require(arcadeMode==ARCADE_RESULT && arcadeWon && pet.totalPlays==playsBefore2048+1,"2048 win settles one play reward");
    finishArcade(true);tick();require(pet.totalPlays==playsBefore2048+1,"2048 result cannot duplicate reward");
    require(arcadeBest==2048 && read2048Best()==arcadeBest,"2048 winning record persists");
    click(160,191);require(currentState==STATE_IDLE,"2048 result returns home");
    key(1);click(70,90);require(arcadeMode==ARCADE_2048,"selector starts 2048 again");
    prefs.failWatchedUIntWrites=2;
    memset(board2048,0,sizeof(board2048));board2048[0][0]=board2048[0][1]=4;arcadeScore=65532;
    swipe2048(275,90,40,90);
    require(arcadeMode==ARCADE_2048 && arcadeBest==65540 && unsaved2048Best==65540 && read2048Best()==2048,
            "an NVS failure retains the live 32-bit record without replacing the last durable record");
    click(286,14);require(currentState==STATE_IDLE,"top return button leaves enlarged swipe-only 2048");
    require(unsaved2048Best==65540,"a failed exit retry keeps the outstanding best score");
    advance(10300);
    require(!unsaved2048Best && read2048Best()==65540 && prefs.getUShort("best_pairs",0)==savedPairRecord,
            "a temporary storage error retries outside the game without writing the pairs record");
    key(1);click(70,90);
    require(arcadeBest==65540 && arcadeScore==0,"quitting and starting over keeps the record while resetting this round's score");
    key(1);
    key(2);require(currentState==STATE_ROOMS,"C opens the room picker before sleep");
    sim::input(sim::Input::Down,240,130);tick();advance(350);
    sim::input(sim::Input::Move,160,100);tick();advance(350);
    require(currentState==STATE_SLEEP && !sleepTapCount && !bedroomWaking,
            "holding and dragging the bedroom card never counts the entering gesture as a wake tap");
    sim::input(sim::Input::Up,160,100);tick();advance(120);
    refresh();screenshot(root/L"screenshots"/L"test-cozy-bedroom.png");
    bool oldLamp=bedroomLampOn;wakeClipActive=true;advance(500);
    require(bedroomLampHit(286,98) && bedroomLampHit(284,128) && bedroomLampHit(284,145) &&
            !bedroomLampHit(281,72) && !bedroomLampHit(262,110) && !bedroomLampHit(280,126),
            "only the visible lamp shade, stem and base are tappable; not the old switch or bedpost");
    click(286,98);require(bedroomLampOn!=oldLamp && sleepTapCount==0 && prefs.getBool("bed_lamp")==bedroomLampOn,
            "touching the bedside lamp toggles it persistently without a wake tap");
    refresh();screenshot(root/L"screenshots"/L"test-bedroom-lamp-off.png");
    advance(550);
    click(286,98);require(bedroomLampOn==oldLamp && sleepTapCount==0,"lamp turns back on independently");
    click(160,100);require(sleepTapCount==1,"bedroom shows first wake tap");
    advance(WAKE_MAX_GAP+350);require(sleepTapCount==0 && currentState==STATE_SLEEP,"slow taps reset without waking");
    for(int i=0;i<5;++i) click(160,100);
    require(currentState==STATE_SLEEP && bedroomWaking,"five taps begin the sleepy wake transition");
    for(uint32_t mark:{260u,430u,640u}) {
        auto elapsed=(uint32_t)(millis()-bedroomWakeStart);if(elapsed<mark) advance(mark-elapsed);
        refresh();screenshot(root/L"screenshots"/("test-bed-rise-"+std::to_string(mark)+".png"));
    }
    click(286,98);require(bedroomLampOn==oldLamp && bedroomWaking && !sleepTapCount,"wake transition consumes taps");
    advance(190);refresh();screenshot(root/L"screenshots"/L"test-bedroom-wake.png");
    advance(BEDROOM_WAKE_MS);tick();
    require(currentState==STATE_IDLE && !bedroomWaking,"wake animation lands on home");
    wakeClipActive=false;
    #include "kitchen_test.inc"

    setMuted(false); // The music case must not depend on a prior kitchen or game test unmuting.
    openTool(2,STATE_MUSIC);
    require(PIG_SONGS[musicSelection].count>0,"music opens on a playable original instead of an empty slot");
    click(160,191);require(musicPlaying,"first original song starts");
    click(160,191);require(!musicPlaying,"first original song pauses");
    click(53,191);click(53,191);click(53,191);
    require(PIG_SONGS[musicSelection].count>0,"all original song slots are playable");
    click(160,191);require(musicPlaying,"selected original song starts");
    auto songSounds=M5.Speaker.calls;advance(700);
    require(M5.Speaker.calls>songSounds && musicNoteIndex>1,"nonblocking melody advances notes");
    click(160,191);require(!musicPlaying,"music pauses");
    int pausedNote=musicNoteIndex;auto pausedElapsed=musicElapsed;advance(900);
    require(musicNoteIndex==pausedNote && musicElapsed==pausedElapsed,"pause freezes playback position");
    click(160,191);require(musicPlaying,"music resumes");
    setMuted(true);tick();require(!musicPlaying,"global mute pauses music");
    auto quiet=M5.Speaker.calls;advance(1000);require(M5.Speaker.calls==quiet,"muted melody stays silent");
    setMuted(false);click(160,191);advance(1000);
    screenshot(root/L"screenshots"/L"test-music.png");
    advance(PIG_SONGS[musicSelection].duration+1000);
    require(!musicPlaying && musicElapsed==PIG_SONGS[musicSelection].duration,"resumed music finishes at exact score duration");
    click(160,191);require(musicPlaying,"finished song can restart");
    click(249,13);require(currentState==STATE_IDLE && !musicPlaying,"leaving music cancels playback");
    advance(1000);auto afterExit=M5.Speaker.calls;advance(600);
    require(M5.Speaker.calls==afterExit,"no delayed song notes after exit");

    setMuted(true); auto sounds=M5.Speaker.calls; say("测试静音"); advance(1000);
    require(M5.Speaker.calls==sounds,"muted speech emits no tone calls");
    Preferences restored; restored.begin("pig_ting",false);
    require(restored.getUShort(TARGET_KEY)==5 && restored.getBool(MUTE_KEY),"target and mute persist on disk");
    StudyData saved{}; restored.getBytes(STUDY_KEY,&saved,sizeof(saved));
    require(saved.totalSeconds==300 && saved.completedSessions==1,"study record persists on disk");
    verifySaveInNewProcess();
    setMuted(false); sounds=M5.Speaker.calls; say("测试拟声"); advance(500);
    require(M5.Speaker.calls>sounds,"speech produces audio events when enabled");
    auto beforePetRaw=M5.Speaker.rawCalls;
    playSfx(SFX_PET);advance(250);
    require(M5.Speaker.rawCalls==beforePetRaw,"pet grunt restored to short electronic notes");
    playSfx(SFX_SNORE);
    require(rawSoundActive && M5.Speaker.lastRawSamples==VOICE_snore.count,"snore uses the generated breath recording");
    queueSfx(SFX_PET);
    auto rawCount=M5.Speaker.rawCalls;
    advance(500);
    require(M5.Speaker.rawCalls==rawCount,"queued grunt waits for snore completion");
    advance(1000);
    require(M5.Speaker.rawCalls==rawCount && !rawSoundActive,"queued electronic pet notes finish after snore");
    setMuted(true);
    require(!rawSoundActive && !sfxQueued,"mute cancels both PCM and pending sound");
    sounds=M5.Speaker.calls; playSfx(SFX_SNORE); playSfx(SFX_PET); advance(1000);
    require(M5.Speaker.calls==sounds,"muted snore and grunt emit no sound");

    auto worn=equippedCostumes[0]; equippedCostumes[0]=65535; loadWardrobe();
    require(equippedCostumes[0]==worn,"stable costume ID restores from preferences");
    require(prefs.getUShort("wear_head")==103,"newly unlocked costume ID is durable");
    const int farmUnlocks[]={0,5,15,30};
    const int coverPoints[][2]={{-6,5},{5,5},{-6,7},{5,7},{-8,3},{7,3}};
    for(int set=0;set<4;++set) {
        const auto* hat=findCostume(104+set,0);
        const auto* outfit=findCostume(204+set,1);
        require(hat && outfit && hat->minutes==farmUnlocks[set] && outfit->minutes==farmUnlocks[set],
                "farm set has stable IDs and matching unlock times");
        for(const auto& point:coverPoints) {
            bool covered=false;
            for(uint16_t p=0;p<outfit->count;++p) {
                const auto& pixel=outfit->pixels[p];
                if(point[0]>=pixel.x && point[0]<pixel.x+pixel.w &&
                   point[1]>=pixel.y && point[1]<pixel.y+pixel.h) covered=true;
            }
            require(covered,"new outfit covers its sleeves and underarm/waist edges");
        }
    }

    switchTo(STATE_WARDROBE); advance(400);
    draftCostumes[0]=104; draftCostumes[1]=204; draftCostumes[2]=0;
    click(160,191);
    loadWardrobe();
    require(equippedCostumes[0]==104 && equippedCostumes[1]==204,
            "free farmer set can be equipped and restored from saved IDs");
    draftCostumes[0]=107; draftCostumes[1]=207;
    click(160,191);
    require(equippedCostumes[0]==104 && equippedCostumes[1]==204,
            "locked wizard preview cannot replace the saved farmer set");

    // Exercise the free Santa set via the real wardrobe, then render the
    // three looks through the same home renderer used by the Core2.
    const auto beforeWinterStudy=study.totalSeconds;
    study.totalSeconds=0;
    draftCostumes[0]=110;draftCostumes[1]=208;draftCostumes[2]=0;
    click(160,191);loadWardrobe();
    require(equippedCostumes[0]==110 && equippedCostumes[1]==208,"the free Santa hat and coat equip and reload without study");
    study.totalSeconds=beforeWinterStudy;
    HDC winterSheet=CreateCompatibleDC(M5.Display.dc());
    HBITMAP winterBitmap=CreateCompatibleBitmap(M5.Display.dc(),960,240);
    auto oldWinter=SelectObject(winterSheet,winterBitmap);
    for(int n=0;n<3;++n) {
        require(findCostume(110+n,0) && findCostume(208+n,1),"winter hats and full outfits exist in their own slots");
        const int id=40+n*10;
        require(homeSceneIdAt(homeSceneIndex(id))==id,"each seasonal scenery has a unique stable ID");
        equippedCostumes[0]=110+n;equippedCostumes[1]=208+n;
        homeScene=id;speechUntil=millis();drawIdleScreen();
        BitBlt(winterSheet,n*320,0,320,240,M5.Display.dc(),0,0,SRCCOPY);
    }
    saveImage(winterSheet,960,240,root/L"screenshots"/L"winter-collection.png");
    SelectObject(winterSheet,oldWinter);DeleteObject(winterBitmap);DeleteDC(winterSheet);
    draftCostumes[0]=104;draftCostumes[1]=204;draftCostumes[2]=0;
    click(160,191);loadWardrobe();

    // Contact sheet uses the actual wardrobe renderer, including locked-item previews.
    HDC gallery=CreateCompatibleDC(M5.Display.dc());
    int rows=static_cast<int>((COSTUME_COUNT+2)/3);
    HBITMAP galleryBitmap=CreateCompatibleBitmap(M5.Display.dc(),960,240*rows);
    auto galleryOld=SelectObject(gallery,galleryBitmap);
    for(size_t i=0;i<COSTUME_COUNT;i++) {
        memcpy(draftCostumes,equippedCostumes,sizeof(draftCostumes));
        wardrobeSlot=COSTUMES[i].slot; draftCostumes[wardrobeSlot]=COSTUMES[i].id;
        drawWardrobeScreen();
        BitBlt(gallery,(i%3)*320,(i/3)*240,320,240,M5.Display.dc(),0,0,SRCCOPY);
    }
    saveImage(gallery,960,240*rows,root/L"screenshots"/L"test-wardrobe-gallery.png");
    SelectObject(gallery,galleryOld); DeleteObject(galleryBitmap); DeleteDC(gallery);

    // Preview new complete sets through the same four animated drawing paths.
    HDC farmGallery=CreateCompatibleDC(M5.Display.dc());
    HBITMAP farmBitmap=CreateCompatibleBitmap(M5.Display.dc(),960,720);
    auto farmOld=SelectObject(farmGallery,farmBitmap);
    const PigPose poses[]={PIG_IDLE,PIG_HAPPY,PIG_IDLE,PIG_STUDY};
    const Mood moods[]={MOOD_HAPPY,MOOD_EXCITED,MOOD_SLEEPY,MOOD_HAPPY};
    const char* poseNames[]={"待机","开心跳跃","困倦","学习"};
    costumePreview=true;
    for(int set=0;set<4;++set) for(int pose=0;pose<4;++pose) {
        draftCostumes[0]=104+set; draftCostumes[1]=204+set; draftCostumes[2]=0;
        canvas.fillScreen(0x18C5); canvas.setTextSize(1); canvas.setTextColor(WHITE);
        canvas.setCursor(8,8); canvas.print(findCostume(204+set,1)->name);
        canvas.setTextColor(0xBDF7); canvas.setCursor(8,28); canvas.print(poseNames[pose]);
        drawPixelPig(canvas,120,105,moods[pose],poses[pose]);
        canvas.pushSprite(0,0);
        BitBlt(farmGallery,pose*240,set*180,240,180,M5.Display.dc(),0,0,SRCCOPY);
    }
    costumePreview=false;
    saveImage(farmGallery,960,720,root/L"screenshots"/L"test-farm-outfits.png");
    SelectObject(farmGallery,farmOld); DeleteObject(farmBitmap); DeleteDC(farmGallery);

    const auto* greenBow=findCostume(108,0);
    require(greenBow && greenBow->minutes==0,"large green bow is a free head accessory");
    switchTo(STATE_WARDROBE); advance(400);
    memcpy(draftCostumes,equippedCostumes,sizeof(draftCostumes));
    draftCostumes[0]=108; click(160,191); loadWardrobe();
    require(equippedCostumes[0]==108,"large green bow equips and restores by stable ID");
    const auto* mouseEars=findCostume(109,0);
    require(mouseEars && mouseEars->minutes==0,"mouse ears are a free head accessory");
    draftCostumes[0]=109; click(160,191); loadWardrobe();
    require(equippedCostumes[0]==109,"mouse ears equip and restore without changing the outfit");
    draftCostumes[0]=108; click(160,191); loadWardrobe();
    require(equippedCostumes[0]==108,"redesigned bow retains its existing stable save ID");
    HDC bowGallery=CreateCompatibleDC(M5.Display.dc());
    HBITMAP bowBitmap=CreateCompatibleBitmap(M5.Display.dc(),960,360);
    auto bowOld=SelectObject(bowGallery,bowBitmap);
    memcpy(draftCostumes,equippedCostumes,sizeof(draftCostumes));
    costumePreview=true;
    for(int accessory=0;accessory<2;++accessory) for(int pose=0;pose<4;++pose) {
        draftCostumes[0]=108+accessory;
        canvas.fillScreen(0x18C5); canvas.setTextSize(1); canvas.setTextColor(WHITE);
        canvas.setCursor(8,8); canvas.print(findCostume(108+accessory,0)->name);
        canvas.setTextColor(0xBDF7); canvas.setCursor(8,28); canvas.print(poseNames[pose]);
        drawPixelPig(canvas,120,105,moods[pose],poses[pose]);
        canvas.pushSprite(0,0);
        if(poses[pose]==PIG_STUDY) {
            require(GetPixel(M5.Display.dc(),94,127)==sim::rgb(0xFF59) &&
                    GetPixel(M5.Display.dc(),146,127)==sim::rgb(0xFFF0),
                    "open book has separate warm left and right page surfaces");
            require(GetPixel(M5.Display.dc(),120,135)==sim::rgb(0x8A65),
                    "open book pages meet at a solid central spine");
        }
        BitBlt(bowGallery,pose*240,accessory*180,240,180,M5.Display.dc(),0,0,SRCCOPY);
    }
    costumePreview=false;
    saveImage(bowGallery,960,360,root/L"screenshots"/L"test-bow-mouse-ears.png");
    saveImage(bowGallery,960,180,root/L"screenshots"/L"test-green-bow-book.png");
    SelectObject(bowGallery,bowOld); DeleteObject(bowBitmap); DeleteDC(bowGallery);
    speechUntil=millis(); drawIdleScreen();
    screenshot(root/L"screenshots"/L"test-green-bow-home.png");
    drawStudyScreen(); screenshot(root/L"screenshots"/L"test-green-bow-study.png");

    // New necklaces retain stable IDs, unlock at the exact learning boundary,
    // and round-trip through the same save path as the original accessories.
    const int necklaceUnlocks[]={0,5,15,30,60};
    const auto previousStudySeconds=study.totalSeconds;
    const auto previousNecklace=equippedCostumes[2];
    switchTo(STATE_WARDROBE); advance(400);
    memcpy(draftCostumes,equippedCostumes,sizeof(draftCostumes));
    click(200,42);
    require(wardrobeSlot==2,"necklace tab can be selected by touch");
    draftCostumes[2]=303;
    for(int chain=0;chain<5;++chain) {
        click(267,191);
        require(draftCostumes[2]==304+chain,"next button reaches each new necklace");
    }
    click(267,191);
    require(draftCostumes[2]==0,"necklace selection wraps to unequipped");
    for(int chain=0;chain<5;++chain) {
        const auto* item=findCostume(304+chain,2);
        require(item && item->minutes==necklaceUnlocks[chain],"new necklace ID and learning threshold match");
        draftCostumes[2]=item->id;
        if(item->minutes>0) {
            study.totalSeconds=item->minutes*60u-1;
            const auto beforeLocked=equippedCostumes[2];
            click(160,191); loadWardrobe();
            require(equippedCostumes[2]==beforeLocked,"necklace cannot be saved one second before unlock");
        }
        study.totalSeconds=item->minutes*60u;
        click(160,191); loadWardrobe();
        require(equippedCostumes[2]==item->id && prefs.getUShort("wear_chain")==item->id,
                "necklace equips at exact threshold and reloads from saved ID");
        require(equippedCostumes[0]==108 && equippedCostumes[1]==204,
                "necklace changes preserve the existing head and outfit");
    }
    study.totalSeconds=previousStudySeconds;
    draftCostumes[2]=previousNecklace; click(160,191); loadWardrobe();

    HDC necklaceGallery=CreateCompatibleDC(M5.Display.dc());
    HBITMAP necklaceBitmap=CreateCompatibleBitmap(M5.Display.dc(),960,900);
    auto necklaceOld=SelectObject(necklaceGallery,necklaceBitmap);
    costumePreview=true;
    for(int chain=0;chain<5;++chain) for(int pose=0;pose<4;++pose) {
        draftCostumes[0]=0; draftCostumes[1]=201; draftCostumes[2]=304+chain;
        canvas.fillScreen(0x18C5); canvas.setTextSize(1); canvas.setTextColor(WHITE);
        canvas.setCursor(8,8); canvas.print(findCostume(304+chain,2)->name);
        canvas.setTextColor(0xBDF7); canvas.setCursor(8,28); canvas.print(poseNames[pose]);
        drawPixelPig(canvas,120,105,moods[pose],poses[pose]);
        canvas.pushSprite(0,0);
        BitBlt(necklaceGallery,pose*240,chain*180,240,180,M5.Display.dc(),0,0,SRCCOPY);
    }
    costumePreview=false;
    saveImage(necklaceGallery,960,900,root/L"screenshots"/L"test-necklaces.png");
    SelectObject(necklaceGallery,necklaceOld); DeleteObject(necklaceBitmap); DeleteDC(necklaceGallery);
    memcpy(draftCostumes,equippedCostumes,sizeof(draftCostumes));

    say("好想在星露谷物语里酣畅淋漓地呆上一整天！",4200);
    require(std::string(speechText)=="好想在星露谷物语里酣畅淋漓地呆上一整天！",
            "new long dialogue fits the speech buffer without truncation");
    drawIdleScreen(); screenshot(root/L"screenshots"/L"test-stardew-dialogue-1.png");
    speechStarted=millis()-1500;
    drawIdleScreen(); screenshot(root/L"screenshots"/L"test-stardew-dialogue-2.png");

    // Follow real bath touches: arbitrary skin points, long holds, continuous
    // drags, non-pig rejection, all random visit styles and settlement paths.
    switchTo(STATE_IDLE); advance(180);
    uint16_t bathOutfit[3]; memcpy(bathOutfit,equippedCostumes,sizeof(bathOutfit));
    pet.clean=45; int preBathInteractions=pet.totalInteracts;
    careClipActive=true;openRoom(2,STATE_BATH);
    auto waitBathPhase=[](BathPhase expected) {
        for(int n=0;n<220 && currentState==STATE_BATH && bathPhase!=expected;++n) tick(32);
        require(currentState==STATE_BATH && bathPhase==expected,"bath animation reaches expected phase");
    };
    bool bathStylesSeen[BATH_ANIMATION_COUNT]={};
    auto captureBathStyle=[&]() {
        const wchar_t* images[]={L"test-bath-variant-duck.png",L"test-bath-variant-splash.png",L"test-bath-variant-stars.png"};
        if(!bathStylesSeen[bathAnimation]) {
            refresh();screenshot(root/L"screenshots"/images[bathAnimation]);
            bathStylesSeen[bathAnimation]=true;
        }
    };
    auto scrubBathPath=[]() {
        // A freehand serpentine, not clicks at a list of required soap spots.
        const int path[][2]={{135,72},{184,72},{184,84},{135,84},{135,96},
                             {184,96},{184,114},{138,114},{138,127},{182,127}};
        sim::input(sim::Input::Down,path[0][0],path[0][1]);tick();
        for(size_t i=1;i<sizeof(path)/sizeof(path[0]);++i) {
            sim::input(sim::Input::Move,path[i][0],path[i][1]);tick();
        }
        sim::input(sim::Input::Up,182,127);tick();advance(120);
    };
    waitBathPhase(BATH_STEAM);advance(480);tick();
    screenshot(root/L"screenshots"/L"test-bath-steam.png");
    waitBathPhase(BATH_SCRUB);
    captureBathStyle();
    require(!bathWearingCostumes() && !memcmp(bathOutfit,equippedCostumes,sizeof(bathOutfit)),
            "bath steam hides clothing on screen and preserves equipped IDs");
    click(53,191);
    require(bathPhase==BATH_SCRUB,"rinsing requires complete foam coverage");
    const int notPig[][2]={{160,57},{123,82},{201,80},{220,126},{160,145},{20,165},{165,35},{36,69},{267,191}};
    for(const auto& point:notPig) click(point[0],point[1]);
    require(bathTotalCoverage()==0 && bathBubbleCount==0,
            "ear gap, silhouette exterior, duck, tub, blank floor and UI cannot generate soap");
    sim::input(sim::Input::Down,130,58);tick();
    int heldFoam=bathTotalCoverage(),heldBubbles=bathBubbleCount;
    require(heldBubbles==1 && bathBubbles[0].radius>=9 && bathBubbles[0].radius<=12 &&
            bathSoapMistEmitted==1 && bathLiveSoapMistCount()==1,
            "one fingertip dab leaves a 19-to-25 pixel foam bubble and one local mist puff");
    int minBathBreath=0,maxBathBreath=0;
    for(int n=0;n<42;++n) {
        tick(32);minBathBreath=std::min(minBathBreath,bathBreathY);maxBathBreath=std::max(maxBathBreath,bathBreathY);
    }
    require(heldFoam==1 && bathTotalCoverage()==heldFoam && bathBubbleCount==heldBubbles,
            "a stationary touch on the ear paints once without farming soap");
    require(bathSoapMistEmitted==1 && bathLiveSoapMistCount()==0,"a stationary finger lets the localized mist dissipate");
    require(minBathBreath<maxBathBreath && bathDragging,"long hold breathes while remaining on the original skin touch");
    screenshot(root/L"screenshots"/L"test-bath-hold-breath.png");
    sim::input(sim::Input::Move,183,98);tick();
    require(bathTotalCoverage()>heldFoam && bathBubbleCount>heldBubbles+4,
            "one fast diagonal drag interpolates an actual finger trail without dwell delays");
    require(bathSoapMistEmitted>1 && bathLiveSoapMistCount()>0,"sliding foam across skin releases fresh mist along the finger trail");
    const auto& dragFoam=bathBubbles[(bathNextBubble+BATH_MAX_BUBBLES-1)%BATH_MAX_BUBBLES];
    require(dragFoam.x+BATH_PIG_X==183 && dragFoam.y+BATH_PIG_Y+bathBreathY==98,
            "latest dragged bubble is centered at the actual touch, not a soap anchor");
    sim::input(sim::Input::Up,183,98);tick();advance(120);
    const int skinPoints[][2]={{130,58},{190,58},{128,82},{125,107},{194,109},{202,112},{154,130}};
    for(const auto& point:skinPoints) {
        int before=bathTotalCoverage();click(point[0],point[1]);
        const auto& foam=bathBubbles[(bathNextBubble+BATH_MAX_BUBBLES-1)%BATH_MAX_BUBBLES];
        require(bathTotalCoverage()>before && foam.x+BATH_PIG_X==point[0] && foam.y+BATH_PIG_Y==point[1],
                "ears, head edges, hands, tail and belly all paint at their exact skin coordinates");
    }
    screenshot(root/L"screenshots"/L"test-bath-touch-trail.png");
    int beforeOutsideDrag=bathTotalCoverage(),bubblesBeforeOutside=bathBubbleCount;
    sim::input(sim::Input::Down,20,80);tick();
    sim::input(sim::Input::Move,160,90);tick();
    sim::input(sim::Input::Up,160,90);tick();
    require(bathTotalCoverage()==beforeOutsideDrag && bathBubbleCount==bubblesBeforeOutside,
            "a gesture begun in blank/UI space cannot turn into a soap stroke");
    scrubBathPath();
    require(bathTotalCoverage()==BATH_COVERAGE_TARGET,"a freehand body path fills the single soap progress meter");
    require(pet.clean==45,"soap coverage alone does not award cleanliness");
    screenshot(root/L"screenshots"/L"test-bath-foam.png");
    click(53,191);waitBathPhase(BATH_RINSE);advance(600);tick();
    screenshot(root/L"screenshots"/L"test-bath-rinse.png");
    require(bathRinseMistProcessed>0 && bathLiveSoapMistCount()>0,"disappearing foam gives off localized mist during the rinse");
    require(pet.clean==45,"rinse must finish before granting cleanliness");
    waitBathPhase(BATH_DRY);
    require(pet.clean==75 && bathCleanGained==30,"finishing rinse grants the actual cleanliness gain once");
    bathFinishRinse();require(pet.clean==75,"re-entering rinse settlement cannot duplicate cleanliness");
    waitBathPhase(BATH_DONE);advance(640);click(160,191);advance(1500);tick();careClipActive=false;
    require(currentState==STATE_IDLE && pet.clean==75 && pet.totalInteracts==preBathInteractions+1,
            "finished bath earns 30 cleanliness and one interaction");
    require(!memcmp(bathOutfit,equippedCostumes,sizeof(bathOutfit)),"bath restores the player's outfit");
    int previousBathStyle=bathAnimation;
    openRoom(2,STATE_BATH); waitBathPhase(BATH_SCRUB);
    require(bathAnimation!=previousBathStyle,"consecutive baths never repeat their visit animation");
    captureBathStyle();
    click(190,58);click(125,107);require(bathTotalCoverage()==2,"early exit starts with arbitrary partial skin soap");
    click(160,191); advance(1500);tick();
    require(currentState==STATE_IDLE && pet.clean==75 && pet.totalInteracts==preBathInteractions+1,
            "leaving with partial soap coverage preserves cleanliness and grants no reward");
    pet.clean=100;
    int cleanPigExp=pet.exp;
    previousBathStyle=bathAnimation;
    openRoom(2,STATE_BATH);waitBathPhase(BATH_SCRUB);
    require(bathAnimation!=previousBathStyle,"animation non-repeat also applies to full-clean replays");
    captureBathStyle();scrubBathPath();
    click(53,191);waitBathPhase(BATH_DONE);
    click(160,191);advance(1500);tick();
    require(pet.clean==100 && pet.exp==cleanPigExp && pet.totalInteracts==preBathInteractions+1,
            "bathing at full cleanliness cannot farm experience or interaction rewards");
    randomSeed(841);
    for(int visit=0;visit<18;++visit) {
        previousBathStyle=bathAnimation;
        openRoom(2,STATE_BATH);waitBathPhase(BATH_SCRUB);
        require(bathAnimation>=0 && bathAnimation<BATH_ANIMATION_COUNT && bathAnimation!=previousBathStyle,
                "random visit sampling stays in range and excludes the previous animation");
        require(bathTotalCoverage()==0 && bathBubbleCount==0,"each random bath starts with an empty temporary soap trail");
        captureBathStyle();
        click(160,191);advance(1500);tick();
    }
    require(bathStylesSeen[0] && bathStylesSeen[1] && bathStylesSeen[2],"all three natural random bath variants render in regression");
    require(pet.clean==100 && pet.exp==cleanPigExp && pet.totalInteracts==preBathInteractions+1 &&
            !memcmp(bathOutfit,equippedCostumes,sizeof(bathOutfit)),
            "random early-exit replays preserve cleanliness, rewards and equipped costume IDs");

    // Every page should render through the desktop graphics adapter.
    for(auto s:{STATE_IDLE,STATE_ROOMS,STATE_HOME_TOOLS,STATE_STUDY,STATE_STATUS,STATE_QUESTS,STATE_ACHIEVEMENTS,STATE_SLEEP,STATE_LEVELUP,STATE_WARDROBE,STATE_PROFILE,STATE_MUSIC}) {
        switchTo(s); tick(); require(M5.Display.dc()!=nullptr,"page renders without adapter failure");
        require(M5.touchHeight==(s==STATE_IDLE?0:32),"home alone disables the visible hardware-key strip; subpages retain their input semantics");
    }
    #include "pastry_test.inc"
    runWindow(true);
    std::cout<<"All simulator tests passed. Isolated test data: "<<sim::dataRoot.u8string()<<"\n";
    return 0;
}
}
