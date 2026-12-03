#include "M5Unified.h"

M5Canvas::~M5Canvas() {
    for(auto f:fonts_) if(f) DeleteObject(f);
    if(dc_) { SelectObject(dc_,oldBitmap_); DeleteObject(bitmap_); DeleteDC(dc_); }
}
bool M5Canvas::createSprite(int w,int h) {
    if(dc_) return true;
    dc_=CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=w; info.bmiHeader.biHeight=-h;
    info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32;
    info.bmiHeader.biCompression=BI_RGB;
    void* pixels=nullptr;
    bitmap_=CreateDIBSection(dc_,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(!dc_ || !bitmap_) throw std::runtime_error("Cannot create desktop framebuffer");
    dibPixels_=static_cast<uint32_t*>(pixels);dibWidth_=w;dibHeight_=h;
    oldBitmap_=SelectObject(dc_,bitmap_);
    SetBkMode(dc_,TRANSPARENT);
    for(int s=1;s<=4;++s) fonts_[s]=CreateFontW(-14*s,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,
        DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,NONANTIALIASED_QUALITY,
        DEFAULT_PITCH,L"Microsoft YaHei");
    return true;
}
void M5Canvas::shape(bool fill,uint16_t color,const std::function<void(HDC)>& draw) {
    if(!sim::rendering || !dc_) return;
    HPEN pen=CreatePen(PS_SOLID,1,sim::rgb(color));
    HBRUSH brush=fill ? CreateSolidBrush(sim::rgb(color)) : nullptr;
    auto oldPen=SelectObject(dc_,pen);
    auto oldBrush=SelectObject(dc_,fill ? brush : GetStockObject(NULL_BRUSH));
    draw(dc_);
    SelectObject(dc_,oldBrush); SelectObject(dc_,oldPen);
    if(brush) DeleteObject(brush);
    DeleteObject(pen);
}
void M5Canvas::fillRect(int x,int y,int w,int h,uint16_t color) {
    if(!sim::rendering || w<=0 || h<=0) return;
    RECT r{x,y,x+w,y+h}; auto brush=CreateSolidBrush(sim::rgb(color));
    FillRect(dc_,&r,brush); DeleteObject(brush);
}
void M5Canvas::drawRect(int x,int y,int w,int h,uint16_t color) {
    shape(false,color,[=](HDC d){Rectangle(d,x,y,x+w,y+h);});
}
void M5Canvas::fillRectAlpha(int x,int y,int w,int h,uint8_t alpha,uint16_t color) {
    if(!sim::rendering || !alpha || !dibPixels_) return;
    const int x1=std::min(x+w,dibWidth_),y1=std::min(y+h,dibHeight_);
    x=std::max(0,x);y=std::max(0,y);
    if(x1<=x || y1<=y) return;
    // GDI owns the same top-down 32-bit DIB; finish pending primitives before blending into it.
    GdiFlush();
    auto src=sim::rgb(color);unsigned inv=255-alpha;
    unsigned r=GetRValue(src)*alpha,g=GetGValue(src)*alpha,b=GetBValue(src)*alpha;
    for(int row=y;row<y1;++row) for(int col=x;col<x1;++col) {
        auto& px=dibPixels_[row*dibWidth_+col];
        px=((r+((px>>16)&255)*inv+127)/255<<16)|
           ((g+((px>>8)&255)*inv+127)/255<<8)|((b+(px&255)*inv+127)/255);
    }
}
void M5Canvas::fillRoundRect(int x,int y,int w,int h,int r,uint16_t color) {
    shape(true,color,[=](HDC d){RoundRect(d,x,y,x+w,y+h,r*2,r*2);});
}
void M5Canvas::drawRoundRect(int x,int y,int w,int h,int r,uint16_t color) {
    shape(false,color,[=](HDC d){RoundRect(d,x,y,x+w,y+h,r*2,r*2);});
}
void M5Canvas::fillEllipse(int x,int y,int rx,int ry,uint16_t color) {
    shape(true,color,[=](HDC d){Ellipse(d,x-rx,y-ry,x+rx+1,y+ry+1);});
}
void M5Canvas::drawCircle(int x,int y,int r,uint16_t color) {
    shape(false,color,[=](HDC d){Ellipse(d,x-r,y-r,x+r+1,y+r+1);});
}
void M5Canvas::drawLine(int x,int y,int x2,int y2,uint16_t color) {
    shape(false,color,[=](HDC d){MoveToEx(d,x,y,nullptr);LineTo(d,x2,y2);SetPixelV(d,x2,y2,sim::rgb(color));});
}
void M5Canvas::fillTriangle(int x,int y,int x2,int y2,int x3,int y3,uint16_t color) {
    shape(true,color,[=](HDC d){POINT pts[3]={{x,y},{x2,y2},{x3,y3}}; Polygon(d,pts,3);});
}
int M5Canvas::textWidth(const char* s) const {
    int w=0; for(wchar_t c:sim::wide(s)) w+=(c<128 ? 7 : 14)*size_; return w;
}
void M5Canvas::print(const char* s) {
    auto str=sim::wide(s);
    if(sim::rendering) { SelectObject(dc_,fonts_[size_]); SetTextColor(dc_,sim::rgb(textColor_)); }
    // Fixed cell layout approximates efontCN_14; glyphs are supplied by Windows.
    for(wchar_t c:str) {
        if(c==L'\n') { x_=0; y_+=14*size_; continue; }
        if(sim::rendering) TextOutW(dc_,x_,y_,&c,1);
        x_+=(c<128 ? 7 : 14)*size_;
    }
}
void M5Canvas::printf(const char* fmt,...) {
    char b[1024]; va_list a; va_start(a,fmt); vsnprintf(b,sizeof(b),fmt,a); va_end(a); print(b);
}
void M5Canvas::pushSprite(int,int) {
    if(!sim::rendering) return;
    BitBlt(M5.Display.dc(),0,0,320,240,dc_,0,0,SRCCOPY);
    ++sim::frames;
}
void M5Device::update() {
    BtnA.clicked=BtnB.clicked=BtnC.clicked=false;
    auto& t=Touch.detail; t.pressed=t.released=false;
    if(sim::inputs.empty()) return;
    auto e=sim::inputs.front(); sim::inputs.pop_front();
    if(e.kind==sim::Input::Key) {
        if(e.x==0) BtnA.clicked=true;
        if(e.x==1) BtnB.clicked=true;
        if(e.x==2) BtnC.clicked=true;
        return;
    }
    t.x=e.x; t.y=e.y;
    if(e.kind==sim::Input::Down && !t.down) {
        t.down=t.pressed=true;
        bottomPressed=t.y>=240-touchHeight ? constrain(t.x/107,0,2) : -1;
    } else if(e.kind==sim::Input::Up && t.down) {
        t.down=false; t.released=true;
        if(bottomPressed>=0 && t.y>=240-touchHeight && constrain(t.x/107,0,2)==bottomPressed) {
            BtnA.clicked=bottomPressed==0; BtnB.clicked=bottomPressed==1; BtnC.clicked=bottomPressed==2;
        }
        bottomPressed=-1;
    }
}
void SimSpeaker::stop() {
    if(device_ && (header_.dwFlags&WHDR_PREPARED)) {
        waveOutReset(device_);
        waveOutUnprepareHeader(device_,&header_,sizeof(header_));
    }
    header_={}; samples_.clear();
}
void SimSpeaker::tone(uint16_t freq,uint32_t duration) {
    ++calls;
    sim::log("tone "+std::to_string(freq)+" Hz / "+std::to_string(duration)+" ms");
    if(sim::headless || !sim::audioEnabled) return;
    size_t n=22050u*std::min(duration,5000u)/1000u;
    std::vector<int16_t> samples(n);
    for(size_t i=0;i<n;++i) {
        double envelope=std::min(1.0,std::min(i/110.0,(n-i)/110.0));
        samples[i]=static_cast<int16_t>(sin(2*PI*freq*i/22050.0)*4000*(volume_/255.0)*envelope);
    }
    submit(std::move(samples));
}
bool SimSpeaker::playRaw(const int16_t* data,size_t count,uint32_t rate,bool stereo,
                         uint32_t repeat,int channel,bool stopCurrent) {
    if(!data || !count || rate<8000 || rate>48000 || stereo || repeat!=1) return false;
    ++calls; ++rawCalls; lastRawSamples=count;
    sim::log("PCM "+std::to_string(rate)+" Hz / "+std::to_string(count*1000/rate)+" ms");
    if(sim::headless || !sim::audioEnabled) return true;
    size_t n=count*22050/rate;
    std::vector<int16_t> samples(n);
    for(size_t i=0;i<n;i++) {
        double pos=i*static_cast<double>(rate)/22050;
        size_t a=std::min(static_cast<size_t>(pos),count-1), b=std::min(a+1,count-1);
        double f=pos-a;
        samples[i]=static_cast<int16_t>((data[a]*(1-f)+data[b]*f)*(volume_/255.0));
    }
    return submit(std::move(samples));
}
bool SimSpeaker::submit(std::vector<int16_t> samples) {
    stop();
    if(!device_) {
        WAVEFORMATEX fmt{}; fmt.wFormatTag=WAVE_FORMAT_PCM; fmt.nChannels=1;
        fmt.nSamplesPerSec=22050; fmt.wBitsPerSample=16; fmt.nBlockAlign=2; fmt.nAvgBytesPerSec=44100;
        if(waveOutOpen(&device_,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR) {
            device_=nullptr; sim::log("Audio output unavailable"); return false;
        }
    }
    samples_=std::move(samples);
    header_.lpData=reinterpret_cast<char*>(samples_.data()); header_.dwBufferLength=samples_.size()*2;
    if(waveOutPrepareHeader(device_,&header_,sizeof(header_))==MMSYSERR_NOERROR)
        return waveOutWrite(device_,&header_,sizeof(header_))==MMSYSERR_NOERROR;
    return false;
}
