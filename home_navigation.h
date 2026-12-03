#pragma once
void homeAction(int btn) {
    if(btn==1 && !studyUnlocked(5)) {
        say("游乐园还没开门|累计学习5分钟解锁");queueSfx(SFX_LOCKED);return;
    }
    switchTo(btn==0?STATE_HOME_TOOLS:btn==1?STATE_PLAY:STATE_ROOMS);
    playSfx(SFX_MENU);
}
static const GameState pickerRoutes[]={STATE_FEED,STATE_STUDY,STATE_BATH,STATE_SLEEP,STATE_WARDROBE,STATE_PROFILE,STATE_MUSIC,STATE_QUESTS};
static const char* pickerNames[]={"厨房","书房","浴室","卧室","装扮","档案","唱歌","每日任务"};
void drawHomePicker() {
    const bool rooms=currentState==STATE_ROOMS;
    canvas.fillScreen(0xF733);canvas.setTextSize(1);
    canvas.fillRect(0,0,320,35,0x41E8);leisureText(12,8,rooms?"小猪婷家 · 切换房间":"客厅 · 生活手册",0xFF79);
    const uint16_t accent[]={0xBBAB,0x54AD,0x65B5,0x9396};
    for(int i=0;i<4;++i) {
        int dest=i+(rooms?0:4),x=9+(i%2)*154,y=46+(i/2)*62;
        canvas.fillRoundRect(x+1,y+2,148,55,6,0xBD50);canvas.fillRoundRect(x,y,148,55,6,0xFFFC);
        canvas.fillRoundRect(x+7,y+7,31,40,5,accent[i]);
        int cx=x+22,cy=y+27;
        if(dest==0) { // saucepan
            canvas.fillRoundRect(cx-10,cy-4,19,13,4,0xFF78);canvas.fillRect(cx+8,cy-3,6,3,WHITE);
            canvas.drawFastHLine(cx-10,cy-7,20,WHITE);canvas.fillRect(cx-2,cy-10,4,3,WHITE);
        } else if(dest==1 || dest==5 || dest==7) {
            canvas.fillRoundRect(cx-11,cy-9,10,18,2,0xFF78);canvas.fillRoundRect(cx,cy-9,11,18,2,WHITE);
            for(int j=0;j<3;++j) canvas.drawFastHLine(cx+2,cy-5+j*4,6,accent[i]);
        } else if(dest==2) {
            canvas.fillRoundRect(cx-12,cy,24,9,4,WHITE);canvas.fillCircle(cx-6,cy-4,4,0xDFFF);
            canvas.drawCircle(cx+4,cy-8,3,WHITE);canvas.fillRect(cx-8,cy+8,3,3,WHITE);canvas.fillRect(cx+6,cy+8,3,3,WHITE);
        } else if(dest==3) {
            canvas.fillRect(cx-12,cy+1,24,6,WHITE);canvas.fillRect(cx-12,cy-7,3,17,WHITE);
            canvas.fillRoundRect(cx-7,cy-4,6,5,2,0xFFF3);canvas.fillRect(cx,cy-3,12,5,0xFED8);canvas.fillRect(cx+9,cy+6,3,4,WHITE);
        } else if(dest==6) {
            canvas.fillRect(cx+4,cy-10,3,17,WHITE);canvas.fillRect(cx+6,cy-10,6,4,WHITE);
            canvas.fillEllipse(cx,cy+6,6,4,WHITE);
        } else {
            canvas.fillTriangle(cx,cy,cx-11,cy-8,cx-11,cy+8,0xFFB5);canvas.fillTriangle(cx,cy,cx+11,cy-8,cx+11,cy+8,0xFFB5);
            canvas.fillCircle(cx,cy,3,WHITE);
        }
        const bool locked=dest==7&&!studyUnlocked(15);
        leisureText(x+45,y+(locked?5:18),pickerNames[dest],0x3926);
        if(locked) leisureText(x+45,y+28,"需学习15分钟",0x52C9);
    }
    canvas.fillRoundRect(117,178,86,28,7,0x41E8);leisureText(140,184,"回客厅",WHITE);
    canvas.pushSprite(0,0);
}
void updateHomePicker() {
    const bool rooms=currentState==STATE_ROOMS;
    int b=leisureButton();
    if(b==1) {switchTo(STATE_IDLE);return;}
    const auto& t=M5.Touch.getDetail(0);
    if(leisurePress()) {
        for(int i=0;i<4;++i) {
            int x=9+(i%2)*154,y=46+(i/2)*62;
            if(t.x<x || t.x>=x+148 || t.y<y || t.y>=y+55) continue;
            int dest=i+(rooms?0:4);
            if(dest==7 && !studyUnlocked(15)) {playSfx(SFX_LOCKED);return;}
            switchTo(pickerRoutes[dest]);playSfx(pickerRoutes[dest]==STATE_SLEEP?SFX_SLEEP:SFX_MENU);return;
        }
    }
    if(needRedraw) {drawHomePicker();needRedraw=false;}
}
