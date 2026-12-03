#pragma once
#include "music_assets.h"
int musicSelection=0,musicNoteIndex=0;
bool musicPlaying=false;
unsigned long musicNext=0;
uint32_t musicElapsed=0;
const char* musicMessage="选择歌曲，点播放听我哼旋律";
void stopMusic(bool reset=true) {
    musicPlaying=false;M5.Speaker.stop();
    if(reset) {musicNoteIndex=0;musicElapsed=0;}
}
void toggleMusic() {
    if(musicPlaying) {pauseMusicAtNote();musicMessage="已暂停 · 继续会从当前音符重唱";return;}
    const auto& song=PIG_SONGS[musicSelection];
    if(!song.count) {musicMessage="待导入旋律：请配置 songs.json";return;}
    if(muted) {musicMessage="现在是静音，点右上角恢复声音";return;}
    currentSfx=nullptr;sfxQueued=false;rawSoundActive=false;M5.Speaker.stop();
    if(musicNoteIndex>=song.count) {musicNoteIndex=0;musicElapsed=0;}
    musicPlaying=true;musicNext=0;musicMessage="哼着旋律陪你";
}
void updateMusic() {
    if(!musicPlaying) return;
    if(currentState!=STATE_MUSIC) {stopMusic();return;}
    if(muted) {pauseMusicAtNote();musicMessage="静音已暂停，恢复后可继续播放";return;}
    if(musicNext!=0 && (long)(millis()-musicNext)<0) return;
    const auto& song=PIG_SONGS[musicSelection];
    if(musicNext!=0 && musicNoteIndex>0) musicElapsed+=song.notes[musicNoteIndex-1].ms;
    if(musicNoteIndex>=song.count) {stopMusic(false);musicMessage="唱完啦，谢谢你听我唱歌";return;}
    const auto& note=song.notes[musicNoteIndex++];
    if(note.hz) M5.Speaker.tone(note.hz,max(1,(int)note.ms*88/100));
    else M5.Speaker.stop();
    musicNext=millis()+note.ms;
}
void pauseMusicAtNote() {
    if(musicPlaying) {
        stopMusic(false);
        if(musicNoteIndex>0) --musicNoteIndex;
        musicMessage="已暂停 · 点播放继续";
    }
}
void drawMusicScreen() {
    int btn=leisureButton();const auto& t=M5.Touch.getDetail(0);bool pressed=leisurePress();
    if(pressed&&t.x>=286&&t.y<26) {pauseMusicAtNote();setMuted(!muted);musicMessage="静音开关已切换 · 点播放继续";}
    else if(pressed&&t.x>=226&&t.x<282&&t.y<26) {stopMusic();switchTo(STATE_IDLE);return;}
    else if(btn==0 || btn==2) {
        stopMusic();musicSelection=(musicSelection+PIG_SONG_COUNT+(btn==0?-1:1))%PIG_SONG_COUNT;
        musicMessage=PIG_SONGS[musicSelection].count?"准备好啦，点播放就开始":"这首歌待导入，暂时不能播放";
    } else if(btn==1) {
        if(musicPlaying) {pauseMusicAtNote();musicMessage="已暂停 · 点继续接着唱";}
        else toggleMusic();
    }
    const auto& song=PIG_SONGS[musicSelection];
    canvas.fillScreen(0x10A3);canvas.setTextSize(1);
    canvas.setTextColor(0xFE79);canvas.setCursor(8,6);canvas.printf("小猪音乐盒 %d/%d",musicSelection+1,PIG_SONG_COUNT);
    leisureText(239,6,"返回");drawMuteIcon(292,2);
    drawPixelPig(canvas,65,90,MOOD_HAPPY,musicPlaying?PIG_HAPPY:PIG_IDLE);
    leisureText(129,39,song.title,0xFFE6);leisureText(129,62,song.artist,0xBDF7);
    leisureText(129,88,!song.count?"待导入":musicPlaying?"正在唱歌":musicNoteIndex>0?"已暂停 / 唱完":"可以播放",0x5E93);
    canvas.setTextColor(WHITE);canvas.setCursor(129,112);canvas.printf("%lu:%02lu / %lu:%02lu",musicElapsed/60000,musicElapsed/1000%60,song.duration/60000,song.duration/1000%60);
    canvas.fillRoundRect(12,143,296,6,3,0x2946);
    if(song.duration) canvas.fillRect(12,143,min(296,(int)(musicElapsed*296/song.duration)),6,0xF9D1);
    leisureText(8,158,musicMessage,0xFE79);
    drawButtons("上一首",musicPlaying?"暂停":"播放","下一首");canvas.pushSprite(0,0);
}
