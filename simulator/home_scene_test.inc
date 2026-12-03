// The real renderers and injected external RTC are the test seams. No alternate
// landscape implementation, saved lighting flag or broad upper-screen mask.
{
    const auto savedRtc=M5.Rtc;
    const auto savedMs=sim::elapsed;
    const auto savedScene=homeScene,savedDraft=draftScene;
    const auto savedSlot=wardrobeSlot;
    const auto savedSpeechUntil=speechUntil;
    const uint8_t expectedSceneIds[]={0,10,30,40,50,60,70,80,90,100};
    require(HOME_SCENE_COUNT==10,"the scenery carousel contains exactly ten stable selections");
    for(int scene=0;scene<10;++scene)
        require(homeSceneIdAt(scene)==expectedSceneIds[scene],"all ten scenery IDs retain their saved identity");

    // Inspect the isolated adapter's files as well as their bytes: rewriting
    // identical preferences on every lighting change would still wear NVS.
    struct StoredPreference {
        std::filesystem::path name;
        std::vector<char> bytes;
        std::filesystem::file_time_type written;
        bool operator==(const StoredPreference& other) const {
            return name==other.name && bytes==other.bytes && written==other.written;
        }
    };
    auto preferences=[]() {
        std::vector<StoredPreference> result;
        for(const auto& file:std::filesystem::directory_iterator(sim::dataRoot/L"pig_ting")) {
            if(!file.is_regular_file()) continue;
            std::vector<char> bytes(static_cast<size_t>(file.file_size()));
            std::ifstream input(file.path(),std::ios::binary);
            if(!bytes.empty()) input.read(bytes.data(),static_cast<std::streamsize>(bytes.size()));
            if(!input) throw std::runtime_error("Unable to snapshot isolated scenery-test preferences");
            result.push_back({file.path().filename(),std::move(bytes),file.last_write_time()});
        }
        std::sort(result.begin(),result.end(),[](const StoredPreference& a,const StoredPreference& b) {
            return a.name.native()<b.name.native();
        });
        return result;
    };
    const auto beforePreferences=preferences();
    auto setWindowClock=[](int hour,int minute=0,int second=0,int year=2026) {
        std::tm wall{};wall.tm_year=year-1900;wall.tm_mon=10;wall.tm_mday=28;
        wall.tm_hour=hour;wall.tm_min=minute;wall.tm_sec=second;
        M5.Rtc.setDateTime(&wall);clockReadOnce=false;
    };
    auto crop=[](const std::vector<uint32_t>& pixels,int x,int y,int w,int h) {
        std::vector<uint32_t> result;
        result.reserve(w*h);
        for(int row=y;row<y+h;++row)
            result.insert(result.end(),pixels.begin()+row*320+x,pixels.begin()+row*320+x+w);
        return result;
    };
    auto differences=[](const std::vector<uint32_t>& a,const std::vector<uint32_t>& b) {
        int count=0;
        for(size_t i=0;i<a.size();++i) if(a[i]!=b[i]) ++count;
        return count;
    };
    auto glassOnly=[](const std::vector<uint32_t>& before,const std::vector<uint32_t>& after,const char* context) {
        int changed=0;bool bounded=true;
        for(int y=0;y<240;++y) for(int x=0;x<320;++x) {
            if(before[y*320+x]==after[y*320+x]) continue;
            if(x>=96 && x<208 && y>=34 && y<104) ++changed;
            else {
                if(bounded) std::cerr<<context<<" changes pixel "<<x<<","<<y<<" outside window glass\n";
                bounded=false;
            }
        }
        require(bounded,context);
        return changed;
    };

    std::array<std::vector<std::vector<uint32_t>>,2> backgrounds,postcards;
    std::vector<std::vector<uint32_t>> daylightHomes;
    HDC lightingSheet=CreateCompatibleDC(M5.Display.dc());
    HBITMAP lightingBitmap=CreateCompatibleBitmap(M5.Display.dc(),640,240*10);
    auto oldLighting=SelectObject(lightingSheet,lightingBitmap);
    for(bool night:{false,true}) {
        setWindowClock(night?22:12);
        require(currentWindowNight()==night,"a trusted local RTC chooses the requested day or night lighting");
        speechUntil=millis();
        for(bool fullHome:{false,true}) {
            std::vector<std::vector<uint32_t>> scenes;
            for(int scene=0;scene<10;++scene) {
                homeScene=expectedSceneIds[scene];
                std::cout<<"SCENERY id="<<int(homeScene)<<" night="<<night<<" fullHome="<<fullHome<<"\n";
                if(fullHome) drawIdleScreen();
                else {drawHomeScenery(canvas,homeScene,night);canvas.pushSprite(0,0);}
                auto actual=framebuffer();
                if(scene>0) {
                    const int changed=glassOnly(scenes[0],actual,fullHome?
                        "day/night scenery selection preserves every non-glass living-room pixel":
                        "day/night backgrounds preserve every pixel outside the 112x70 glass");
                    require(changed>100,"each selected landscape is visibly different from the courtyard");
                }
                for(const auto& previous:scenes)
                    require(differences(crop(previous,96,34,112,70),crop(actual,96,34,112,70))>100,
                            "every pair of scenes is visibly distinct in both lighting modes");
                if(!fullHome) {
                    backgrounds[night].push_back(actual);
                    if(night)
                        require(glassOnly(backgrounds[0][scene],actual,
                                "changing day to night preserves all non-glass background pixels")>100,
                                "each of the ten scenes has a visibly different day and night");
                } else {
                    // This upper pane is unobstructed by the title and animated
                    // pig. Exact matching catches a home caller using stale or
                    // hard-coded lighting without masking clock digit changes.
                    require(crop(actual,96,44,112,22)==crop(backgrounds[night][scene],96,44,112,22),
                            "the real living-room window uses the current RTC lighting");
                    if(!night) daylightHomes.push_back(actual);
                    else {
                        bool unchanged=true;
                        for(int y=0;y<240;++y) for(int x=0;x<320;++x) {
                            const bool glass=x>=96 && x<208 && y>=34 && y<104;
                            // Noon versus 22:00 legitimately changes only the
                            // RTC hour digits, not the date or the appliance.
                            const bool hourDigits=x>=14 && x<41 && y>=64 && y<84;
                            if(!glass && !hourDigits && actual[y*320+x]!=daylightHomes[scene][y*320+x]) unchanged=false;
                        }
                        require(unchanged,"night changes no living-room pixel outside the glass and actual clock hour digits");
                    }
                    BitBlt(lightingSheet,night?320:0,scene*240,320,240,M5.Display.dc(),0,0,SRCCOPY);
                    if(!night && scene==0) screenshot(root/L"screenshots"/L"test-living-room.png");
                    if(homeScene==100)
                        screenshot(root/L"screenshots"/(night?L"test-shanghai-night.png":L"test-shanghai-day.png"));
                }
                scenes.push_back(std::move(actual));
            }
        }
        for(int scene=0;scene<10;++scene) {
            canvas.fillScreen(MAGENTA);canvas.pushSprite(0,0);
            const auto blank=framebuffer();
            drawSceneSwatch(canvas,8,66,expectedSceneIds[scene],night);canvas.pushSprite(0,0);
            const auto actual=framebuffer();
            bool bounded=true;
            for(int y=0;y<240;++y) for(int x=0;x<320;++x)
                if((x<8 || x>=136 || y<66 || y>=146) && actual[y*320+x]!=blank[y*320+x]) bounded=false;
            require(bounded,"both lighting modes leave every pixel outside the 128x80 postcard untouched");
            auto postcard=crop(actual,8,66,128,80);
            for(const auto& previous:postcards[night])
                require(differences(previous,postcard)>100,"each day/night wardrobe postcard is visibly distinct");
            if(night)
                require(differences(postcards[0][scene],postcard)>100,"all ten wardrobe postcards visibly change at night");
            postcards[night].push_back(std::move(postcard));
            draftScene=expectedSceneIds[scene];wardrobeSlot=SCENE_TAB;
            drawWardrobeScreen();
            require(crop(framebuffer(),8,66,128,80)==postcards[night][scene],
                    "the real wardrobe preview uses the same RTC lighting as the living-room window");
            if(draftScene==100)
                screenshot(root/L"screenshots"/(night?L"test-shanghai-picker-night.png":L"test-shanghai-picker-day.png"));
        }
    }
    saveImage(lightingSheet,640,240*10,root/L"screenshots"/L"test-home-day-night.png");
    HDC shanghaiPair=CreateCompatibleDC(M5.Display.dc());
    HBITMAP shanghaiBitmap=CreateCompatibleBitmap(M5.Display.dc(),640,240);
    auto oldShanghai=SelectObject(shanghaiPair,shanghaiBitmap);
    BitBlt(shanghaiPair,0,0,640,240,lightingSheet,0,9*240,SRCCOPY);
    saveImage(shanghaiPair,640,240,root/L"screenshots"/L"test-shanghai-day-night.png");
    SelectObject(shanghaiPair,oldShanghai);DeleteObject(shanghaiBitmap);DeleteDC(shanghaiPair);
    SelectObject(lightingSheet,oldLighting);DeleteObject(lightingBitmap);DeleteDC(lightingSheet);

    auto verifyClockViews=[&](bool night) {
        homeScene=100;draftScene=100;wardrobeSlot=SCENE_TAB;speechUntil=millis();
        drawIdleScreen();
        require(crop(framebuffer(),96,44,112,22)==crop(backgrounds[night][9],96,44,112,22),
                "the living-room window follows the exact RTC boundary and invalid-clock fallback");
        drawWardrobeScreen();
        require(crop(framebuffer(),8,66,128,80)==postcards[night][9],
                "the wardrobe preview remains synchronized at RTC boundaries and invalid-clock fallback");
    };
    for(bool dusk:{false,true}) {
        setWindowClock(dusk?17:5,59,59);
        require(currentWindowNight()==!dusk && clockSecondOfDay==(dusk?64799u:21599u),
                dusk?"17:59:59 is still daytime":"05:59:59 is still nighttime");
        verifyClockViews(!dusk);
        sim::elapsed+=999;
        require(currentWindowNight()==!dusk,"the cached RTC lighting remains valid within its one-second read interval");
        sim::elapsed+=1;
        require(currentWindowNight()==dusk && clockSecondOfDay==(dusk?64800u:21600u),
                dusk?"18:00:00 changes to nighttime":"06:00:00 changes to daytime");
        verifyClockViews(dusk);
    }
    setWindowClock(23);M5.Rtc.voltageLow=true;
    require(!currentWindowNight() && clockDate==0,"an untrusted low-voltage RTC falls back to daytime, not midnight");
    verifyClockViews(false);
    M5.Rtc.voltageLow=false;sim::elapsed+=1000;
    require(currentWindowNight(),"restoring RTC trust recovers the actual nighttime without restarting");
    verifyClockViews(true);
    setWindowClock(0,0,0,2019);
    require(!currentWindowNight() && clockDate==0,"an out-of-range RTC date also falls back to daytime");
    verifyClockViews(false);
    require(preferences()==beforePreferences,
            "day/night rendering, RTC rollovers and previews do not create or rewrite any preference file");
    require(!prefs.isKey("home_scene"),"automatic lighting never invents a saved scene or migration flag");

    M5.Rtc=savedRtc;sim::elapsed=savedMs;homeScene=savedScene;draftScene=savedDraft;
    wardrobeSlot=savedSlot;speechUntil=savedSpeechUntil;refreshCalendarClock(true);
}
