#pragma once
// Included after the home screen/drawing/save helpers in Pig_Ting.ino.
// One temporary scene, no equipment mutation and no new persistent save schema.

enum BathPhase { BATH_ENTER,BATH_STEAM,BATH_SCRUB,BATH_RINSE,BATH_DRY,BATH_DONE,BATH_LEAVE };
enum BathAnimation { BATH_DUCK_PARADE,BATH_SPLASH_HOP,BATH_STAR_SOAK,BATH_ANIMATION_COUNT };
struct BathBubble { int8_t x,y; uint8_t radius; };
// Local, short-lived soap vapour. A fixed pool is cheaper than another sprite
// and never shares the broad clothing-change steam animation.
struct BathSoapMist {
    int8_t x,y,drift;
    uint8_t radius,seed;
    unsigned long born;
    uint16_t lifetime;
};
const int BATH_PIG_X=160,BATH_PIG_Y=96;
const int BATH_COVERAGE_TARGET=24,BATH_MAX_BUBBLES=72;
const int BATH_MAX_SOAP_MIST=16;
BathPhase bathPhase=BATH_ENTER;
BathAnimation bathAnimation=BATH_DUCK_PARADE;
int bathPreviousAnimation=-1,bathAnimationSeed=0;
BathBubble bathBubbles[BATH_MAX_BUBBLES]={};
BathSoapMist bathSoapMists[BATH_MAX_SOAP_MIST]={};
int bathCoverage=0,bathBubbleCount=0,bathNextBubble=0,bathRubPixels=0,bathBreathY=0;
int bathNextSoapMist=0,bathSoapMistEmitted=0,bathMistDabCount=0,bathRinseMistProcessed=0;
unsigned long bathPhaseStarted=0,bathLastRubAt=0;
int bathCleanBudget=0,bathCleanGained=0;
int bathLastRubX=0,bathLastRubY=0;
int bathLeaveClothingAlpha=0;
bool bathDragging=false,bathStrokeActive=false,bathTouchHeld=false;
bool bathRewarded=false,bathFinished=false,bathLeaveWasDressed=false;

int bathTotalCoverage() { return bathCoverage; }
unsigned long bathPhaseElapsed() { return millis()-bathPhaseStarted; }
int bathLiveSoapMistCount() {
    int count=0;
    const unsigned long now=millis();
    for(const auto& puff:bathSoapMists)
        if(puff.lifetime && now-puff.born<puff.lifetime) ++count;
    return count;
}
void bathEmitSoapMist(int x,int y,bool rinsing,unsigned long born) {
    BathSoapMist& puff=bathSoapMists[bathNextSoapMist];
    puff.x=x-BATH_PIG_X;puff.y=y-BATH_PIG_Y-bathBreathY;
    int side=x<BATH_PIG_X ? -1 : x>BATH_PIG_X ? 1 : (bathSoapMistEmitted%2 ? 1 : -1);
    puff.drift=side*(19+(bathSoapMistEmitted+bathAnimationSeed)%9);
    puff.radius=(rinsing ? 12 : 10)+(bathSoapMistEmitted+bathAnimationSeed)%4;
    puff.seed=(bathSoapMistEmitted*37+bathAnimationSeed)%251;
    puff.born=born;puff.lifetime=rinsing ? 1060 : 940;
    bathNextSoapMist=(bathNextSoapMist+1)%BATH_MAX_SOAP_MIST;
    ++bathSoapMistEmitted;
}
int bathClothingAlpha() {
    unsigned long elapsed=bathPhaseElapsed();
    if(bathPhase==BATH_ENTER) return 255;
    if(bathPhase==BATH_STEAM) {
        float p=constrain(((float)elapsed-80)/320.0f,0.0f,1.0f);
        return (int)(255*(1-p*p*(3-2*p)));
    }
    if(bathPhase==BATH_LEAVE) {
        float p=constrain(((float)elapsed-150)/330.0f,0.0f,1.0f);
        return bathLeaveClothingAlpha+(int)((255-bathLeaveClothingAlpha)*p*p*(3-2*p));
    }
    return 0;
}
bool bathWearingCostumes() { return bathClothingAlpha()>0; }
void bathSetPhase(BathPhase phase) {
    bathPhase=phase;bathPhaseStarted=millis();
    bathDragging=false;bathStrokeActive=false;bathBreathY=0;
    bathTouchHeld=M5.Touch.getCount()>0;
    if(phase==BATH_RINSE) bathRinseMistProcessed=0;
}
void startBath() {
    bathCoverage=0;bathBubbleCount=0;bathNextBubble=0;bathRubPixels=0;
    bathNextSoapMist=0;bathSoapMistEmitted=0;bathMistDabCount=0;bathRinseMistProcessed=0;
    for(auto& puff:bathSoapMists) puff.lifetime=0;
    // Sample uniformly from the other visits, rather than retrying a random
    // draw or alternating a fixed sequence. No save data or equipped IDs change.
    int choice=random(bathPreviousAnimation<0 ? BATH_ANIMATION_COUNT : BATH_ANIMATION_COUNT-1);
    if(bathPreviousAnimation>=0 && choice>=bathPreviousAnimation) ++choice;
    bathAnimation=(BathAnimation)choice;bathPreviousAnimation=choice;
    bathAnimationSeed=random(628);
    bathCleanBudget=min(30,100-constrain(pet.clean,0,100));
    bathCleanGained=0;bathRewarded=false;bathFinished=false;
    bathLeaveWasDressed=false;bathLeaveClothingAlpha=0;bathLastRubAt=millis();
    bathSetPhase(BATH_ENTER);
}
void bathBeginLeave() {
    if(bathPhase==BATH_LEAVE) return;
    bathLeaveClothingAlpha=bathClothingAlpha();
    bathLeaveWasDressed=bathLeaveClothingAlpha==255;
    bathSetPhase(BATH_LEAVE);
}
void bathApplyCoverage() {
    if(bathPhase!=BATH_SCRUB || bathCoverage>=BATH_COVERAGE_TARGET) return;
    // Soap is visual progress only. Until the rinse finishes, leaving the
    // room must not grant cleanliness or completion rewards.
    ++bathCoverage;
}
bool bathPigContains(int x,int y) {
    // These are the naked pig's outline rectangles in drawPixelPig's 4px grid,
    // not circular targets or a bounding box. Exclude the foreground tub rim,
    // shadow and decorative heart, so blank/UI/duck touches never earn soap.
    if(y>=136) return false;
    int px=x-BATH_PIG_X,py=y-BATH_PIG_Y-bathBreathY;
    static const int8_t outline[][4]={
        {-8,-10,5,5},{3,-10,5,5},{-8,-7,16,9},{-7,-8,14,11},
        {-6,3,12,7},{-7,5,14,4},{-5,9,3,3},{2,9,3,3},
        {-9,1,3,5},{6,1,3,5},{8,4,3,1},{10,3,1,3},{9,5,2,1}
    };
    for(const auto& rect:outline) {
        if(px>=rect[0]*4 && px<(rect[0]+rect[2])*4 &&
           py>=rect[1]*4 && py<(rect[1]+rect[3])*4) return true;
    }
    return false;
}
void bathStampBubble(int x,int y) {
    if(!bathPigContains(x,y)) return;
    BathBubble& bubble=bathBubbles[bathNextBubble];
    bubble.x=x-BATH_PIG_X;bubble.y=y-BATH_PIG_Y-bathBreathY;
    // A dab is 19–25 px across on the 320 px screen; its centre still follows
    // the exact touch point. Size is visual only, not extra cleaning progress.
    bubble.radius=9+(bathNextBubble+bathAnimationSeed)%4;
    bathNextBubble=(bathNextBubble+1)%BATH_MAX_BUBBLES;
    bathBubbleCount=min(BATH_MAX_BUBBLES,bathBubbleCount+1);
    // One puff at a fresh dab, then every 12px of real finger travel. Holding
    // still or redrawing the framebuffer cannot keep a cloud generator going.
    if(bathMistDabCount++%3==0) bathEmitSoapMist(x,y,false,millis());
}
void bathRubSegment(int x0,int y0,int x1,int y1) {
    int distance=max(abs(x1-x0),abs(y1-y0));
    if(distance==0) return;
    bool previousInside=bathPigContains(x0,y0);
    // One-pixel hit samples prevent a fast drag from skipping narrow ears or
    // hands; four-pixel paint spacing leaves a continuous trail at the finger.
    for(int step=1;step<=distance;++step) {
        int x=x0+(x1-x0)*step/distance,y=y0+(y1-y0)*step/distance;
        bool inside=bathPigContains(x,y);
        if(inside) {
            if(step%4==0 || step==distance) bathStampBubble(x,y);
            if(previousInside && ++bathRubPixels>=8) {
                bathApplyCoverage();bathRubPixels=0;
            }
        } else bathRubPixels=0;
        previousInside=inside;
    }
}
int bathBreathingOffset() {
    unsigned long still=millis()-bathLastRubAt;
    if(!bathDragging || still<350) return 0;
    return -(int)((1.0f-cosf((still-350)/300.0f))*2.0f);
}
void bathHandleScrub() {
    const auto& touch=M5.Touch.getDetail(0);
    if(ignoreTouchUntilRelease || millis()<=btnCooldown) {
        bathDragging=false;bathStrokeActive=false;bathTouchHeld=touch.isPressed();return;
    }
    if(touch.wasReleased() || M5.Touch.getCount()==0) {
        bathDragging=false;bathStrokeActive=false;bathTouchHeld=false;return;
    }
    if(touch.wasPressed() && !bathTouchHeld) {
        bathTouchHeld=true;
        bathStrokeActive=bathPigContains(touch.x,touch.y);bathDragging=bathStrokeActive;
        bathLastRubX=touch.x;bathLastRubY=touch.y;bathLastRubAt=millis();
        bathRubPixels=0;bathMistDabCount=0;
        if(bathDragging) {bathStampBubble(touch.x,touch.y);bathApplyCoverage();}
    } else if(bathStrokeActive && touch.isPressed()) {
        int dx=touch.x-bathLastRubX,dy=touch.y-bathLastRubY;
        if(dx || dy) {
            bathRubSegment(bathLastRubX,bathLastRubY,touch.x,touch.y);
            bathLastRubX=touch.x;bathLastRubY=touch.y;bathLastRubAt=millis();
            bathDragging=bathPigContains(touch.x,touch.y);
        }
    }
}

void bathUpdateRinseMist() {
    if(bathPhase!=BATH_RINSE || !bathBubbleCount) return;
    const int percent=(int)(min(1600UL,bathPhaseElapsed())*100UL/1600UL);
    const int removed=bathBubbleCount-bathBubbleCount*(100-percent)/100;
    // Remove the same newest-first bubbles as bathDrawBubbles. Use their true
    // removal times, so a slow frame catches up without creating fresh clouds
    // on every repaint or spraying indefinitely from a stationary shower.
    while(bathRinseMistProcessed<removed) {
        const int index=(bathNextBubble-1-bathRinseMistProcessed+BATH_MAX_BUBBLES)%BATH_MAX_BUBBLES;
        if(bathRinseMistProcessed%3==0) {
            const BathBubble& bubble=bathBubbles[index];
            const unsigned long born=bathPhaseStarted+(bathRinseMistProcessed*100/bathBubbleCount+1)*16UL;
            bathEmitSoapMist(BATH_PIG_X+bubble.x,BATH_PIG_Y+bathBreathY+bubble.y,true,born);
        }
        ++bathRinseMistProcessed;
    }
}
void bathFinishRinse() {
    if(bathFinished) return;
    bathFinished=true;
    // Rinsing commits the visit once, capped by both the opening budget and
    // the remaining space now. A full-clean replay has a zero opening budget.
    bathCleanGained=min(bathCleanBudget,max(0,100-pet.clean));
    if(bathCleanGained>0) {
        pet.clean+=bathCleanGained;
        saveGame();
    }
}
void bathSettleFinishedVisit() {
    if(bathRewarded) return;
    bathRewarded=true;
    // Completion bonuses wait until the exit animation is over so queued
    // level-up/quest events cannot interrupt the dressing transition.
    if(bathFinished && bathCleanGained>=5) {
        pet.happiness=min(100,pet.happiness+3);
        pet.energy=max(0,pet.energy-2);
        ++pet.totalInteracts;
        pet.lastInteractTime=millis();
        updateQuestProgress(QUEST_INTERACT,1);
        gainExp(5);
        saveGame();
    }
}
int bathButton() {
    int button=checkButton(); // Also consumes a held touch from the home page.
    if(ignoreTouchUntilRelease || millis()<=btnCooldown) return -1;
    if(M5.BtnA.wasClicked()) return 0;
    if(M5.BtnB.wasClicked()) return 1;
    return button==2 ? -1 : button;
}
void bathText(int x,int y,const char* text,uint16_t color=0x4AAB) {
    canvas.setTextColor(color);canvas.setCursor(x,y);canvas.print(text);
}
void bathDrawFadingCostumes(int cx,int cy,int alpha) {
    if(alpha<=0) return;
    // Fade every equipped pixel, including the widest hat/bow tips, rather
    // than relying on an opaque mask or switching the garment off in one frame.
    for(int slot:{1,2,0}) {
        const auto* item=findCostume(equippedCostumes[slot],slot);
        if(!item) continue;
        for(uint16_t i=0;i<item->count;++i) {
            const auto& p=item->pixels[i];
            int x=cx+p.x*4,width=p.w*4;
            for(int row=0;row<p.h*4;row+=4) {
                int y=cy+p.y*4+row,height=min(4,p.h*4-row);
                // The normal renderer puts the head over the top of a shirt.
                // Preserve that layering during the local costume crossfade.
                if(slot==1 && y>=cy+4 && y<cy+12) {
                    int left=cx-(y<cy+8 ? 32 : 28),right=cx+(y<cy+8 ? 32 : 28);
                    if(x<left) canvas.fillRectAlpha(x,y,min(width,left-x),height,(uint8_t)alpha,p.color);
                    if(x+width>right) canvas.fillRectAlpha(max(x,right),y,x+width-max(x,right),height,(uint8_t)alpha,p.color);
                } else canvas.fillRectAlpha(x,y,width,height,(uint8_t)alpha,p.color);
            }
        }
        if(slot==1) {
            // Happy mouth is also above the outfit in drawPixelPig.
            canvas.fillRect(cx-12,cy+16,4,4,0x8208);
            canvas.fillRect(cx-8,cy+20,16,4,0x8208);
            canvas.fillRect(cx+8,cy+16,4,4,0x8208);
        }
    }
}
void bathDrawRoom() {
    canvas.setTextSize(1);
    canvas.fillScreen(0xEFFF);
    canvas.fillRect(0,28,320,127,0xD77D);
    for(int x=0;x<320;x+=32) canvas.drawFastVLine(x,29,126,0xC6DA);
    for(int y=29;y<155;y+=31) canvas.drawFastHLine(0,y,320,0xC6DA);
    canvas.fillRect(0,155,320,85,0xC6D7);
    canvas.fillRect(0,0,320,27,0xFFFF);
    bathText(10,6,"小猪婷 · 泡泡浴室",0x924C);
    // Window, a hanging towel, and a little soap dish. Keep the progress
    // column clear of decoration.
    canvas.fillRoundRect(244,42,61,49,7,0x8D39);
    canvas.fillRoundRect(249,47,51,39,4,0xB77F);
    canvas.fillCircle(287,57,7,0xFFE7);
    canvas.fillRect(272,47,3,39,0xFFFF);canvas.fillRect(249,65,51,3,0xFFFF);
    canvas.drawFastHLine(244,98,60,0x7C75);
    canvas.fillRoundRect(253,101,23,35,3,0xFBD6);
    canvas.fillRect(257,107,3,21,0xFF1B);canvas.fillRect(269,107,3,21,0xFF1B);
    canvas.fillRoundRect(277,132,27,10,4,0x9D9A);
    canvas.fillRoundRect(281,125,19,9,3,0xFFF0);
    canvas.fillRect(286,127,8,2,WHITE);
    // Back rim sits behind the pig; the front rim is drawn after it.
    canvas.fillRoundRect(77,119,166,40,16,0x8DDB);
    canvas.fillEllipse(160,128,78,14,0x7DDB);
    canvas.fillEllipse(160,126,70,10,0xB7FF);
    for(int i=0;i<3;++i) {
        int x=99+i*43+(millis()/180+i*3)%9;
        canvas.drawLine(x,130,x+14,130,0xEFFF);
    }
}
void bathDrawFrontTub() {
    canvas.fillRoundRect(77,136,166,23,10,0xFFDF);
    canvas.fillRect(87,136,146,7,WHITE);
    canvas.drawFastHLine(92,153,137,0xBDDA);
    canvas.fillRoundRect(92,156,14,6,3,0x7C96);
    canvas.fillRoundRect(215,156,14,6,3,0x7C96);
    // Each visit has its own water-side choreography, independent of the pig.
    float wave=millis()/650.0f+bathAnimationSeed/100.0f;
    int duckX=bathAnimation==BATH_SPLASH_HOP ? 101 : 219;
    if(bathAnimation==BATH_DUCK_PARADE) duckX+=(int)(sinf(wave)*10);
    int dy=(int)(sinf(wave*1.6f)*2);
    canvas.fillEllipse(duckX,134+dy,10,6,0xFFE7);
    canvas.fillCircle(duckX+3,127+dy,6,0xFFE7);
    canvas.fillRect(duckX+7,128+dy,7,3,0xFCE5);
    canvas.fillRect(duckX+2,125+dy,2,2,0x6A88);
    canvas.drawLine(duckX-5,133+dy,duckX,131+dy,0xF6A6);
}
void bathDrawBubbles(int rinsePercent=0) {
    int visible=bathBubbleCount*(100-rinsePercent)/100;
    for(int i=0;i<visible;++i) {
        // Paint locations are finger samples in pig-local coordinates, so the
        // trail stays on the skin when a held touch makes the pig breathe.
        int index=(bathNextBubble-bathBubbleCount+i+BATH_MAX_BUBBLES)%BATH_MAX_BUBBLES;
        const BathBubble& bubble=bathBubbles[index];
        int x=BATH_PIG_X+bubble.x,y=BATH_PIG_Y+bathBreathY+bubble.y;
        int radius=max(1,bubble.radius*(100-rinsePercent)/100);
        canvas.fillCircle(x,y,radius,0xEFFF);
        canvas.drawCircle(x,y,radius,0xB75E);
        int glint=radius/3;
        canvas.fillCircle(x-glint,y-glint,max(1,radius/3),WHITE);
        if(radius>=5) canvas.drawFastHLine(x+1,y+radius-2,2,0xCF9F);
    }
}
void bathDrawStar(int x,int y,int radius,uint16_t color) {
    canvas.drawLine(x-radius,y,x+radius,y,color);
    canvas.drawLine(x,y-radius,x,y+radius,color);
    canvas.drawLine(x-radius/2,y-radius/2,x+radius/2,y+radius/2,color);
    canvas.drawLine(x-radius/2,y+radius/2,x+radius/2,y-radius/2,color);
}
void bathDrawWaterPlay() {
    if(bathAnimation==BATH_DUCK_PARADE) {
        int x=219+(int)(sinf(millis()/650.0f+bathAnimationSeed/100.0f)*10);
        canvas.drawCircle(x-9,129,10+(millis()/160)%5,0xDFFF);
        canvas.drawLine(x-16,131,x-7,131,WHITE);
    } else if(bathAnimation==BATH_SPLASH_HOP) {
        for(int i=0;i<6;++i) {
            float p=((millis()/3+bathAnimationSeed+i*113)%720)/720.0f;
            int side=i%2 ? 1 : -1;
            int x=160+side*(43+(int)(p*20));
            int y=132-(int)(sinf(p*3.14159265f)*(18+i%3*6));
            canvas.fillEllipse(x,y,2,3,0xA6DF);
            canvas.drawPixel(x,y-1,WHITE);
        }
    } else {
        for(int i=0;i<5;++i) {
            int y=127-(millis()/45+bathAnimationSeed+i*21)%79;
            int x=(i%2 ? 214 : 107)+(int)(sinf(millis()/550.0f+i)*6);
            canvas.drawCircle(x,y,5+i%3,0xEFFF);
            bathDrawStar(x,y,2+i%2,0xFFCE);
        }
    }
}
void bathDrawMistEllipse(int cx,int cy,int rx,int ry,int density,float phase,uint16_t color,bool local=false) {
    if(rx<1 || ry<1 || density<1) return;
    // Three nested alpha bands per 4px scanline approximate a radial falloff
    // without another framebuffer. Only ~45 small alpha spans per large puff.
    for(int row=-ry;row<ry;row+=4) {
        int height=min(4,ry-row);
        float y=(row+height*0.5f)/ry;
        float falloff=max(0.0f,1.0f-y*y);
        int half=(int)(rx*sqrtf(falloff));
        int alpha=(int)(density*falloff);
        if(half<1 || alpha<3) continue;
        int x=cx+(int)(sinf(y*3.0f+phase)*(local ? 3 : 6));
        auto span=[&](int width,int opacity) {
            int left=x-width,right=x+width+1,top=cy+row,bottom=top+height;
            if(local) {
                // Keep the header, progress and buttons crisp even when soap is
                // dabbed on the very top of an ear or the edge of a hoof.
                left=max(85,left);right=min(238,right);
                top=max(30,top);bottom=min(170,bottom);
            }
            if(right>left && bottom>top)
                canvas.fillRectAlpha(left,top,right-left,bottom-top,(uint8_t)opacity,color);
        };
        span(half,alpha/5);
        int middle=max(1,half*3/4),inner=max(1,half*2/5);
        span(middle,alpha*3/8);
        span(inner,alpha/2);
    }
}
void bathDrawSoapMist() {
    const unsigned long now=millis();
    for(const auto& puff:bathSoapMists) {
        const unsigned long age=now-puff.born;
        if(!puff.lifetime || age>=puff.lifetime) continue;
        const float p=age/(float)puff.lifetime;
        const float spread=p*p*(3.0f-2.0f*p);
        const float arrive=min(1.0f,age/90.0f);
        const float phase=puff.seed*0.025f+p*2.4f;
        const int x=BATH_PIG_X+puff.x+(int)(puff.drift*spread+sinf(phase)*p*3);
        const int y=BATH_PIG_Y+bathBreathY+puff.y-(int)(spread*19);
        const int rx=puff.radius+(int)(spread*15),ry=5+(int)(spread*13);
        const int density=(int)((puff.lifetime>1000 ? 90 : 78)*arrive*(1.0f-p));
        // One gently widening, feathered puff per event. Lifetime is absolute:
        // drawing has no side effects and the last wisps disappear completely.
        bathDrawMistEllipse(x,y,rx,ry,density,phase,0xF7FF,true);
    }
}
void bathDrawSteam(int cover) {
    if(cover<=0) return;
    cover=min(100,cover);
    float time=millis()/900.0f+bathAnimationSeed/100.0f;
    // Broad offset ribbons make an asymmetric S-shaped flow across the room,
    // not a vertical white plug. Cool lowlights stay below pale highlights;
    // all layers remain translucent because the clothes fade independently.
    static const int8_t puffs[][4]={
        {-11,21,98,23},{-18,-34,76,20},{14,-13,91,21},
        {-18,9,83,19},{16,31,82,17}
    };
    static const uint16_t colors[]={0xC6FB,0xE7FE,0xF7FF,0xEFFF,0xE7FE};
    for(int i=0;i<5;++i) {
        float phase=time+i*1.7f;
        int drift=(int)(sinf(phase)*7),lift=(int)(cosf(phase*0.8f)*3);
        int density=(int)(((i==0 ? 103 : 175)+sinf(phase)*22)*cover/100);
        float spread=0.55f+cover*0.0045f;
        bathDrawMistEllipse(160+puffs[i][0]+drift,96+puffs[i][1]-lift,
                            (int)(puffs[i][2]*spread),(int)(puffs[i][3]*spread),density,phase,colors[i]);
    }
    // Four separate curling streams rise at different speeds. They taper into
    // the tiles rather than ending in hard circles or a shared cloud outline.
    for(int i=0;i<4;++i) {
        int lift=(millis()/(72+i*9)+bathAnimationSeed+i*19)%43;
        for(int row=0;row<48;row+=4) {
            float p=row/48.0f;
            int y=128-lift-row;
            if(y<31) continue;
            int x=100+i*39+(int)(sinf(time+i+p*6.3f)*10)+(int)((i%2 ? 1 : -1)*p*7);
            int half=max(1,(int)((1.0f-p)*8));
            int alpha=(int)((1.0f-p)*(73-lift/2)*cover/100);
            canvas.fillRectAlpha(x-half,y,half*2+1,4,(uint8_t)(alpha/4),0xE7FE);
            canvas.fillRectAlpha(x-half/2,y,half+1,4,(uint8_t)alpha,0xF7FF);
        }
    }
}
void bathDrawProgress() {
    bathText(9,130,"揉洗进度",0x5B6D);
    canvas.setTextColor(0x348A);canvas.setCursor(17,147);
    canvas.printf("%d%%",bathCoverage*100/BATH_COVERAGE_TARGET);
    int coverage=bathTotalCoverage();
    canvas.fillRoundRect(106,31,112,9,4,WHITE);
    if(coverage) canvas.fillRoundRect(106,31,112*coverage/BATH_COVERAGE_TARGET,9,4,0x66B4);
}
void drawBathScreen() {
    int button=bathButton();
    if(button==1) bathBeginLeave();
    bathUpdateRinseMist();
    unsigned long elapsed=bathPhaseElapsed();
    if(bathPhase==BATH_ENTER && elapsed>=1200) {
        bathSetPhase(BATH_STEAM);
    } else if(bathPhase==BATH_STEAM && elapsed>=1000) {
        bathSetPhase(BATH_SCRUB);
    } else if(bathPhase==BATH_RINSE && elapsed>=1600) {
        bathFinishRinse();
        bathSetPhase(BATH_DRY);
    } else if(bathPhase==BATH_DRY && elapsed>=900) {
        bathSetPhase(BATH_DONE);
    } else if(bathPhase==BATH_LEAVE && elapsed>=1100) {
        bathSettleFinishedVisit();
        switchTo(STATE_IDLE);
        return;
    }
    elapsed=bathPhaseElapsed();
    if(bathPhase==BATH_SCRUB) {
        bathBreathY=bathBreathingOffset();
        bathHandleScrub();
        if(button==0 && bathTotalCoverage()==BATH_COVERAGE_TARGET) {
            bathSetPhase(BATH_RINSE);
            playSfx(SFX_CLEAN);
        }
    }
    elapsed=bathPhaseElapsed();

    // The initial framebuffer is the real home, not a different pig drawn in
    // the center. An expanding bubble covers the scene swap, then uncovers the
    // pig jumping smoothly from its existing home coordinates into the tub.
    if(bathPhase==BATH_ENTER && elapsed<300) {
        drawIdleScreen();
        int radius=230*elapsed/300;
        if(radius>0) canvas.fillCircle(160,120,radius,0xEFFF);
        canvas.pushSprite(0,0);
        return;
    }
    bathDrawRoom();
    bathDrawWaterPlay();
    int cx=BATH_PIG_X,cy=BATH_PIG_Y+bathBreathY;
    if(bathPhase==BATH_ENTER) {
        float p=constrain((elapsed-300)/900.0f,0.0f,1.0f);
        cx=HOME_PIG_X+(BATH_PIG_X-HOME_PIG_X)*p;
        int height=(int)(sinf(p*3.14159265f)*31);
        if(bathAnimation==BATH_SPLASH_HOP) {
            cx+=(int)(sinf(p*6.2831853f)*8);
            height=(int)(fabsf(sinf(p*6.2831853f))*23+sinf(p*3.14159265f)*8);
        } else if(bathAnimation==BATH_STAR_SOAK) {
            cx+=(int)(sinf(p*3.14159265f)*18);
            height=(int)(sinf(p*3.14159265f)*21);
        }
        cy=HOME_PIG_Y+(BATH_PIG_Y-HOME_PIG_Y)*p-height;
    } else if(bathPhase==BATH_LEAVE && elapsed>=700) {
        float p=constrain((elapsed-700)/400.0f,0.0f,1.0f);
        cx=BATH_PIG_X+(HOME_PIG_X-BATH_PIG_X)*p;
        cy=BATH_PIG_Y+(HOME_PIG_Y-BATH_PIG_Y)*p-(int)(sinf(p*3.14159265f)*25);
    } else if(bathPhase==BATH_DRY) {
        cx+=(int)(sinf(elapsed/75.0f)*(bathAnimation==BATH_SPLASH_HOP ? 5 : 3));
        if(bathAnimation==BATH_STAR_SOAK) cy-=(int)(fabsf(sinf(elapsed/200.0f))*3);
    }
    PigPose pose=(bathDragging || bathPhase==BATH_DONE) ? PIG_PETTED : PIG_INTRO;
    bool fadingClothes=bathPhase==BATH_STEAM || bathPhase==BATH_LEAVE;
    drawPixelPig(canvas,cx,cy,MOOD_HAPPY,pose,!fadingClothes && bathWearingCostumes());
    if(fadingClothes) bathDrawFadingCostumes(cx,cy,bathClothingAlpha());
    if(bathPhase==BATH_SCRUB || bathPhase==BATH_RINSE)
        bathDrawBubbles(bathPhase==BATH_RINSE ? min(100,(int)(elapsed*100/1600)) : 0);
    if(bathPhase==BATH_RINSE) {
        // A hand shower and moving droplets; no synthetic water-noise loop.
        canvas.drawLine(208,35,220,27,0x7C75);
        canvas.fillRoundRect(197,32,23,8,3,0xA597);
        for(int i=0;i<8;++i) {
            int x=129+i*10,y=43+(elapsed/5+i*13)%88;
            canvas.drawLine(x,y,x-3,y+7,0x65FB);
        }
    }
    if(bathPhase==BATH_DRY) {
        int tx=cx-22+(int)(sinf(elapsed/160.0f)*8);
        canvas.fillRoundRect(tx,106,46,22,5,0xFFE8);
        canvas.drawFastHLine(tx+5,112,35,0xF5D1);
        canvas.drawFastHLine(tx+5,122,35,0xF5D1);
    }
    bathDrawFrontTub();
    if(bathPhase==BATH_SCRUB || bathPhase==BATH_RINSE || bathPhase==BATH_DRY || bathPhase==BATH_DONE)
        bathDrawSoapMist();
    if(bathPhase==BATH_STEAM) {
        int cover=elapsed<250 ? elapsed*100/250 : elapsed<=750 ? 100 : (1000-elapsed)*100/250;
        bathDrawSteam(cover);
    } else if(bathPhase==BATH_LEAVE && elapsed<700) {
        int cover=elapsed<200 ? elapsed*100/200 : elapsed<=500 ? 100 : (700-elapsed)*100/200;
        bathDrawSteam(cover);
    }
    if(bathPhase==BATH_SCRUB || bathPhase==BATH_RINSE || bathPhase==BATH_DRY || bathPhase==BATH_DONE)
        bathDrawProgress();
    if(bathPhase==BATH_SCRUB && bathDragging) {
        const auto& touch=M5.Touch.getDetail(0);
        int pulse=(int)((sinf((millis()-bathLastRubAt)/260.0f)+1)*1.5f);
        canvas.drawCircle(touch.x,touch.y,5+pulse,WHITE);
        canvas.fillCircle(touch.x,touch.y,1,WHITE);
    }
    if(bathPhase==BATH_DONE) {
        canvas.fillRoundRect(96,31,131,21,5,WHITE);
        canvas.setTextColor(0x348A);canvas.setCursor(103,35);
        canvas.printf("洗香香！清洁 +%d",bathCleanGained);
    }
    drawButtons(bathPhase==BATH_SCRUB ? "冲一冲" : "",bathPhase==BATH_LEAVE ? "穿衣中" : "回家","");
    if(bathPhase==BATH_ENTER && elapsed<550) {
        int radius=230*(550-elapsed)/250;
        if(radius>0) canvas.fillCircle(160,120,radius,0xEFFF);
    }
    canvas.pushSprite(0,0);
}
