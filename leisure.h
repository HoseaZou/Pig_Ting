#pragma once
// Shared by real firmware and desktop: non-blocking kitchen + arcade scenes.
// Included after drawing and event helpers in Pig_Ting.ino.
int leisureButton() {
    int b=checkButton();
    if (ignoreTouchUntilRelease || millis()<=btnCooldown) return -1;
    if (M5.BtnA.wasClicked()) return 0;
    if (M5.BtnB.wasClicked()) return 1;
    if (M5.BtnC.wasClicked()) return 2;
    return b;
}
bool leisurePress() { return !ignoreTouchUntilRelease && millis()>btnCooldown && M5.Touch.getDetail(0).wasPressed(); }
void leisureText(int x,int y,const char* text,uint16_t color=WHITE) {
    canvas.setTextColor(color); canvas.setCursor(x,y); canvas.print(text);
}
void foodIcon(int x,int y,int kind,int r=12) {
    const uint16_t colors[]={0xF9CC,0xFD66,0xB7B6,0xFFD7,0xA3DF,0xFFE6};
    canvas.fillCircle(x,y,r,colors[kind%6]);
    if (kind==0) { // strawberry
        canvas.fillTriangle(x-7,y-r,x+7,y-r,x,y-r+7,0x4DCB);
        for(int i=-1;i<=1;i++) canvas.fillRect(x+i*5-1,y+(i%2)*4,2,3,WHITE);
    } else if (kind==1) {
        canvas.drawLine(x-6,y,x+6,y,0xA308); canvas.drawLine(x-3,y+5,x+5,y+5,0xA308);
    } else if (kind==2) {
        canvas.drawLine(x,y-8,x,y+8,0x346A); canvas.drawLine(x-6,y-2,x+5,y+5,0x346A);
    } else if (kind==3) canvas.fillCircle(x,y,6,0xFDA0);
    else if (kind==4) { canvas.drawCircle(x,y,6,WHITE); canvas.fillCircle(x,y,2,WHITE); }
    else { canvas.fillTriangle(x,y-10,x-8,y+6,x+8,y+6,WHITE); }
}

void openPastryMarket();
void returnToKitchen();
#include "pastry.h"
#include "kitchen_room.h"

enum ArcadeMode { ARCADE_MENU,ARCADE_2048,ARCADE_PAIRS,ARCADE_RESULT };
ArcadeMode arcadeMode=ARCADE_MENU, lastArcadeMode=ARCADE_2048;
int arcadeScore=0,arcadeCombo=0;
uint32_t arcadeBest=0,unsaved2048Best=0;
uint32_t best2048LastTry=0;
const char* const BEST_2048_KEY="best2048_v2";
uint32_t read2048Best() {
    // ESP Preferences does not change an existing key's numeric type.
    if(prefs.isKey(BEST_2048_KEY)) return prefs.getUInt(BEST_2048_KEY,0);
    return prefs.getUShort("best_2048",0);
}
void flush2048Best() {
    if(!unsaved2048Best) return;
    best2048LastTry=millis();
    if(prefs.putUInt(BEST_2048_KEY,unsaved2048Best)==sizeof(uint32_t)) unsaved2048Best=0;
}
void record2048Score() {
    if((uint32_t)arcadeScore<=arcadeBest) return;
    arcadeBest=unsaved2048Best=(uint32_t)arcadeScore;
    flush2048Best(); // Once per new record, not per tile, redraw, or ordinary swipe.
}
bool pairMatched[12], arcadeWon=false;
unsigned long arcadeStart=0;
const char* arcadeMessage="";
void finishArcade(bool win);

int board2048[4][4],moves2048=0,swipeStartX=0,swipeStartY=0;
bool swipeTracking=false,game2048Won=false,game2048Over=false;
const int BOARD_2048_X=8,BOARD_2048_Y=29;
const int TILE_2048_W=72,TILE_2048_H=40,TILE_2048_GAP=4;

int pairCards[12], pairFirst=-1,pairSecond=-1,pairFound=0,pairMoves=0;
unsigned long pairRevealUntil=0,pairMismatchUntil=0;

void add2048Tile() {
    int empty[16],count=0;
    for(int r=0;r<4;r++) for(int c=0;c<4;c++) if(board2048[r][c]==0) empty[count++]=r*4+c;
    if(!count) return;
    int cell=empty[random(0,count)];
    board2048[cell/4][cell%4]=(random(0,10)==0)?4:2;
}
void reset2048() {
    memset(board2048,0,sizeof(board2048));moves2048=0;game2048Won=false;game2048Over=false;
    swipeTracking=false;
    add2048Tile();add2048Tile();arcadeMessage="滑动方块，让相同数字合并";
}
bool canMove2048() {
    for(int r=0;r<4;r++) for(int c=0;c<4;c++) {
        if(board2048[r][c]==0) return true;
        if(c<3 && board2048[r][c]==board2048[r][c+1]) return true;
        if(r<3 && board2048[r][c]==board2048[r+1][c]) return true;
    }
    return false;
}
bool move2048(int dr,int dc) {
    if(game2048Over || (dr==0 && dc==0)) return false;
    int before[4][4];memcpy(before,board2048,sizeof(before));
    for(int line=0;line<4;line++) {
        int v[4]={0,0,0,0},out[4]={0,0,0,0};bool merged[4]={false,false,false,false};int n=0;
        for(int i=0;i<4;i++) {
            int r=dr? (dr>0?3-i:i) : line;
            int c=dr ? line : (dc? (dc>0?3-i:i) : i);
            if(board2048[r][c]) v[n++]=board2048[r][c];
        }
        int w=0;
        for(int i=0;i<n;i++) {
            if(w>0 && out[w-1]==v[i] && !merged[w-1]) {
                out[w-1]*=2;merged[w-1]=true;arcadeScore+=out[w-1];arcadeCombo++;
                if(out[w-1]>=2048) game2048Won=true;
            } else out[w++]=v[i];
        }
        for(int i=0;i<4;i++) {
            int r=dr? (dr>0?3-i:i) : line;
            int c=dr ? line : (dc? (dc>0?3-i:i) : i);
            board2048[r][c]=out[i];
        }
    }
    if(memcmp(before,board2048,sizeof(before))==0) {
        arcadeCombo=0;
        if(!canMove2048()) {game2048Over=true;arcadeMessage="没有可合并的方块了";finishArcade(false);}
        return false;
    }
    pet.lastInteractTime=millis();
    moves2048++;record2048Score();add2048Tile();
    if(game2048Won) {arcadeMessage="2048！小猪婷变聪明啦";finishArcade(true);}
    else if(!canMove2048()) {game2048Over=true;arcadeMessage="没有可合并的方块了";finishArcade(false);}
    return true;
}
void startArcade(ArcadeMode mode) {
    arcadeMode=lastArcadeMode=mode;arcadeScore=0;arcadeCombo=0;arcadeWon=false;
    arcadeStart=millis();arcadeMessage="";
    flush2048Best();
    arcadeBest=mode==ARCADE_2048 ? max(read2048Best(),unsaved2048Best) : prefs.getUShort("best_pairs",0);
    reset2048();pairFirst=pairSecond=-1;pairFound=pairMoves=0;pairMismatchUntil=0;pairRevealUntil=millis()+1500;
    for(int i=0;i<12;i++) {pairCards[i]=i/2;pairMatched[i]=false;}
    for(int i=11;i>0;i--) {int j=random(0,i+1),v=pairCards[i];pairCards[i]=pairCards[j];pairCards[j]=v;}
}
void finishArcade(bool win) {
    if(arcadeMode==ARCADE_RESULT || arcadeMode==ARCADE_MENU) return;
    arcadeWon=win;arcadeMode=ARCADE_RESULT;
    if(lastArcadeMode==ARCADE_2048) flush2048Best();
    else if((uint32_t)arcadeScore>arcadeBest) {arcadeBest=arcadeScore;prefs.putUShort("best_pairs",arcadeBest);}
    if(win) {pushEvent(EVT_PLAY_SUCCESS,min(60,arcadeScore/5));playSfx(SFX_STUDY_DONE);}
    else playSfx(SFX_FULL);
}
void choosePair(int card) {
    if(arcadeMode!=ARCADE_PAIRS || card<0 || card>=12 || pairMatched[card] || card==pairFirst ||
       pairSecond>=0 || (long)(millis()-pairRevealUntil)<0) return;
    pet.lastInteractTime=millis();
    playSfx(SFX_MENU);
    if(pairFirst<0) pairFirst=card;
    else {
        pairSecond=card;pairMoves++;
        if(pairCards[pairFirst]==pairCards[pairSecond]) {
            pairMatched[pairFirst]=pairMatched[pairSecond]=true;pairFound++;arcadeCombo++;
            arcadeScore+=20+arcadeCombo*5;pairFirst=pairSecond=-1;queueSfx(SFX_PLAY);
            if(pairFound==6) {arcadeScore+=max(0,60-(int)((millis()-arcadeStart)/1000));arcadeMessage="全找到了！小脑袋越来越灵啦";finishArcade(true);}
        } else {arcadeCombo=0;pairMismatchUntil=millis()+750;}
    }
}
bool inside2048Board(int x,int y) {
    return x>=BOARD_2048_X && x<BOARD_2048_X+4*(TILE_2048_W+TILE_2048_GAP)-TILE_2048_GAP &&
           y>=BOARD_2048_Y && y<BOARD_2048_Y+4*(TILE_2048_H+TILE_2048_GAP)-TILE_2048_GAP;
}
void update2048(bool pressed) {
    const auto& t=M5.Touch.getDetail(0);
    // A gesture must start in the board; a tap or physical A/C never moves tiles.
    if(pressed && inside2048Board(t.x,t.y)) {swipeStartX=t.x;swipeStartY=t.y;swipeTracking=true;}
    if(swipeTracking && t.wasReleased()) {
        int dx=t.x-swipeStartX,dy=t.y-swipeStartY;swipeTracking=false;
        if(max(abs(dx),abs(dy))>=16) {
            if(abs(dx)>abs(dy)) move2048(0,dx>0?1:-1);
            else move2048(dy>0?1:-1,0);
        }
    }
    if(!t.isPressed()) swipeTracking=false;
}
void draw2048() {
    canvas.setTextColor(WHITE);canvas.setCursor(8,7);canvas.printf("本局 %d",arcadeScore);
    canvas.setTextColor(0xFFE6);canvas.setCursor(105,7);canvas.printf("历史最高分 %lu",(unsigned long)arcadeBest);
    canvas.fillRoundRect(260,3,52,22,5,0x2946);leisureText(272,7,"返回",0xBDF7);
    const uint16_t fills[]={0x2946,0xBDF7,0xFFE6,0xFD20,0xF9A0,0xF986,0xD365,0xA3DF,0x5E5F};
    for(int r=0;r<4;r++) for(int c=0;c<4;c++) {
        int x=BOARD_2048_X+c*(TILE_2048_W+TILE_2048_GAP),y=BOARD_2048_Y+r*(TILE_2048_H+TILE_2048_GAP);
        int v=board2048[r][c],idx=v?1:0;
        while(v>2 && idx<8){v/=2;idx++;}
        canvas.fillRoundRect(x,y,TILE_2048_W,TILE_2048_H,5,fills[idx]);
        if(board2048[r][c]) {
            char text[8];snprintf(text,sizeof(text),"%d",board2048[r][c]);
            canvas.setTextColor(board2048[r][c]>=8?WHITE:BLACK);
            canvas.setTextSize(2);
            int tw=canvas.textWidth(text);canvas.setCursor(x+(TILE_2048_W-tw)/2,y+6);canvas.print(text);
            canvas.setTextSize(1);
        }
    }
}
void drawArcade() {
    if(needRedraw){arcadeMode=ARCADE_MENU;needRedraw=false;}
    const auto& t=M5.Touch.getDetail(0);
    int btn=-1;bool pressed=false;
    if(arcadeMode==ARCADE_2048) {
        // The enlarged board overlaps the old bottom buttons. Never ask their
        // hit detector to interpret a board touch as an A/B/C action.
        if(ignoreTouchUntilRelease) {
            if(M5.Touch.getCount()==0 || t.wasReleased()) ignoreTouchUntilRelease=false;
        } else if(millis()>btnCooldown) {
            pressed=t.wasPressed();
            if(M5.BtnB.wasClicked() || (pressed && t.x>=260 && t.x<312 && t.y>=3 && t.y<25)) btn=1;
        }
    } else {btn=leisureButton();pressed=leisurePress();}
    if(btn==1){switchTo(STATE_IDLE);return;}
    if(arcadeMode==ARCADE_MENU) {
        if(btn==0 || (pressed&&t.x<160&&t.y>=40&&t.y<154)) startArcade(ARCADE_2048);
        else if(btn==2 || (pressed&&t.x>=160&&t.y>=40&&t.y<154)) startArcade(ARCADE_PAIRS);
    } else if(arcadeMode==ARCADE_RESULT) {
        if(btn==0){startArcade(lastArcadeMode);btn=-1;pressed=false;}
        else if(btn==2){arcadeMode=ARCADE_MENU;btn=-1;pressed=false;}
    } else if(arcadeMode==ARCADE_2048) update2048(pressed);
    else if(arcadeMode==ARCADE_PAIRS) {
        if(pairSecond>=0&&(long)(millis()-pairMismatchUntil)>=0) pairFirst=pairSecond=-1;
        if(millis()-arcadeStart>=61500){arcadeMessage="时间到，记住位置再来一次吧";finishArcade(false);}
        else if(pressed&&t.x>=10&&t.x<310&&t.y>=45&&t.y<153) {
            int col=(t.x-10)/76,row=(t.y-45)/37;
            if(col<4&&row<3&&(t.x-10)%76<70&&(t.y-45)%37<32) choosePair(row*4+col);
        }
    }
    canvas.fillScreen(0x10A3);canvas.setTextSize(1);
    if(arcadeMode==ARCADE_MENU) {
        leisureText(8,6,"小猪游乐园",0xFE79);
        canvas.fillRoundRect(9,35,145,115,10,0x2946);canvas.fillRoundRect(166,35,145,115,10,0x2946);
        // Centre the entire numbered tile on the card, including its glyphs.
        constexpr int cx=9+145/2, cy=35+115/2;
        canvas.fillRoundRect(cx-32,cy-32,65,65,8,0xFD26);
        canvas.drawRoundRect(cx-32,cy-32,65,65,8,0xFFE6);
        static const uint8_t digits[4][5]={{7,1,7,4,7},{7,5,5,5,7},{5,5,7,1,1},{7,5,7,5,7}};
        for(int i=0;i<4;++i) for(int y=0;y<5;++y) for(int x=0;x<3;++x)
            if(digits[i][y] & (4>>x)) canvas.fillRect(cx-22+i*12+x*3,cy-7+y*3,3,3,0x2924);
        const int pairX=166+145/2;
        foodIcon(pairX,77,0,17);
        leisureText(pairX-canvas.textWidth("翻牌配对")/2,98,"翻牌配对",0xFE79);
        drawButtons("2048","返回","配对");
    } else if(arcadeMode==ARCADE_2048) {
        draw2048();
    } else if(arcadeMode==ARCADE_PAIRS) {
        canvas.setTextColor(WHITE);canvas.setCursor(8,6);canvas.printf("配对 %d/6  步数 %d",pairFound,pairMoves);
        canvas.setCursor(262,6);canvas.printf("%lus",(61500-(millis()-arcadeStart))/1000);
        if((long)(millis()-pairRevealUntil)<0) leisureText(8,26,"记忆中",0xBDF7);
        for(int i=0;i<12;i++) {
            int x=10+(i%4)*76,y=45+(i/4)*37;bool face=pairMatched[i]||i==pairFirst||i==pairSecond||(long)(millis()-pairRevealUntil)<0;
            canvas.fillRoundRect(x,y,70,32,5,pairMatched[i]?0x346A:face?0x62CD:0x2946);
            if(face) foodIcon(x+35,y+16,pairCards[i],10);else leisureText(x+31,y+8,"?",0xA3DF);
        }
        canvas.setTextColor(0xFE79);canvas.setCursor(9,158);canvas.printf("连击 %d  分数 %d",arcadeCombo,arcadeScore);
        drawButtons("","返回","");
    } else {
        leisureText(8,6,arcadeWon?"挑战成功！":"再试一次也没关系",0xFE79);
        drawPixelPig(canvas,242,94,arcadeWon?MOOD_HAPPY:MOOD_BORED,arcadeWon?PIG_HAPPY:PIG_IDLE);
        canvas.setTextColor(0xFFE6);canvas.setCursor(12,45);canvas.printf("本局得分 %d",arcadeScore);
        canvas.setTextColor(WHITE);canvas.setCursor(12,73);canvas.printf("历史最佳 %lu",(unsigned long)arcadeBest);
        leisureText(12,105,arcadeWon?"玩耍奖励已结算":"失败不额外扣属性",0x5E93);
        leisureText(8,157,arcadeMessage,0xFE79);
        drawButtons("再来","返回","选游戏");
    }
    canvas.pushSprite(0,0);
}
