/*
 * 小猪婷 - M5Stack Core2 电子宠物
 * 借鉴 PORKCHOP 的三大核心设计：事件总线 / 状态机 / 持久化
 *
 * 主页 A/B/C：生活手册 / 游乐园 / 切换房间。
 * 硬件：M5Stack Core2 (ESP32, 320x240 触摸屏)
 * 依赖库：M5Unified, M5GFX (通过 Library Manager 安装)
 */

#include <M5Unified.h>
#include <M5GFX.h>
#include <Preferences.h>
#include <math.h>
#include "game_data.h"
#include "version.h"
#include "pixel_pig.h"
#include "calendar_clock.h"
#include "home_scenes.h"

// ====== 全局状态 ======
PetState pet;
GameState currentState = STATE_IDLE;
Quest dailyQuests[DAILY_QUEST_COUNT];
bool needRedraw = true;

// 各子状态无阻塞冷却
unsigned long btnCooldown = 0;

// 成就滚动
int achvScroll = 0;

// Kitchen and arcade scene state is defined in leisure.h.

// 主界面输入 / 绘制状态
unsigned long lastDrawTime = 0;
unsigned long petTouchCooldown = 0;
unsigned long petEnjoyUntil = 0;
unsigned long hungerTickMs = 0;
const unsigned long HUNGER_INTERVAL_MS = 60000UL; // One minute per hunger point.
unsigned long cleanTickMs = 0;
const unsigned long CLEAN_INTERVAL_MS = 600000UL;
constexpr uint32_t CARE_ENERGY_MS=120000, CARE_REST_MS=10000, CARE_HAPPY_MS=300000;
constexpr uint32_t CARE_BORED_MS=600000, CARE_NEGLECT_MS=1800000;
uint32_t awakeRemainder=0, restRemainder=0, happyRemainder=0;
bool showingReaction=false;
uint32_t reactionStart=0;
bool ignoreTouchUntilRelease = false;  // 页面切换后等待旧触摸释放
int activeScreenBtn = -1;              // 主界面屏幕按钮按下状态

int sleepTapCount = 0;                    // 当前连续快速点击次数
unsigned long sleepLastTapTime = 0;       // 上一次有效点击时间
unsigned long sleepTapFeedbackUntil = 0;  // 点击反馈动画截止时间
unsigned long nextSnoreTime = 0;          // 下一次呼噜开始时间
bool bedroomLampOn=true, bedroomWaking=false;
uint32_t bedroomWakeStart=0;
constexpr uint32_t BEDROOM_WAKE_MS=1500;
const int WAKE_TAP_TARGET = 5;             // 连续点击5次唤醒
const unsigned long WAKE_MAX_GAP = 420;    // 两次点击最大间隔(ms)

M5Canvas canvas(&M5.Display);           // 320x240 双缓冲画布

const uint32_t BOOT_ANIMATION_MS = 2700;
bool bootAnimationActive = false;
uint32_t bootAnimationStarted = 0;
uint32_t bootAnimationLastFrame = 0;

// 事件总线
GameEvent eventQueue[EVT_QUEUE_SIZE];
int evtHead = 0, evtTail = 0;

// NVS
Preferences prefs;
#include "snack_stock.h"
const char* SAVE_KEY = "pet_save";
const char* QUEST_KEY = "quests";
const char* ACHV_KEY = "achievements";
const char* DAY_KEY = "last_date";
const char* STUDY_KEY = "study_v1";
const char* MUTE_KEY = "muted";
const char* TARGET_KEY = "study_target";
const char* LOGIN_STREAK_KEY = "login_streak";

uint32_t clockDate = 0;
uint32_t clockSecondOfDay = 0;
unsigned long clockLastReadMs = 0;
bool clockReadOnce = false;
uint16_t loginStreak = 1;
uint32_t loginLastDate = 0;

bool muted = false;

StudyData study = {};
#include "study_diary.h"
bool studyCalendarOpen=false;
uint32_t studyAnchorDate=0,studyAnchorSecond=0;
bool studyRunning = false;
uint32_t studySessionSeconds = 0;
uint16_t studyTargetMinutes = 25;
bool studyEditingTarget = false;
unsigned long studyTickMs = 0;
unsigned long lastStudySaveMs = 0;
unsigned long lastStudyReminderMs = 0;

char speechText[96] = "";
unsigned long speechUntil = 0;
unsigned long speechStarted = 0;
unsigned long nextAmbientDialogue = 0;
int lastDialogueIndex = -1;
bool dialogueUsed[CUSTOM_LINE_COUNT] = {false};
int wardrobeSlot = 0;
const int SCENE_TAB = 3;
uint8_t homeScene=0, draftScene=0;
char wardrobeMessage[96] = "";

unsigned long levelUpTime = 0;

// 三列按钮中心
const int BTN_X[3] = {53, 160, 267};
const int ACHV_VISIBLE = 5;
// Keep the home sprite and its petting hit area anchored together.
const int HOME_PIG_X = 148;
const int HOME_PIG_Y = 139;
const int HOME_SIDE_X = 212;
const int HOME_SIDE_W = 102;

// 屏幕内按钮区域。
// Core2 底部 32px 留给 M5.BtnA / BtnB / BtnC，
// 因此屏幕功能键刻意放在它上方，避免互相抢触摸。
const int SCREEN_BTN_Y1 = 178;
const int SCREEN_BTN_Y2 = 205;
const int SCREEN_BTN_W  = 82;
const int SCREEN_BTN_H  = 28;


// ====== 非阻塞音效系统 ======
// M5Unified 的 tone() 在后台播放；这里用 millis() 串联短音符，
// 不使用 delay()，避免音效让触摸或动画卡顿。
struct SfxNote {
    uint16_t freq;
    uint16_t duration;
    uint16_t gap;
};

enum SfxKind {
    SFX_MENU,
    SFX_FEED,
    SFX_PLAY,
    SFX_CLEAN,
    SFX_PET,
    SFX_SLEEP,
    SFX_WAKE,
    SFX_FULL,
    SFX_SNORE,
    SFX_TALK,
    SFX_UNLOCK,
    SFX_LOCKED,
    SFX_STUDY_START,
    SFX_STUDY_PAUSE,
    SFX_STUDY_DONE,
    SFX_MEMORY_OK,
    SFX_MEMORY_BAD
};

const SfxNote SFX_MENU_SEQ[]  = {{740, 24, 10}, {930, 32, 0}};
const SfxNote SFX_FEED_SEQ[]  = {
    {1650, 14, 4}, {620, 22, 28},   // 喀
    {1580, 14, 4}, {590, 22, 28},   // 喀
    {1500, 16, 4}, {560, 28, 0}     // 喀
};
const SfxNote SFX_PLAY_SEQ[]  = {{760, 24, 8},  {1120, 34, 0}};
const SfxNote SFX_CLEAN_SEQ[] = {{680, 28, 12}, {860, 28, 12}, {1080, 42, 0}};
const SfxNote SFX_PET_SEQ[]   = {{560, 30, 10}, {700, 38, 0}};
const SfxNote SFX_SLEEP_SEQ[] = {{660, 55, 24}, {520, 65, 24}, {390, 90, 0}};
const SfxNote SFX_WAKE_SEQ[]  = {{520, 35, 12}, {680, 35, 12}, {850, 45, 12}, {1060, 80, 0}};
const SfxNote SFX_FULL_SEQ[]  = {{430, 30, 15}, {380, 45, 0}};
const SfxNote SFX_SNORE_SEQ[] = {
    {185, 120, 18},
    {150, 150, 20},
    {172, 105, 0}
};
const SfxNote SFX_TALK_SEQ[]  = {
    {880, 35, 18}, {1040, 30, 18}, {930, 38, 22}, {1120, 42, 0}
};
const SfxNote SFX_UNLOCK_SEQ[] = {
    {660, 35, 8}, {830, 35, 8}, {990, 45, 8}, {1320, 75, 0}
};
const SfxNote SFX_LOCKED_SEQ[] = {{260, 70, 12}, {190, 100, 0}};
const SfxNote SFX_STUDY_START_SEQ[] = {{520, 45, 8}, {700, 45, 8}, {900, 70, 0}};
const SfxNote SFX_STUDY_PAUSE_SEQ[] = {{720, 45, 12}, {510, 90, 0}};
const SfxNote SFX_STUDY_DONE_SEQ[] = {{700, 35, 8}, {880, 35, 8}, {1100, 35, 8}, {1400, 90, 0}};
const SfxNote SFX_MEMORY_OK_SEQ[] = {{960, 35, 0}};
const SfxNote SFX_MEMORY_BAD_SEQ[] = {{220, 70, 12}, {160, 100, 0}};

const SfxNote* currentSfx = nullptr;
uint8_t currentSfxCount = 0;
uint8_t currentSfxIndex = 0;
unsigned long nextSfxTime = 0;
bool sfxQueued = false;
SfxKind queuedSfx = SFX_MENU;
bool rawSoundActive = false;
unsigned long rawSoundUntil = 0;

void updateSfx();
void queueSfx(SfxKind kind);

void playSfx(SfxKind kind) {
    M5.Speaker.stop();
    rawSoundActive = false;
    currentSfx = nullptr;
    if (muted) {
        currentSfx = nullptr;
        currentSfxCount = 0;
        currentSfxIndex = 0;
        nextSfxTime = 0;
        sfxQueued = false;
        return;
    }
    // 直接播放代表新的声音事件，丢弃旧的排队音效。
    sfxQueued = false;
    const VoiceClip* clip = nullptr;
    if (kind == SFX_SNORE) clip = &VOICE_snore;
    // Restore the short, light electronic pet/feed/talk sounds. Keep sleep breath PCM.
    if (clip) {
        // Immutable generated PCM stays alive while M5Unified reads it asynchronously.
        rawSoundActive = M5.Speaker.playRaw(clip->data, clip->count, VOICE_RATE, false, 1, 0, true);
        rawSoundUntil = millis() + (clip->count * 1000u + VOICE_RATE - 1) / VOICE_RATE;
        return;
    }
    switch (kind) {
        case SFX_MENU:
            currentSfx = SFX_MENU_SEQ;
            currentSfxCount = sizeof(SFX_MENU_SEQ) / sizeof(SFX_MENU_SEQ[0]);
            break;
        case SFX_FEED:
            currentSfx = SFX_FEED_SEQ;
            currentSfxCount = sizeof(SFX_FEED_SEQ) / sizeof(SFX_FEED_SEQ[0]);
            break;
        case SFX_PLAY:
            currentSfx = SFX_PLAY_SEQ;
            currentSfxCount = sizeof(SFX_PLAY_SEQ) / sizeof(SFX_PLAY_SEQ[0]);
            break;
        case SFX_CLEAN:
            currentSfx = SFX_CLEAN_SEQ;
            currentSfxCount = sizeof(SFX_CLEAN_SEQ) / sizeof(SFX_CLEAN_SEQ[0]);
            break;
        case SFX_PET:
            currentSfx = SFX_PET_SEQ;
            currentSfxCount = sizeof(SFX_PET_SEQ) / sizeof(SFX_PET_SEQ[0]);
            break;
        case SFX_SLEEP:
            currentSfx = SFX_SLEEP_SEQ;
            currentSfxCount = sizeof(SFX_SLEEP_SEQ) / sizeof(SFX_SLEEP_SEQ[0]);
            break;
        case SFX_WAKE:
            currentSfx = SFX_WAKE_SEQ;
            currentSfxCount = sizeof(SFX_WAKE_SEQ) / sizeof(SFX_WAKE_SEQ[0]);
            break;
        case SFX_FULL:
            currentSfx = SFX_FULL_SEQ;
            currentSfxCount = sizeof(SFX_FULL_SEQ) / sizeof(SFX_FULL_SEQ[0]);
            break;
        case SFX_SNORE:
            currentSfx = SFX_SNORE_SEQ;
            currentSfxCount = sizeof(SFX_SNORE_SEQ) / sizeof(SFX_SNORE_SEQ[0]);
            break;
        case SFX_TALK:
            currentSfx = SFX_TALK_SEQ;
            currentSfxCount = sizeof(SFX_TALK_SEQ) / sizeof(SFX_TALK_SEQ[0]);
            break;
        case SFX_UNLOCK:
            currentSfx = SFX_UNLOCK_SEQ;
            currentSfxCount = sizeof(SFX_UNLOCK_SEQ) / sizeof(SFX_UNLOCK_SEQ[0]);
            break;
        case SFX_LOCKED:
            currentSfx = SFX_LOCKED_SEQ;
            currentSfxCount = sizeof(SFX_LOCKED_SEQ) / sizeof(SFX_LOCKED_SEQ[0]);
            break;
        case SFX_STUDY_START:
            currentSfx = SFX_STUDY_START_SEQ;
            currentSfxCount = sizeof(SFX_STUDY_START_SEQ) / sizeof(SFX_STUDY_START_SEQ[0]);
            break;
        case SFX_STUDY_PAUSE:
            currentSfx = SFX_STUDY_PAUSE_SEQ;
            currentSfxCount = sizeof(SFX_STUDY_PAUSE_SEQ) / sizeof(SFX_STUDY_PAUSE_SEQ[0]);
            break;
        case SFX_STUDY_DONE:
            currentSfx = SFX_STUDY_DONE_SEQ;
            currentSfxCount = sizeof(SFX_STUDY_DONE_SEQ) / sizeof(SFX_STUDY_DONE_SEQ[0]);
            break;
        case SFX_MEMORY_OK:
            currentSfx = SFX_MEMORY_OK_SEQ;
            currentSfxCount = sizeof(SFX_MEMORY_OK_SEQ) / sizeof(SFX_MEMORY_OK_SEQ[0]);
            break;
        case SFX_MEMORY_BAD:
            currentSfx = SFX_MEMORY_BAD_SEQ;
            currentSfxCount = sizeof(SFX_MEMORY_BAD_SEQ) / sizeof(SFX_MEMORY_BAD_SEQ[0]);
            break;
    }

    currentSfxIndex = 0;
    nextSfxTime = 0;
    updateSfx();  // 第一颗音立即播放
}

void updateSfx() {
    unsigned long now = millis();
    if (rawSoundActive) {
        if ((long)(now - rawSoundUntil) < 0) return;
        rawSoundActive = false;
    }
    if (!currentSfx) {
        if (sfxQueued) { SfxKind next = queuedSfx; sfxQueued = false; playSfx(next); }
        return;
    }
    if (nextSfxTime != 0 && (long)(now - nextSfxTime) < 0) return;
    // Wait until the FINAL note has actually finished before starting the queued sound.
    if (currentSfxIndex >= currentSfxCount) {
        currentSfx = nullptr;
        currentSfxCount = 0;
        currentSfxIndex = 0;
        nextSfxTime = 0;
        if (sfxQueued) {
            SfxKind next = queuedSfx;
            sfxQueued = false;
            playSfx(next);
        }
        return;
    }
    const SfxNote& note = currentSfx[currentSfxIndex++];
    M5.Speaker.tone(note.freq, note.duration);
    nextSfxTime = now + note.duration + note.gap;
}

void queueSfx(SfxKind kind) {
    if (muted) return;
    if (currentSfx == nullptr && !rawSoundActive) playSfx(kind);
    else {
        queuedSfx = kind;
        sfxQueued = true;
    }
}

void playWakeTapSfx(int tapCount) {
    rawSoundActive = false;
    M5.Speaker.stop();
    // 用户开始拍醒时，不再继续排队播放呼噜音符。
    currentSfx = nullptr;
    currentSfxCount = 0;
    currentSfxIndex = 0;
    nextSfxTime = 0;
    sfxQueued = false;

    if (muted) return;

    int freq = 470 + tapCount * 85;
    if (freq > 1050) freq = 1050;
    M5.Speaker.tone(freq, 22);
}


int buttonFromPoint(int x, int y) {
    if (y < SCREEN_BTN_Y1 || y > SCREEN_BTN_Y2) return -1;

    for (int i = 0; i < 3; i++) {
        int left  = BTN_X[i] - SCREEN_BTN_W / 2;
        int right = BTN_X[i] + SCREEN_BTN_W / 2;
        if (x >= left && x <= right) return i;
    }

    return -1;
}




// ====== 前置声明（.cpp 文件必须保证函数在使用前已声明） ======
void gainExp(int amount);
void generateDailyQuests();
void updateQuestProgress(QuestType type, int amount);
void checkAchievements();
void unlockAchievement(int id);
void saveGame();
void saveQuests();
void saveAchievements();
void switchTo(GameState newState);
void saveStudy();
void say(const char* text, unsigned long duration = 3200);
void sayRandom(unsigned long duration = 3200);
void updateAmbientDialogue();
void finishStudySession(bool countSession);
int checkButton();
void pauseMusicAtNote();
void stopMusic(bool reset);

void setMuted(bool value) {
    muted = value;
    prefs.putBool(MUTE_KEY, muted);
    if (muted) {
        pauseMusicAtNote();
        rawSoundActive = false;
        currentSfx = nullptr;
        currentSfxCount = 0;
        currentSfxIndex = 0;
        nextSfxTime = 0;
        sfxQueued = false;
        M5.Speaker.stop();
        say("静音已开启|点击右上角可以恢复");
    } else {
        say("声音回来啦|小猪婷会轻声说话");
    }
    if (currentState!=STATE_FEED && currentState!=STATE_PLAY) needRedraw = true;
}


// ====== 事件总线 ======
void pushEvent(EventType type, int data = 0) {
    int next = (evtTail + 1) % EVT_QUEUE_SIZE;
    if (next != evtHead) {
        eventQueue[evtTail].type = type;
        eventQueue[evtTail].data = data;
        evtTail = next;
    }
}

bool popEvent(GameEvent& out) {
    if (evtHead == evtTail) return false;
    out = eventQueue[evtHead];
    evtHead = (evtHead + 1) % EVT_QUEUE_SIZE;
    return true;
}

struct TableMealDelta {int hunger,happy,clean,energy;};
TableMealDelta lastTableMeal{};
void reactToCare(Mood mood) {
    pet.mood=mood;showingReaction=true;reactionStart=millis();
}
int applyMealChange(int& stat,int delta) {
    int old=stat; stat=constrain(old+delta,0,100);return stat-old;
}
void processEvent(const GameEvent& evt) {
    switch (evt.type) {
        case EVT_FEED_SUCCESS:
        case EVT_TASTE_MYSTERY: {
            bool surprise=evt.type==EVT_TASTE_MYSTERY;
            lastTableMeal.hunger=applyMealChange(pet.hunger,surprise?random(35,61):65);
            lastTableMeal.happy=applyMealChange(pet.happiness,surprise?random(-12,13):10);
            lastTableMeal.clean=applyMealChange(pet.clean,surprise?random(-12,13):-3);
            lastTableMeal.energy=applyMealChange(pet.energy,surprise?random(-12,13):-5);
            pet.totalFeeds++;
            pet.totalInteracts++;
            gainExp(30 + evt.data);
            updateQuestProgress(QUEST_FEED, 1);
            updateQuestProgress(QUEST_INTERACT, 1);
            reactToCare(surprise && lastTableMeal.happy<0 ? MOOD_SAD : MOOD_HAPPY);
            pet.lastInteractTime = millis();
            break;
        }

        case EVT_PLAY_SUCCESS:
            pet.happiness = min(100, pet.happiness + 25);
            pet.energy = max(0, pet.energy - 15);
            pet.hunger = max(0, pet.hunger - 10);
            pet.totalPlays++;
            pet.clean = max(0, pet.clean - 5);
            pet.totalInteracts++;
            gainExp(40 + evt.data);
            updateQuestProgress(QUEST_PLAY, 1);
            updateQuestProgress(QUEST_INTERACT, 1);
            reactToCare(MOOD_EXCITED);
            pet.lastInteractTime = millis();
            break;

        case EVT_FEED_MISS:
        case EVT_PLAY_MISS:
            pet.happiness = max(0, pet.happiness - 5);
            reactToCare(MOOD_SAD);
            break;

        case EVT_LEVEL_UP:
            if (currentState == STATE_STUDY) {
                finishStudySession(true);
                studySessionSeconds = 0;
            }
            pet.energy = 100;
            pet.happiness = min(100, pet.happiness + 30);
            currentState = STATE_LEVELUP;
            levelUpTime = millis();
            checkAchievements();
            break;

        case EVT_NEW_DAY:
            generateDailyQuests();
            break;

        case EVT_HUNGER_LOW:
            pet.mood = MOOD_HUNGRY;
            break;

        case EVT_ENERGY_LOW:
            pet.mood = MOOD_SLEEPY;
            break;

        default:
            break;
    }
    checkAchievements();
    saveGame();
}

// ====== 经验与升级 ======
// Food is already paid for. Apply the explicit bite immediately; a busy
// animation/event queue must not silently swallow either the meal or its reward.
void settleTableMeal(bool mystery,int xpBonus) {
    processEvent({mystery?EVT_TASTE_MYSTERY:EVT_FEED_SUCCESS,xpBonus});
}

void gainExp(int amount) {
    pet.exp += amount;
    while (pet.level < MAX_LEVEL && pet.exp >= expForLevel(pet.level)) {
        pet.exp -= expForLevel(pet.level);
        pet.level++;
        pushEvent(EVT_LEVEL_UP, pet.level);
    }
}

// ====== 任务系统 ======
void generateDailyQuests() {
    for (int i = 0; i < DAILY_QUEST_COUNT; i++) {
        dailyQuests[i].type = (QuestType)random(0, QUEST_TYPES);
        dailyQuests[i].target = 0;
        switch (dailyQuests[i].type) {
            case QUEST_FEED:      dailyQuests[i].target = random(3, 8); break;
            case QUEST_PLAY:      dailyQuests[i].target = random(2, 6); break;
            case QUEST_PET:       dailyQuests[i].target = random(5, 15); break;
            case QUEST_HAPPINESS: dailyQuests[i].target = random(70, 100); break;
            case QUEST_LEVEL:     dailyQuests[i].target = pet.level + random(1, 4); break;
            case QUEST_INTERACT:  dailyQuests[i].target = random(10, 30); break;
        }
        dailyQuests[i].progress = 0;
        dailyQuests[i].completed = false;
        dailyQuests[i].claimed = false;
    }
    saveQuests();
}

void updateQuestProgress(QuestType type, int amount) {
    for (int i = 0; i < DAILY_QUEST_COUNT; i++) {
        if (dailyQuests[i].type == type && !dailyQuests[i].completed) {
            dailyQuests[i].progress += amount;
            if (dailyQuests[i].progress >= dailyQuests[i].target) {
                dailyQuests[i].progress = dailyQuests[i].target;
                dailyQuests[i].completed = true;
                gainExp(50);
                pushEvent(EVT_QUEST_COMPLETE, i);
            }
        }
    }
    for (int i = 0; i < DAILY_QUEST_COUNT; i++) {
        if (dailyQuests[i].completed) continue;
        if (dailyQuests[i].type == QUEST_HAPPINESS && pet.happiness >= dailyQuests[i].target) {
            dailyQuests[i].progress = dailyQuests[i].target;
            dailyQuests[i].completed = true;
            gainExp(50);
            pushEvent(EVT_QUEST_COMPLETE, i);
        }
        if (dailyQuests[i].type == QUEST_LEVEL && pet.level >= dailyQuests[i].target) {
            dailyQuests[i].progress = dailyQuests[i].target;
            dailyQuests[i].completed = true;
            gainExp(50);
            pushEvent(EVT_QUEST_COMPLETE, i);
        }
    }
    saveQuests();
}

// ====== 成就系统 ======
void checkAchievements() {
    if (!ACHIEVEMENTS[0].unlocked && pet.totalFeeds >= 1) unlockAchievement(0);
    if (!ACHIEVEMENTS[1].unlocked && pet.totalPlays >= 1) unlockAchievement(1);
    if (!ACHIEVEMENTS[2].unlocked && pet.level >= 5) unlockAchievement(2);
    if (!ACHIEVEMENTS[3].unlocked && pet.level >= 10) unlockAchievement(3);
    if (!ACHIEVEMENTS[4].unlocked && pet.level >= 25) unlockAchievement(4);
    if (!ACHIEVEMENTS[5].unlocked && pet.level >= 50) unlockAchievement(5);
    bool anyComplete = false;
    for (int i = 0; i < DAILY_QUEST_COUNT; i++) {
        if (dailyQuests[i].completed) { anyComplete = true; break; }
    }
    if (!ACHIEVEMENTS[6].unlocked && anyComplete) unlockAchievement(6);
    bool allComplete = true;
    for (int i = 0; i < DAILY_QUEST_COUNT; i++) {
        if (!dailyQuests[i].completed) { allComplete = false; break; }
    }
    if (!ACHIEVEMENTS[7].unlocked && allComplete) unlockAchievement(7);
    if (!ACHIEVEMENTS[8].unlocked && pet.totalInteracts >= 100) unlockAchievement(8);
    if (!ACHIEVEMENTS[9].unlocked && pet.totalInteracts >= 500) unlockAchievement(9);
    if (!ACHIEVEMENTS[10].unlocked && pet.happiness >= 100) unlockAchievement(10);
    if (!ACHIEVEMENTS[11].unlocked && loginStreak >= 3) unlockAchievement(11);
}

void unlockAchievement(int id) {
    ACHIEVEMENTS[id].unlocked = true;
    pushEvent(EVT_ACHIEVEMENT_UNLOCK, id);
    gainExp(100);
    saveAchievements();
}

// ====== 存档系统 ======
void saveGame() {
    prefs.putBytes(SAVE_KEY, &pet, sizeof(PetState));
}

void loadGame() {
    bool hasSave = prefs.isKey(SAVE_KEY);

    if (hasSave) {
        prefs.getBytes(SAVE_KEY, &pet, sizeof(PetState));
    } else {
        pet.exp = 0;
        pet.level = 1;
        pet.hunger = 80;
        pet.energy = 100;
        pet.happiness = 60;
        pet.clean = 100;
        pet.mood = MOOD_HAPPY;
        pet.totalFeeds = 0;
        pet.totalPlays = 0;
        pet.totalPets = 0;
        pet.totalInteracts = 0;
        pet.loginDays = 1;
        pet.lastLoginDay = 0;
    }

    // millis() 在 ESP32 重启后会从 0 重新开始。
    // 这两个字段只能作为“本次开机”的运行时计时基准。
    pet.lastInteractTime = millis();
    pet.lastDecayTime = millis();
    hungerTickMs = millis();
    cleanTickMs = hungerTickMs;
    awakeRemainder=restRemainder=happyRemainder=0;showingReaction=false;

    if (!hasSave) {
        saveGame();
    }
}

void saveQuests() {
    prefs.putBytes(QUEST_KEY, dailyQuests, sizeof(Quest) * DAILY_QUEST_COUNT);
}

void loadQuests() {
    if (prefs.isKey(QUEST_KEY)) {
        prefs.getBytes(QUEST_KEY, dailyQuests, sizeof(Quest) * DAILY_QUEST_COUNT);
    } else {
        generateDailyQuests();
    }
}

void saveAchievements() {
    uint8_t flags[ACHIEVEMENT_COUNT];
    for (int i = 0; i < ACHIEVEMENT_COUNT; i++) flags[i] = ACHIEVEMENTS[i].unlocked ? 1 : 0;
    prefs.putBytes(ACHV_KEY, flags, ACHIEVEMENT_COUNT);
}

void loadAchievements() {
    if (prefs.isKey(ACHV_KEY)) {
        uint8_t flags[ACHIEVEMENT_COUNT];
        prefs.getBytes(ACHV_KEY, flags, ACHIEVEMENT_COUNT);
        for (int i = 0; i < ACHIEVEMENT_COUNT; i++) ACHIEVEMENTS[i].unlocked = flags[i];
    }
}

// ====== 学习存档与成长 ======
void resetStudyData() {
    memset(&study, 0, sizeof(study));
    study.magic = STUDY_SAVE_MAGIC;
    study.version = STUDY_SAVE_VERSION;
}

void saveStudy() {
    study.reserved=(study.reserved&~1u)|(diary::partial ? 1u : 0u);
    prefs.putBytes(STUDY_KEY, &study, sizeof(study));
    diary::flushMarks();
}

void loadStudy() {
    size_t len = prefs.getBytesLength(STUDY_KEY);
    if (len == sizeof(study)) {
        prefs.getBytes(STUDY_KEY, &study, sizeof(study));
    }
    if (study.magic != STUDY_SAVE_MAGIC || study.version != STUDY_SAVE_VERSION) {
        resetStudyData();
        saveStudy();
    }
}
void loadStudyJournal() {
    diary::load();
    loadStudy();
    diary::partial=(study.reserved&1u)!=0;
    // Old saves have one known day's duration; never infer dates from lifetime totals.
    if(study.todaySeconds && diary::day(study.lastDateKey)>=0) {
        diary::mark(study.lastDateKey);diary::flushMarks();
    }
}

void refreshCalendarClock(bool force=false) {
    unsigned long now=millis();
    if(!force && clockReadOnce && now-clockLastReadMs<1000) return;
    clockReadOnce=true; clockLastReadMs=now;
    const uint32_t previousDate=clockDate;
    auto dt=M5.Rtc.getDateTime();
    clockDate=calendarDateKey(dt.date.year,dt.date.month,dt.date.date);
    if(M5.Rtc.getVoltLow() || !validCalendarTime(dt.time.hours,dt.time.minutes,dt.time.seconds)) clockDate=0;
    if(previousDate!=clockDate && currentState==STATE_STATUS) needRedraw=true;
    clockSecondOfDay=clockDate ? dt.time.hours*3600u+dt.time.minutes*60u+dt.time.seconds : 0;
}

uint32_t rtcDateKey() {
    refreshCalendarClock();
    return clockDate;
}

bool currentWindowNight() {
    refreshCalendarClock();
    // With an untrusted RTC use daylight, not a fabricated midnight.
    return clockDate && (clockSecondOfDay < 6u*3600u || clockSecondOfDay >= 18u*3600u);
}

void selectStudyDate(uint32_t today) {
    if (today == 0) return;
    if (study.lastDateKey != today) {
        diary::archive(study.lastDateKey,study.todaySeconds);
        const auto* prior=diary::find(today);
        diary::partial=prior ? (prior->seconds & diary::partialBit)!=0 : diary::marked(today);
        study.lastDateKey = today;
        study.todaySeconds=prior ? prior->seconds&~diary::partialBit : 0;
        saveStudy();
    }
}
// Keep pending days in arrival order if NVS temporarily refuses a reward.
// Later dates must not advance the receipt past a failed earlier date.
namespace studyPay {
struct Due {uint32_t date,seconds;};
static Due due[diary::slots];
static unsigned count=0;
static uint32_t lastFailure=0;
static bool failed=false;
void retry() {
    if(failed && uint32_t(millis()-lastFailure)<5000) return;
    while(count) {
        const Due d=due[0];
        if(!coinDateBehind(d.date) && !settleStudyCoins(d.date,d.seconds)) {
            failed=true;lastFailure=millis();return;
        }
        if(d.date==study.lastDateKey) saveStudy();
        memmove(due,due+1,(--count)*sizeof(Due));
        failed=false;
    }
}
void submit(uint32_t date,uint32_t seconds) {
    if(!date || coinDateBehind(date) || studyCoinEntitlement(seconds)<=studyCoinsForDay(date)) return;
    for(unsigned i=0;i<count;++i) if(due[i].date==date) {
        if(seconds>due[i].seconds) due[i].seconds=seconds;
        retry();return;
    }
    if(count<diary::slots) due[count++]={date,seconds};
    retry();
}
}
void checkStudyDay() {selectStudyDate(rtcDateKey());studyPay::retry();}
void anchorStudyClock() {
    refreshCalendarClock(true);studyAnchorDate=clockDate;studyAnchorSecond=clockSecondOfDay;
}
void creditStudyDate(uint32_t date,uint32_t seconds) {
    if(!date || !seconds) return;
    selectStudyDate(date);
    study.todaySeconds+=seconds;
    // Settle each half of a midnight-spanning tick against its own date.
    studyPay::submit(date,study.todaySeconds);
    if(!diary::marked(date)) {diary::mark(date);saveStudy();}
}

bool studyUnlocked(uint16_t minutes) {
    return study.totalSeconds >= (uint32_t)minutes * 60u;
}

void say(const char* text, unsigned long duration) {
    snprintf(speechText, sizeof(speechText), "%s", text);
    speechUntil = millis() + duration;
    speechStarted = millis();
    playSfx(SFX_TALK);
    if (currentState!=STATE_FEED && currentState!=STATE_PLAY) needRedraw = true;
}

void sayRandom(unsigned long duration) {
    int stage = knowledgeStageForSeconds(study.totalSeconds);
    int candidates[CUSTOM_LINE_COUNT];
    int count = 0;
    for (size_t i=0;i<CUSTOM_LINE_COUNT;i++)
        if (CUSTOM_LINES[i].stage <= stage && !dialogueUsed[i]) candidates[count++]=i;
    if (!count) {
        memset(dialogueUsed,0,sizeof(dialogueUsed));
        for (size_t i=0;i<CUSTOM_LINE_COUNT;i++)
            if (CUSTOM_LINES[i].stage <= stage && (int)i != lastDialogueIndex) candidates[count++]=i;
    }
    // A user may configure just one available line: no retry loop can hang.
    if (!count) candidates[count++]=lastDialogueIndex >= 0 ? lastDialogueIndex : 0;
    int pick = candidates[random(0,count)];
    dialogueUsed[pick] = true;
    lastDialogueIndex = pick;
    say(CUSTOM_LINES[pick].text, duration);
}

void updateAmbientDialogue() {
    if (currentState != STATE_IDLE || M5.Touch.getCount() > 0) return;
    unsigned long now = millis();
    if (nextAmbientDialogue == 0) nextAmbientDialogue = now + 12000;
    if ((long)(now - nextAmbientDialogue) >= 0 &&
        (long)(now - speechUntil) >= 0) {
        sayRandom(4200);
        nextAmbientDialogue = now + 26000;
    }
}

const char* COSTUME_KEYS[3] = {"wear_head","wear_outfit","wear_chain"};
void loadWardrobe() {
    uint16_t savedScene=prefs.getUShort("home_scene",0);
    homeScene=savedScene<=255 ? homeSceneIdAt(homeSceneIndex((uint8_t)savedScene)) : 0;
    for (uint8_t slot=0;slot<3;slot++) {
        uint16_t id=0;
        if (prefs.isKey(COSTUME_KEYS[slot])) id=prefs.getUShort(COSTUME_KEYS[slot],0);
        else for (size_t i=0;i<COSTUME_COUNT;i++) {
            if (COSTUMES[i].slot==slot && COSTUMES[i].minutes==0) { id=COSTUMES[i].id; break; }
        }
        const auto* item=findCostume(id,slot);
        equippedCostumes[slot]=(item && studyUnlocked(item->minutes)) ? id : 0;
    }
}

void cycleCostume(int direction) {
    uint16_t choices[COSTUME_COUNT+1];
    int count=1, current=0; choices[0]=0;
    for (size_t i=0;i<COSTUME_COUNT;i++) if (COSTUMES[i].slot==wardrobeSlot) {
        choices[count]=COSTUMES[i].id;
        if (choices[count]==draftCostumes[wardrobeSlot]) current=count;
        count++;
    }
    draftCostumes[wardrobeSlot]=choices[(current+count+direction)%count];
    snprintf(wardrobeMessage,sizeof(wardrobeMessage),"试穿中");
    playSfx(SFX_MENU);
    needRedraw=true;
}

void handleWardrobeInput() {
    int btn=checkButton();
    if (ignoreTouchUntilRelease) return;
    const auto& t=M5.Touch.getDetail(0);
    if (t.wasPressed() && t.y>=3 && t.y<27 && t.x>=256) { switchTo(STATE_IDLE); return; }
    if (t.wasPressed() && t.y>=30 && t.y<54) {
        wardrobeSlot=constrain((int)t.x/80,0,SCENE_TAB); needRedraw=true; return;
    }
    if (wardrobeSlot==SCENE_TAB) {
        if (btn==0 || btn==2) {
            int index=(homeSceneIndex(draftScene)+HOME_SCENE_COUNT+(btn==0 ? -1 : 1))%HOME_SCENE_COUNT;
            draftScene=homeSceneIdAt(index); playSfx(SFX_MENU); needRedraw=true;
        } else if (btn==1) {
            if (homeScene!=draftScene) prefs.putUShort("home_scene",draftScene);
            homeScene=draftScene; playSfx(SFX_PET); needRedraw=true;
        }
        return;
    }
    if (btn==0) cycleCostume(-1);
    if (btn==2) cycleCostume(1);
    if (btn==1) {
        for (uint8_t slot=0;slot<3;slot++) {
            const auto* item=findCostume(draftCostumes[slot],slot);
            if (item && !studyUnlocked(item->minutes)) {
                snprintf(wardrobeMessage,sizeof(wardrobeMessage),"还需累计学习 %u 分钟哦",item->minutes);
                playSfx(SFX_LOCKED); needRedraw=true; return;
            }
        }
        for (uint8_t slot=0;slot<3;slot++) {
            equippedCostumes[slot]=draftCostumes[slot];
            prefs.putUShort(COSTUME_KEYS[slot],equippedCostumes[slot]);
        }
        snprintf(wardrobeMessage,sizeof(wardrobeMessage),"哼哼，新搭配已保存！");
        playSfx(SFX_PET); needRedraw=true;
    }
}

void updateStudyClock() {
    if (!studyRunning) return;
    unsigned long now = millis();
    unsigned long elapsed = now - studyTickMs;
    if (elapsed < 1000) return;

    uint32_t measured = elapsed / 1000;
    uint32_t target=(uint32_t)studyTargetMinutes*60u;
    uint32_t add=studyTargetMinutes ? min(measured,target>studySessionSeconds ? target-studySessionSeconds : 0u) : measured;
    studyTickMs += measured * 1000;
    uint32_t oldTotal = study.totalSeconds;
    int oldStage = knowledgeStageForSeconds(oldTotal);
    study.totalSeconds += add;
    // Rollover must happen before daily credit, not a minute afterward. Only
    // the portion after local midnight belongs to the new day; total is intact.
    refreshCalendarClock(true);
    uint32_t today=rtcDateKey();
    if(today && today==studyAnchorDate) creditStudyDate(today,add);
    else if(today && studyAnchorDate) {
        int gap=diary::day(today)-diary::day(studyAnchorDate);
        int64_t wall=(int64_t)gap*86400+clockSecondOfDay-studyAnchorSecond;
        // A different date is a real midnight only if the RTC and stopwatch
        // agree to their one-second sampling precision. Never fill skipped dates on a clock jump.
        if(gap>0 && wall>=(int64_t)measured-1 && wall<=(int64_t)measured+1) {
            uint32_t before=min(add,86400u-studyAnchorSecond);
            creditStudyDate(studyAnchorDate,before);
            if(add>before) creditStudyDate(dateFromDayNumber(diary::day(studyAnchorDate)+1),add-before);
        }
    }
    checkStudyDay();
    studyAnchorDate=today;studyAnchorSecond=clockSecondOfDay;
    studySessionSeconds += add;

    // Count the last complete minute even when this tick reaches the session target.
    pet.happiness=min(100,pet.happiness+(int)(study.totalSeconds/60-oldTotal/60));
    // 达到本次自定义目标后自动结算，避免忘记停止导致学习时间无限增长。
    if (studyTargetMinutes > 0 &&
        studySessionSeconds >= (uint32_t)studyTargetMinutes * 60u) {
        studySessionSeconds = (uint32_t)studyTargetMinutes * 60u;
        studyRunning = false;
        finishStudySession(true);
        say("目标完成啦！|今天的学习很棒");
        queueSfx(SFX_STUDY_DONE);
        studySessionSeconds = 0;
        switchTo(STATE_IDLE);
        return;
    }

    int newStage = knowledgeStageForSeconds(study.totalSeconds);
    if (newStage > oldStage) {
        reactToCare(MOOD_EXCITED);
        const char* unlockMsg = "我变聪明啦！|学会了新本领！";
        if (newStage == KNOWLEDGE_BEGINNER) unlockMsg = "我会玩新游戏啦！|谢谢你认真学习";
        else if (newStage == KNOWLEDGE_LEARNER) unlockMsg = "每日任务解锁！|坚持真的有用";
        else if (newStage == KNOWLEDGE_SMART) unlockMsg = "成就墙解锁啦！|我们继续进步";
        say(unlockMsg, 5000);
        queueSfx(SFX_UNLOCK);
    }

    if (now - lastStudySaveMs >= 30000) {
        saveStudy();
        saveGame();
        lastStudySaveMs = now;
    }

    if (now - lastStudyReminderMs >= 180000) {
        say("学习要靠自己哦|不许骗小猪婷！", 5000);
        lastStudyReminderMs = now;
    }
}

void finishStudySession(bool countSession) {
    if (studyRunning) updateStudyClock();
    studyRunning = false;
    if (countSession && studySessionSeconds >= 60) {
        study.completedSessions++;
        gainExp((studySessionSeconds / 60) * 8);
        if (studySessionSeconds > study.longestSession) {
            study.longestSession = studySessionSeconds;
        }
    }
    saveStudy();
    saveGame();
}

// ====== 属性衰减 ======
void updateDecay() {
    const uint32_t now=millis();
    uint32_t cursor=pet.lastDecayTime, left=now-cursor;
    const bool resting=currentState==STATE_SLEEP, accompanied=resting || studyRunning;
    const int h=pet.hunger,c=pet.clean,e=pet.energy,j=pet.happiness;
    const Mood oldMood=pet.mood;
    // Settle delayed frames at each happiness boundary, using needs at that time.
    while(left) {
        const uint32_t step=accompanied?left:min(left,CARE_HAPPY_MS-happyRemainder);
        cursor+=step;left-=step;
        const uint32_t food=uint32_t(cursor-hungerTickMs)/HUNGER_INTERVAL_MS;
        const uint32_t dirt=uint32_t(cursor-cleanTickMs)/CLEAN_INTERVAL_MS;
        hungerTickMs+=food*HUNGER_INTERVAL_MS;cleanTickMs+=dirt*CLEAN_INTERVAL_MS;
        pet.hunger=max(0,pet.hunger-(int)food);
        pet.clean=max(0,pet.clean-(int)dirt);
        auto &remainder=resting?restRemainder:awakeRemainder;
        const uint32_t interval=resting?CARE_REST_MS:CARE_ENERGY_MS;
        const uint64_t accumulated=(uint64_t)remainder+step;
        const int ticks=(int)(accumulated/interval);
        remainder=accumulated%interval;
        pet.energy=constrain(pet.energy+(resting?3:-1)*ticks,0,100);
        if(!accompanied && (happyRemainder+=step)==CARE_HAPPY_MS) {
            happyRemainder=0;
            const int cost=1+(uint32_t(cursor-pet.lastInteractTime)>=CARE_BORED_MS)
                            +(pet.hunger<30)+(pet.energy<20)+(pet.clean<30);
            pet.happiness=max(0,pet.happiness-min(3,cost));
        }
    }
    pet.lastDecayTime=now;
    if(accompanied) pet.lastInteractTime=now;
    const uint32_t alone=now-pet.lastInteractTime;
    if(showingReaction && uint32_t(now-reactionStart)>=10000u) showingReaction=false;
    if(!showingReaction) {
        pet.mood=pet.hunger<30?MOOD_HUNGRY:pet.energy<20?MOOD_SLEEPY:
            pet.happiness<=20 || alone>=CARE_NEGLECT_MS?MOOD_SAD:
            alone>=CARE_BORED_MS?MOOD_BORED:MOOD_HAPPY;
    }
    if(h!=pet.hunger || c!=pet.clean || e!=pet.energy || j!=pet.happiness || oldMood!=pet.mood)
        saveGame();
}

// ====== 新的一天检测 ======
void checkNewDay() {
    uint32_t todayKey=rtcDateKey();
    if(todayKey==0) return; // Uncalibrated RTC must not invent login days.
    uint32_t lastDateKey = loginLastDate;

    // 第一次运行只记录日期，不增加登录天数。
    if (lastDateKey == 0) {
        prefs.putUInt(DAY_KEY, todayKey);
        loginLastDate=todayKey;
        loginStreak=1;
        prefs.putUShort(LOGIN_STREAK_KEY,loginStreak);
        pet.lastLoginDay = todayKey%100;  // 保留旧字段兼容
        saveGame();
        return;
    }

    // Rebooting on the same date or rolling the RTC backward must not produce
    // extra logins. A gap is one new login, not credit for absent days.
    if (todayKey > lastDateKey) {
        int gap=calendarDayNumber(todayKey)-calendarDayNumber(lastDateKey);
        loginStreak=gap==1 ? min((int)loginStreak+1,65535) : 1;
        prefs.putUShort(LOGIN_STREAK_KEY,loginStreak);
        pet.loginDays++;
        prefs.putUInt(DAY_KEY, todayKey);
        loginLastDate=todayKey;
        pet.lastLoginDay = todayKey%100;
        saveGame();
        pushEvent(EVT_NEW_DAY);
    }
}

// Explicit, non-blocking USB clock synchronization. No Wi-Fi credentials needed.
// The companion tools/sync-clock.ps1 sends the computer's current local time.
void handleClockCommand(const char* command) {
    if(strcmp(command,"TIME?")==0) {
        refreshCalendarClock(true);
        Serial.printf("CLOCK date=%lu seconds=%lu\n",(unsigned long)clockDate,(unsigned long)clockSecondOfDay);
        return;
    }
    if(strncmp(command,"TIME ",5)!=0) return;
    int year,month,day,hour,minute,second,used=0;
    if(sscanf(command,"TIME %d-%d-%d %d:%d:%d%n",&year,&month,&day,&hour,&minute,&second,&used)!=6 ||
       command[used]!=0 || !validCalendarDate(year,month,day) || !validCalendarTime(hour,minute,second)) {
        Serial.println("CLOCK_ERROR invalid local date/time"); return;
    }
    // Settle pending learning against the old clock before correcting it.
    updateStudyClock();
    struct tm stamp{};
    stamp.tm_year=year-1900;stamp.tm_mon=month-1;stamp.tm_mday=day;
    stamp.tm_hour=hour;stamp.tm_min=minute;stamp.tm_sec=second;
    stamp.tm_wday=(calendarDayNumber(calendarDateKey(year,month,day))+3)%7; // 2020-01-01 Wednesday.
    M5.Rtc.setDateTime(&stamp);
    refreshCalendarClock(true);
    uint32_t sentSeconds=hour*3600u+minute*60u+second;
    if(clockDate!=calendarDateKey(year,month,day) ||
       (clockSecondOfDay>sentSeconds ? clockSecondOfDay-sentSeconds : sentSeconds-clockSecondOfDay)>2) {
        Serial.println("CLOCK_ERROR RTC write failed"); return;
    }
    // Rebaseline without awarding a login merely because the time was fixed.
    if(loginLastDate!=clockDate) {
        loginStreak=1;
        prefs.putUShort(LOGIN_STREAK_KEY,loginStreak);
    }
    if(clockDate>loginLastDate || !validCalendarDate(loginLastDate/10000,(loginLastDate/100)%100,loginLastDate%100)) {
        loginLastDate=clockDate;
        prefs.putUInt(DAY_KEY,clockDate);
    }
    checkStudyDay();
    anchorStudyClock();
    if(studyRunning) studyTickMs=millis(); // Never assign a pre-correction fraction to the corrected RTC.
    saveStudy(); saveGame(); needRedraw=true;
    Serial.printf("CLOCK_OK %04d-%02d-%02d %02d:%02d:%02d\n",year,month,day,hour,minute,second);
}

void updateClockSerial() {
    static char command[64]; static size_t length=0; static bool overflow=false;
    while(Serial.available()>0) {
        int ch=Serial.read();
        if(ch=='\r') continue;
        if(ch=='\n') {
            if(!overflow) {command[length]=0;handleClockCommand(command);}
            length=0;overflow=false;
        } else if(length+1<sizeof(command)) command[length++]=(char)ch;
        else overflow=true;
    }
}

// ====== 非阻塞按钮检测（用于子状态返回） ======
int checkButton() {
    const auto& t = M5.Touch.getDetail(0);

    // 页面切换时如果手指还没抬起来，先等这次旧触摸结束。
    if (ignoreTouchUntilRelease) {
        if (M5.Touch.getCount() == 0 || t.wasReleased()) {
            ignoreTouchUntilRelease = false;
        }
        return -1;
    }

    // 直接在按下瞬间触发，比等待松手更灵敏，
    // 也不会因为松手位置轻微漂移而“点了没反应”。
    if (t.wasPressed()) {
        return buttonFromPoint(t.x, t.y);
    }

    return -1;
}





// 检测触摸宠物本体
bool checkPetTouch() {
    if (M5.Touch.getCount() == 0) return false;
    auto t = M5.Touch.getDetail(0);
    int cx = SCREEN_W / 2, cy = 110;
    float d = sqrt((float)(t.x - cx) * (t.x - cx) + (float)(t.y - cy) * (t.y - cy));
    return d < 50;
}

// ====== 渲染函数 ======

void drawPig(int cx, int cy) {
    // =====================================================
    // 新版猪猪：扁平萌系插画风
    //
    // 设计重点：
    // 1. 大圆头 + 小椭圆身体
    // 2. 耳朵更圆润，不再是尖锐三角
    // 3. 鼻子更大、更靠脸中央
    // 4. 豆豆眼 + 微笑嘴，减少“拼几何图形”的感觉
    // 5. 粗细统一的深粉色轮廓
    // =====================================================

    uint16_t skin       = 0xFCB4;
    uint16_t skinLight  = 0xFDD8;
    uint16_t skinDark   = 0xE36F;
    uint16_t outline    = 0x9A6B;
    uint16_t earInside  = 0xFA52;
    uint16_t snout      = 0xFBEF;
    uint16_t blush      = 0xFA4D;
    uint16_t hoof       = 0x92AA;

    // 心情改变主色，幅度保持很轻
    if (pet.mood == MOOD_SAD) {
        skin = 0xEBCF;
        blush = 0xD9AB;
    } else if (pet.mood == MOOD_HUNGRY) {
        skin = 0xFC90;
    } else if (pet.mood == MOOD_SLEEPY) {
        skin = 0xEBD0;
    }

    // 很轻的上下呼吸
    cy += (int)(sin(millis() * 0.0022f) * 1.0f);

    // -----------------------------------------------------
    // 地面影子
    // -----------------------------------------------------
    canvas.fillEllipse(cx, cy + 45, 38, 5, 0x18E3);

    // -----------------------------------------------------
    // 尾巴：从身体右边探出来
    // -----------------------------------------------------
    canvas.drawCircle(cx + 34, cy + 20, 7, outline);
    canvas.drawCircle(cx + 38, cy + 17, 3, outline);

    // -----------------------------------------------------
    // 身体
    // -----------------------------------------------------
    canvas.fillEllipse(cx, cy + 21, 30, 27, outline);
    canvas.fillEllipse(cx, cy + 20, 28, 25, skin);

    // 小肚皮
    canvas.fillEllipse(cx, cy + 25, 16, 13, skinLight);

    // -----------------------------------------------------
    // 小短腿
    // -----------------------------------------------------
    canvas.fillRoundRect(cx - 23, cy + 35, 14, 15, 6, outline);
    canvas.fillRoundRect(cx + 9,  cy + 35, 14, 15, 6, outline);

    canvas.fillRoundRect(cx - 21, cy + 35, 10, 12, 5, skin);
    canvas.fillRoundRect(cx + 11, cy + 35, 10, 12, 5, skin);

    canvas.fillRoundRect(cx - 20, cy + 44, 8, 5, 2, hoof);
    canvas.fillRoundRect(cx + 12, cy + 44, 8, 5, 2, hoof);

    // -----------------------------------------------------
    // 耳朵
    // 用椭圆 + 小三角组合，让耳朵更圆、更像插画
    // -----------------------------------------------------
    canvas.fillEllipse(cx - 25, cy - 30, 13, 15, outline);
    canvas.fillEllipse(cx + 25, cy - 30, 13, 15, outline);

    canvas.fillEllipse(cx - 25, cy - 29, 11, 13, skin);
    canvas.fillEllipse(cx + 25, cy - 29, 11, 13, skin);

    canvas.fillEllipse(cx - 25, cy - 29, 6, 8, earInside);
    canvas.fillEllipse(cx + 25, cy - 29, 6, 8, earInside);

    // -----------------------------------------------------
    // 大脑袋
    // -----------------------------------------------------
    canvas.fillEllipse(cx, cy - 7, 39, 33, outline);
    canvas.fillEllipse(cx, cy - 8, 37, 31, skin);

    // 左上角一点柔和高光
    canvas.fillEllipse(cx - 14, cy - 28, 8, 4, skinLight);

    // -----------------------------------------------------
    // 小手
    // -----------------------------------------------------
    canvas.fillEllipse(cx - 29, cy + 17, 7, 12, outline);
    canvas.fillEllipse(cx + 29, cy + 17, 7, 12, outline);

    canvas.fillEllipse(cx - 28, cy + 16, 5, 10, skin);
    canvas.fillEllipse(cx + 28, cy + 16, 5, 10, skin);

    // -----------------------------------------------------
    // 腮红
    // -----------------------------------------------------
    canvas.fillEllipse(cx - 25, cy + 2, 7, 4, blush);
    canvas.fillEllipse(cx + 25, cy + 2, 7, 4, blush);

    // -----------------------------------------------------
    // 眼睛
    // -----------------------------------------------------
    if (pet.mood == MOOD_SLEEPY) {
        // 睡眼
        canvas.drawLine(cx - 21, cy - 11, cx - 16, cy - 8, outline);
        canvas.drawLine(cx - 16, cy - 8,  cx - 11, cy - 11, outline);

        canvas.drawLine(cx + 11, cy - 11, cx + 16, cy - 8, outline);
        canvas.drawLine(cx + 16, cy - 8,  cx + 21, cy - 11, outline);
    } else {
        int eyeY = (pet.mood == MOOD_SAD) ? cy - 9 : cy - 11;

        // 白色眼底让角色更“活”
        canvas.fillEllipse(cx - 15, eyeY, 5, 6, WHITE);
        canvas.fillEllipse(cx + 15, eyeY, 5, 6, WHITE);

        canvas.fillEllipse(cx - 15, eyeY + 1, 3, 4, BLACK);
        canvas.fillEllipse(cx + 15, eyeY + 1, 3, 4, BLACK);

        canvas.fillCircle(cx - 16, eyeY - 1, 1, WHITE);
        canvas.fillCircle(cx + 14, eyeY - 1, 1, WHITE);

        if (pet.mood == MOOD_SAD) {
            // 小八字眉
            canvas.drawLine(cx - 22, cy - 20, cx - 13, cy - 17, outline);
            canvas.drawLine(cx + 13, cy - 17, cx + 22, cy - 20, outline);
        }
    }

    // -----------------------------------------------------
    // 猪鼻子：整体视觉中心
    // -----------------------------------------------------
    canvas.fillEllipse(cx, cy + 6, 16, 11, outline);
    canvas.fillEllipse(cx, cy + 5, 14, 9, snout);

    canvas.fillEllipse(cx - 5, cy + 5, 2, 3, skinDark);
    canvas.fillEllipse(cx + 5, cy + 5, 2, 3, skinDark);

    // 鼻头小高光
    canvas.fillEllipse(cx - 5, cy + 1, 4, 2, 0xFE79);

    // -----------------------------------------------------
    // 嘴巴
    // -----------------------------------------------------
    if (pet.mood == MOOD_HAPPY || pet.mood == MOOD_EXCITED) {
        // 微笑嘴
        canvas.drawLine(cx - 7, cy + 18, cx, cy + 22, outline);
        canvas.drawLine(cx, cy + 22, cx + 7, cy + 18, outline);
    } else if (pet.mood == MOOD_SAD) {
        // 小委屈嘴
        canvas.drawLine(cx - 6, cy + 22, cx, cy + 18, outline);
        canvas.drawLine(cx, cy + 18, cx + 6, cy + 22, outline);
    } else if (pet.mood == MOOD_HUNGRY) {
        canvas.drawCircle(cx, cy + 20, 3, outline);
    } else {
        canvas.drawLine(cx - 4, cy + 20, cx + 4, cy + 20, outline);
    }

    // -----------------------------------------------------
    // 兴奋状态的小爱心
    // -----------------------------------------------------
    if (pet.mood == MOOD_EXCITED) {
        int hx = cx + 43;
        int hy = cy - 27 + (int)(sin(millis() * 0.006f) * 2);

        canvas.fillCircle(hx - 3, hy, 3, RED);
        canvas.fillCircle(hx + 3, hy, 3, RED);
        canvas.fillTriangle(hx - 6, hy, hx + 6, hy, hx, hy + 8, RED);
    }
}












void drawSleepingPig(int cx, int cy) {
    // 和主界面猪猪统一的扁平插画风睡眠版本

    uint16_t skin       = 0xFCB4;
    uint16_t skinLight  = 0xFDD8;
    uint16_t skinDark   = 0xE36F;
    uint16_t outline    = 0x9A6B;
    uint16_t earInside  = 0xFA52;
    uint16_t snout      = 0xFBEF;
    uint16_t blush      = 0xFA4D;

    uint16_t blanket    = 0x4C9F;
    uint16_t blanketHi  = 0x75DF;
    uint16_t pillow     = 0xEF7D;

    int breathe = (int)(sin(millis() * 0.0020f) * 2.0f);

    // -----------------------------------------------------
    // 床垫
    // -----------------------------------------------------
    canvas.fillRoundRect(cx - 92, cy + 27, 184, 22, 10, 0x2104);
    canvas.fillRoundRect(cx - 88, cy + 25, 176, 19, 9, 0x3186);

    // -----------------------------------------------------
    // 枕头
    // -----------------------------------------------------
    canvas.fillEllipse(cx - 53, cy + 8, 35, 18, outline);
    canvas.fillEllipse(cx - 53, cy + 6, 32, 15, pillow);

    canvas.drawLine(cx - 70, cy + 7, cx - 36, cy + 7, 0xC618);

    // -----------------------------------------------------
    // 蜷着的身体
    // -----------------------------------------------------
    canvas.fillEllipse(cx + 17, cy + 7 + breathe, 53, 30, outline);
    canvas.fillEllipse(cx + 16, cy + 6 + breathe, 50, 27, skin);

    // 肚皮露一点
    canvas.fillEllipse(cx + 12, cy + 10 + breathe, 24, 16, skinLight);

    // -----------------------------------------------------
    // 后腿
    // -----------------------------------------------------
    canvas.fillRoundRect(cx + 42, cy + 19 + breathe, 20, 12, 5, outline);
    canvas.fillRoundRect(cx + 44, cy + 19 + breathe, 16, 9, 4, skin);

    // -----------------------------------------------------
    // 侧躺大圆头
    // -----------------------------------------------------
    canvas.fillEllipse(cx - 36, cy - 3 + breathe, 36, 30, outline);
    canvas.fillEllipse(cx - 37, cy - 4 + breathe, 34, 28, skin);

    // 耳朵
    canvas.fillEllipse(cx - 43, cy - 26 + breathe, 12, 14, outline);
    canvas.fillEllipse(cx - 43, cy - 26 + breathe, 10, 12, skin);
    canvas.fillEllipse(cx - 43, cy - 26 + breathe, 5, 7, earInside);

    // -----------------------------------------------------
    // 侧脸眼睛
    // -----------------------------------------------------
    canvas.drawLine(cx - 51, cy - 8 + breathe,
                    cx - 46, cy - 5 + breathe, outline);

    canvas.drawLine(cx - 46, cy - 5 + breathe,
                    cx - 40, cy - 8 + breathe, outline);

    // -----------------------------------------------------
    // 鼻子朝左
    // -----------------------------------------------------
    canvas.fillEllipse(cx - 66, cy + 4 + breathe, 14, 10, outline);
    canvas.fillEllipse(cx - 67, cy + 3 + breathe, 12, 8, snout);

    canvas.fillEllipse(cx - 71, cy + 3 + breathe, 2, 3, skinDark);
    canvas.fillEllipse(cx - 64, cy + 3 + breathe, 2, 3, skinDark);

    // 腮红
    canvas.fillEllipse(cx - 51, cy + 8 + breathe, 7, 4, blush);

    // -----------------------------------------------------
    // 小手放在枕头旁边
    // -----------------------------------------------------
    canvas.fillEllipse(cx - 21, cy + 15 + breathe, 10, 7, outline);
    canvas.fillEllipse(cx - 22, cy + 14 + breathe, 8, 5, skin);

    // -----------------------------------------------------
    // 被子
    // -----------------------------------------------------
    canvas.fillRoundRect(cx - 2, cy - 3 + breathe, 76, 35, 13, outline);
    canvas.fillRoundRect(cx, cy - 1 + breathe, 72, 31, 12, blanket);

    // 被子上沿高光
    canvas.fillRoundRect(cx + 4, cy + 2 + breathe, 64, 7, 3, blanketHi);

    // 小花纹
    for (int i = 0; i < 4; i++) {
        canvas.fillCircle(cx + 14 + i * 15,
                          cy + 19 + breathe,
                          2,
                          0xBDF7);
    }

    // 尾巴露出来
    canvas.drawCircle(cx + 72, cy + 4 + breathe, 6, outline);
    canvas.drawCircle(cx + 75, cy + 2 + breathe, 3, outline);
}



void drawButtons(const char* b1, const char* b2, const char* b3) {
    const char* labels[3] = {b1, b2, b3};

    for (int i = 0; i < 3; i++) {
        if (!labels[i][0]) continue;
        int x = BTN_X[i] - SCREEN_BTN_W / 2;
        int y = SCREEN_BTN_Y1;

        canvas.fillRoundRect(x, y, SCREEN_BTN_W, SCREEN_BTN_H, 8, 0x2124);
        canvas.drawRoundRect(x, y, SCREEN_BTN_W, SCREEN_BTN_H, 8, 0x7BEF);

        canvas.setTextColor(WHITE);
        canvas.setTextSize(1);
        int tw = canvas.textWidth(labels[i]);
        canvas.setCursor(BTN_X[i] - tw / 2, y + 7);
        canvas.print(labels[i]);
    }
}

bool isSpeechVisible() {
    return speechText[0] != 0 && (long)(millis() - speechUntil) < 0;
}

void drawSpeechBubble(int x, int y, int w) {
    if (!isSpeechVisible()) return;

    canvas.fillRoundRect(x, y, w, 39, 7, WHITE);
    canvas.drawRoundRect(x, y, w, 39, 7, 0x9A6B);
    canvas.fillTriangle(x + 12, y + 37, x + 24, y + 37, x + 15, y + 47, WHITE);
    canvas.setTextColor(0x4208);
    canvas.setTextSize(1);

    // Wrap on UTF-8 character boundaries and page long messages, never draw outside the bubble.
    char lines[16][96] = {};
    int line=0, used=0;
    for (const char* p=speechText; *p && line<15;) {
        if (*p=='|') { line++; used=0; p++; continue; }
        unsigned char ch=(unsigned char)*p;
        int n=ch<0x80 ? 1 : ch<0xE0 ? 2 : ch<0xF0 ? 3 : 4;
        char glyph[5]={0}; memcpy(glyph,p,n);
        if (canvas.textWidth(lines[line])+canvas.textWidth(glyph)>w-14 && used) { line++; used=0; }
        if (line>=16 || used+n>=96) break;
        memcpy(lines[line]+used,glyph,n); used+=n; lines[line][used]=0; p+=n;
    }
    int pages=(line+2)/2;
    int first=((millis()-speechStarted)/1500 % pages)*2;
    canvas.setCursor(x+7,y+4); canvas.print(lines[first]);
    if (first+1<=line) { canvas.setCursor(x+7,y+20); canvas.print(lines[first+1]); }
}

void drawWardrobeScreen() {
    canvas.fillScreen(0x18C5); canvas.setTextSize(1);
    canvas.setTextColor(0xFE79); canvas.setCursor(8,7); canvas.print("小猪婷的衣帽间");
    canvas.setTextColor(WHITE); canvas.setCursor(274,7); canvas.print("返回");
    const char* labels[]={"头饰","衣服","项链","场景"};
    for (int i=0;i<=SCENE_TAB;i++) {
        canvas.fillRoundRect(i*80+3,30,74,24,6,i==wardrobeSlot ? 0x9ACF : 0x2946);
        canvas.setCursor(i*80+40-canvas.textWidth(labels[i])/2,33); canvas.print(labels[i]);
    }
    if(wardrobeSlot==SCENE_TAB) {
        drawSceneSwatch(canvas,8,66,draftScene,currentWindowNight());
        canvas.setTextColor(WHITE);canvas.setCursor(147,67);canvas.print(homeSceneName(draftScene));
        canvas.setCursor(147,92);canvas.setTextColor(0x9FF3);
        canvas.print(draftScene==homeScene ? "当前窗外风景" : "窗景预览");
        canvas.setCursor(147,116);canvas.setTextColor(0xBDF7);
        canvas.printf("%d / %d",homeSceneIndex(draftScene)+1,(int)HOME_SCENE_COUNT);
        drawButtons("上一景","布置","下一景");
        canvas.pushSprite(0,0);
        return;
    }
    costumePreview=true;
    drawPixelPig(canvas,77,110,MOOD_HAPPY,PIG_IDLE);
    costumePreview=false;
    const auto* item=findCostume(draftCostumes[wardrobeSlot],wardrobeSlot);
    canvas.setTextColor(WHITE); canvas.setCursor(143,68);
    canvas.print(item ? item->name : "不佩戴");
    canvas.setCursor(143,91);
    bool unlocked=!item || studyUnlocked(item->minutes);
    canvas.setTextColor(unlocked ? GREEN : YELLOW);
    canvas.print(unlocked ? "已拥有 / 可穿戴" : "试穿预览 / 未解锁");
    canvas.setTextColor(0xBDF7); canvas.setCursor(143,113);
    if (item && !unlocked) canvas.printf("学习 %u 分钟解锁",item->minutes);
    canvas.setCursor(8,161); canvas.setTextColor(0xFE79); canvas.print(wardrobeMessage);
    drawButtons("上一件","穿上","下一件");
    canvas.pushSprite(0,0);
}

void drawProfileScreen() {
    canvas.fillScreen(0x10A3); canvas.setTextSize(1);
    canvas.setTextColor(0xFE79); canvas.setCursor(8,6); canvas.print("小猪婷的小档案");
    canvas.setCursor(269,6); canvas.print("v" PIG_TING_VERSION);
    canvas.setTextColor(WHITE);
    canvas.setCursor(8,30); canvas.printf("名字：%s  生日：%s",PROFILE_NAME,PROFILE_BIRTHDAY);
    canvas.setCursor(8,51); canvas.printf("喜欢：%s",PROFILE_FAVORITE);
    canvas.setCursor(8,72); canvas.printf("心愿：%s",PROFILE_WISH);
    canvas.setCursor(8,93); canvas.printf("智慧：%s",KNOWLEDGE_NAMES[knowledgeStageForSeconds(study.totalSeconds)]);
    drawSpeechBubble(8,124,304);
    drawButtons("聊聊","返回","哼哼");
    canvas.pushSprite(0,0);
}

void drawMuteIcon(int x, int y) {
    // 右上角一键静音/恢复按钮，避免依赖字体图标。
    uint16_t color = muted ? 0xF986 : 0xBDF7;
    canvas.fillRect(x, y + 5, 5, 8, color);
    canvas.fillTriangle(x + 5, y + 5, x + 12, y + 1, x + 12, y + 17, color);
    if (muted) {
        canvas.drawLine(x - 2, y + 1, x + 16, y + 17, 0xF800);
        canvas.drawLine(x - 2, y + 17, x + 16, y + 1, 0xF800);
    } else {
        canvas.drawCircle(x + 12, y + 9, 5, color);
        canvas.drawCircle(x + 12, y + 9, 9, color);
        canvas.fillRect(x + 12, y, 11, 19, 0x2104);
    }
}










const char* homeMoodCaption() {
    switch (pet.mood) {
        case MOOD_HAPPY: return "开心陪你";
        case MOOD_BORED: return "有点无聊";
        case MOOD_HUNGRY: return "肚子饿啦";
        case MOOD_SLEEPY: return "有点困啦";
        case MOOD_EXCITED: return "超级开心";
        case MOOD_SAD: return "有点难过";
    }
    return "在你身边";
}

void drawHomeSidePanel() {
    // Drawn by the existing nonblocking home refresh; no timers or save writes.
    canvas.fillRoundRect(HOME_SIDE_X, 49, HOME_SIDE_W, 94, 7, 0x18C5);
    canvas.drawRoundRect(HOME_SIDE_X, 49, HOME_SIDE_W, 94, 7, 0x49EA);
    canvas.setTextSize(1);
    if (!isSpeechVisible()) {
        // Hide the covered caption as a whole so no half-glyphs peek below speech.
        const uint8_t heart[] = {0x36, 0x7F, 0x7F, 0x3E, 0x1C, 0x08};
        const int scale = (millis() / 600) % 2 ? 3 : 2;
        for (int row=0; row<6; ++row)
            for (int col=0; col<7; ++col)
                if (heart[row] & (1 << (6-col)))
                    canvas.fillRect(228-7*scale/2+col*scale, 65-3*scale+row*scale,
                                    scale, scale, 0xF9D1);
        canvas.setTextColor(0xFE79);
        canvas.setCursor(244, 55); canvas.print("小心情");
        const char* mood = homeMoodCaption();
        canvas.setTextColor(WHITE);
        canvas.setCursor(HOME_SIDE_X+(HOME_SIDE_W-canvas.textWidth(mood))/2, 78);
        canvas.print(mood);
    }
    canvas.drawFastHLine(HOME_SIDE_X+8, 98, HOME_SIDE_W-16, 0x49EA);
    canvas.setTextColor(0xBDF7);
    canvas.setCursor(HOME_SIDE_X+16, 103); canvas.print("今日已学习");
    char minutes[24];
    if(rtcDateKey()) snprintf(minutes, sizeof(minutes), "%s%lu 分钟",diary::partial ? "+" : "",(unsigned long)(study.todaySeconds/60));
    else snprintf(minutes,sizeof(minutes),"待校时");
    canvas.setTextColor(0x97F2);
    canvas.setCursor(HOME_SIDE_X+(HOME_SIDE_W-canvas.textWidth(minutes))/2, 122);
    canvas.print(minutes);
    // Speech overlays only the upper card; today's study stays visible below.
    drawSpeechBubble(HOME_SIDE_X, 49, HOME_SIDE_W);
}

#include "home_clock.h"

void drawHomeFrame(int pigX,int pigY,Mood mood,PigPose pose) {
    drawHomeScenery(canvas,homeScene,currentWindowNight());

    // 顶部状态栏
    canvas.fillRect(0, 0, SCREEN_W, 24, 0x2104);
    canvas.setTextColor(WHITE);
    canvas.setTextSize(1);
    canvas.setCursor(5, 4);
    canvas.printf("Lv.%d", pet.level);

    canvas.setTextColor(0xFBE0);
    const char* petName = PROFILE_NAME;
    int nameW = canvas.textWidth(petName);
    canvas.setCursor((SCREEN_W - nameW) / 2, 4);
    canvas.print(petName);

    canvas.setTextColor(WHITE);
    char expBuf[24];
    snprintf(expBuf, sizeof(expBuf), "EXP %d", pet.exp);
    int expW = canvas.textWidth(expBuf);
    canvas.setCursor(SCREEN_W - expW - 30, 4);
    canvas.print(expBuf);
    drawMuteIcon(292, 2);

    // 头衔 + 心情
    canvas.setTextColor(0xBDF7);
    const char* title = TITLES[titleIndex(pet.level)];
    int titleW = canvas.textWidth(title);
    canvas.fillRoundRect((SCREEN_W-titleW)/2-4,26,titleW+8,17,3,0x2104);
    canvas.setCursor((SCREEN_W - titleW) / 2, 27);
    canvas.print(title);

    // The right card already names her mood; keep the space above her hat clear.

    // 像素小猪：兴奋时会跳，困倦时会闭眼。
    drawPixelPig(canvas,pigX,pigY,mood,pose);
    drawHomeSidePanel();
    drawHomeClock();

    // One read-only strip between her feet and the bezel captions.
    const char* const stats[]={"饱腹","开心","精力","清洁"};
    const int values[]={pet.hunger,pet.happiness,pet.energy,pet.clean};
    const uint16_t ink[]={0xFF2A,0xFBF2,0xB72C,0x87FF};
    canvas.fillRoundRect(3,195,314,25,5,0x3126);
    canvas.setTextSize(1);
    for(int i=0;i<4;++i) {
        const int x=9+78*i, value=constrain(values[i],0,100);
        canvas.setTextColor(WHITE);canvas.setCursor(x,195);canvas.print(stats[i]);
        char number[5];snprintf(number,sizeof(number),"%d",value);
        canvas.setTextColor(ink[i]);canvas.setCursor(x+66-canvas.textWidth(number),195);canvas.print(number);
        canvas.fillRect(x,215,66,3,0x630C);
        if(value) canvas.fillRect(x,215,(66*value+99)/100,3,ink[i]);
    }

    // Captions sit on the floor above the bezel keys; these are not controls.
    const char* const legend[]={"生活手册","游乐园","切换房间"};
    canvas.setTextSize(1);canvas.setTextColor(0xFFF6);
    for(int i=0;i<3;++i) {
        canvas.setCursor(BTN_X[i]-canvas.textWidth(legend[i])/2,221);
        canvas.print(legend[i]);
    }

}
void drawIdleScreen() {
    PigPose pose=(long)(petEnjoyUntil-millis())>0 ? PIG_PETTED : pet.mood==MOOD_EXCITED ? PIG_HAPPY : PIG_IDLE;
    drawHomeFrame(HOME_PIG_X,HOME_PIG_Y,pet.mood,pose);
    canvas.pushSprite(0,0);
}



#include "leisure.h"
#include "bath.h"
#include "music_player.h"

void drawFeedScreen() { drawKitchen(); }
void drawPlayScreen() { drawArcade(); }

void formatDuration(uint32_t seconds, char* out, size_t outSize) {
    uint32_t h = seconds / 3600;
    uint32_t m = (seconds % 3600) / 60;
    uint32_t s = seconds % 60;
    snprintf(out, outSize, "%02lu:%02lu:%02lu",
             (unsigned long)h, (unsigned long)m, (unsigned long)s);
}

void drawStudyCalendar() {
    canvas.fillScreen(0x10A3);canvas.setTextSize(1);
    canvas.setTextColor(0xFE79);canvas.setCursor(9,5);canvas.print("学习手帐 · 最近七天");
    const uint32_t today=rtcDateKey();int ordinal=diary::day(today);
    int end=diary::markedDay(ordinal) ? ordinal : ordinal-1, streak=0;
    while(diary::markedDay(end-streak)) ++streak;
    canvas.setTextColor(WHITE);canvas.setCursor(9,28);canvas.printf("累计打卡 %u 天",(unsigned)diary::count);
    canvas.setCursor(165,28);
    if(today) canvas.printf("连续 %d 天",streak);else canvas.print("时钟待校准");
    for(int i=0;today && i<7;i++) {
        uint32_t date=dateFromDayNumber(ordinal-i);if(!date) break;
        int y=52+17*i;const auto* e=diary::find(date);
        bool partial=i==0 ? diary::partial : e && (e->seconds & diary::partialBit);
        uint32_t seconds=i==0 ? study.todaySeconds : e ? e->seconds&~diary::partialBit : 0;
        canvas.setTextColor(i==0 ? 0xFF31 : 0xCE59);canvas.setCursor(14,y);
        canvas.printf("%02u/%02u %s",(unsigned)(date/100%100),(unsigned)(date%100),i==0?"今天":"");
        canvas.setCursor(157,y);
        if(seconds) {
            char buf[20];formatDuration(seconds,buf,sizeof(buf));canvas.print(partial?"+":"");canvas.print(buf);
        } else if(diary::marked(date)) canvas.print("已打卡");else canvas.print("无学习记录");
    }
    if(!today) {canvas.setCursor(10,74);canvas.print("请校准时钟后查看每日记录");}
    drawButtons("","回学习","");
    canvas.pushSprite(0,0);
}
void drawStudyScreen() {
    if(studyCalendarOpen) {drawStudyCalendar();return;}
    canvas.fillScreen(0x10A3);
    canvas.fillRect(0, 0, SCREEN_W, 25, 0x2946);
    canvas.setTextColor(0xFBE0);
    canvas.setTextSize(1);
    canvas.setCursor(8, 5);
    canvas.print("诚信书房");
    canvas.setCursor(87,5);
    if(coinWalletAvailable()) canvas.printf("金币 %lu",(unsigned long)coinBalance());
    else canvas.print("钱包读取失败");
    canvas.setCursor(214,5);
    if(rtcDateKey()) canvas.printf("%02lu-%02lu %02lu:%02lu",
        (unsigned long)(clockDate/100%100),(unsigned long)(clockDate%100),
        (unsigned long)(clockSecondOfDay/3600),(unsigned long)(clockSecondOfDay/60%60));
    else canvas.print("请连接电脑校时");

    int stage = knowledgeStageForSeconds(study.totalSeconds);
    canvas.setTextColor(WHITE);
    canvas.setCursor(10, 35);
    canvas.print(KNOWLEDGE_NAMES[stage]);
    canvas.setCursor(104,35);canvas.setTextColor(0xFF31);
    if(studyPay::failed) canvas.print("金币待存");
    else if(clockDate && coinDateBehind(clockDate)) canvas.print("日期已回拨");
    else if(clockDate) canvas.printf("今获%u/500",studyCoinsForDay(clockDate));
    else canvas.print("奖励待校时");

    char sessionBuf[20];
    formatDuration(studySessionSeconds, sessionBuf, sizeof(sessionBuf));
    canvas.setTextColor(studyEditingTarget ? 0xF986 : (studyRunning ? GREEN : YELLOW));
    canvas.setTextSize(2);
    canvas.setCursor(10, 57);
    if (studyEditingTarget) {
        canvas.printf("目标 %u 分钟", studyTargetMinutes);
    } else {
        canvas.print(sessionBuf);
    }
    canvas.setTextSize(1);
    canvas.setCursor(12, 88);
    if (studyEditingTarget) canvas.print("每次增减5分钟 · 范围5-180分钟");
    else canvas.print(studyRunning ? "专注中 · 每5分钟赚100金" : "已暂停 · 每5分钟赚100金");

    char totalBuf[20], todayBuf[20], remainBuf[20];
    formatDuration(study.totalSeconds, totalBuf, sizeof(totalBuf));
    formatDuration(study.todaySeconds, todayBuf, sizeof(todayBuf));
    uint32_t targetSeconds = (uint32_t)studyTargetMinutes * 60u;
    uint32_t remainSeconds = (studySessionSeconds < targetSeconds) ?
                             targetSeconds - studySessionSeconds : 0;
    formatDuration(remainSeconds, remainBuf, sizeof(remainBuf));
    canvas.setTextColor(0xBDF7);
    canvas.setCursor(10, 104);
    canvas.printf("本次剩余 %s", remainBuf);
    // Keep both statistics in the left column, away from the held book.
    canvas.setCursor(10, 120);
    canvas.printf("累计 %s", totalBuf);
    canvas.setCursor(10, 136);
    if(rtcDateKey()) canvas.printf("今天 %s%s",diary::partial ? "+" : "",todayBuf);
    else canvas.print("今天 待校时");

    // 到下一智慧阶段的可视化进度。
    uint32_t currentMin = study.totalSeconds / 60;
    if (stage < KNOWLEDGE_STAGE_COUNT - 1) {
        uint32_t startMin = KNOWLEDGE_MINUTES[stage];
        uint32_t nextMin = KNOWLEDGE_MINUTES[stage + 1];
        int progress = constrain((int)((currentMin - startMin) * 100 / (nextMin - startMin)), 0, 100);
        canvas.fillRect(10, 151, 174, 8, 0x4208);
        canvas.fillRect(10, 151, progress * 174 / 100, 8, 0x4DDF);
        canvas.setTextColor(WHITE);
        canvas.setCursor(10, 159);
        canvas.printf("再学%lu分钟：%s", (unsigned long)(nextMin - currentMin),
                      KNOWLEDGE_NAMES[stage + 1]);
    } else {
        canvas.setTextColor(YELLOW);
        canvas.setCursor(10, 155);
        canvas.print("最高智慧阶段 · 继续保持！");
    }

    canvas.fillRect(192,31,124,120,0x39C7);
    const uint16_t bindings[]={0xB410,0x7410,0xD566,0x83B5};
    for(int shelf=0;shelf<2;++shelf) {
        int y=58+shelf*36;
        for(int i=0;i<12;++i) {
            int h=13+(i*7+shelf*4)%13,x=196+i*10;
            canvas.fillRect(x,y-h,7,h,bindings[(i+shelf)%4]);canvas.fillRect(x+1,y-5,5,2,0xEF35);
        }
        canvas.fillRect(192,y,124,4,0xA40B);
    }
    drawPixelPig(canvas, 250, 107, MOOD_HAPPY, PIG_STUDY);
    canvas.fillRect(187,154,132,7,0xBCAB);canvas.fillRect(193,161,5,13,0x82C8);canvas.fillRect(308,161,5,13,0x82C8);
    drawSpeechBubble(188, 30, 126);
    if (studyEditingTarget) drawButtons("减5", "确定", "加5");
    else drawButtons(studyRunning ? "暂停" : "开始", "完成", studyRunning ? "诚信" : "设时");
    canvas.fillRoundRect(48,209,224,27,6,0x2946);canvas.setTextColor(0x9FF3);
    canvas.setCursor(65,213);canvas.printf("学习手帐   已打卡 %u 天  >", (unsigned)diary::count);
    canvas.pushSprite(0, 0);
}
#include "home_navigation.h"
void handleStudyInput() {
    int btn = checkButton();
    const auto& t=M5.Touch.getDetail(0);
    if(studyCalendarOpen) {
        if(btn==1) {studyCalendarOpen=false;needRedraw=true;}return;
    }
    if(!ignoreTouchUntilRelease && t.wasPressed() && t.x>=48 && t.x<272 && t.y>=209 && t.y<236) {
        studyCalendarOpen=true;needRedraw=true;return;
    }
    if (btn < 0) return;

    if (studyEditingTarget) {
        if (btn == 0) {
            if (studyTargetMinutes > 5) studyTargetMinutes -= 5;
        } else if (btn == 2) {
            if (studyTargetMinutes < 180) studyTargetMinutes += 5;
        } else if (btn == 1) {
            prefs.putUShort(TARGET_KEY, studyTargetMinutes);
            studyEditingTarget = false;
            say("目标时间记住啦|准备好就开始吧");
        }
        needRedraw = true;
        return;
    }

    if (btn == 0) {
        if (studyRunning) {
            updateStudyClock();
            studyRunning = false;
            saveStudy();
            say("先休息一下吧|回来再继续学习");
            queueSfx(SFX_STUDY_PAUSE);
        } else {
            studyRunning = true;
            studyTickMs = millis();
            anchorStudyClock();
            lastStudySaveMs = millis();
            lastStudyReminderMs = millis();
            say("学习要诚信哦|不许假装在学！", 5000);
            queueSfx(SFX_STUDY_START);
        }
        needRedraw = true;
    } else if (btn == 1) {
        finishStudySession(true);
        say("辛苦啦！|认真学习最可爱");
        queueSfx(SFX_STUDY_DONE);
        studySessionSeconds = 0;
        switchTo(STATE_IDLE);
    } else if (btn == 2) {
        if (!studyRunning) {
            studyEditingTarget = true;
            say("你来决定学多久|认真完成它哦！", 4000);
        } else {
            say("我相信你会认真学|我们一起变聪明！", 5000);
        }
    }
}



void drawStatusScreen() {
    canvas.fillScreen(BLACK);

    // 标题
    canvas.setTextColor(0xFBE0);
    canvas.setTextSize(1);
    canvas.setCursor(8, 6);
    canvas.print("聊聊 · 近况");
    canvas.setTextColor(0xBDF7);
    canvas.setCursor(130,6);
    if(rtcDateKey()) canvas.printf("%04lu-%02lu-%02lu 连续%u天",
        (unsigned long)(clockDate/10000),(unsigned long)(clockDate/100%100),
        (unsigned long)(clockDate%100),loginStreak);
    else canvas.print("日期未校准，请电脑校时");

    canvas.drawFastHLine(8, 24, 304, 0x4208);

    // 左右双列，减少纵向占用
    canvas.setTextColor(WHITE);

    canvas.setCursor(10, 34);
    canvas.printf("等级  Lv.%d / %d", pet.level, MAX_LEVEL);

    canvas.setCursor(166, 34);
    canvas.printf("累计登录 %d天", pet.loginDays);

    canvas.setCursor(10, 54);
    canvas.printf("经验  %d / %d", pet.exp, expForLevel(pet.level));

    canvas.setCursor(166, 54);
    canvas.printf("心情  %s", moodName(pet.mood));

    canvas.setTextColor(0xBDF7);
    canvas.setCursor(10, 76);
    canvas.printf("头衔  %s  ·  智慧 %s", TITLES[titleIndex(pet.level)],
                  KNOWLEDGE_NAMES[knowledgeStageForSeconds(study.totalSeconds)]);

    // 属性小卡片
    canvas.fillRoundRect(8, 95, 146, 37, 7, 0x18E3);
    canvas.fillRoundRect(166, 95, 146, 37, 7, 0x18E3);

    canvas.setTextColor(GREEN);
    canvas.setCursor(16, 94);
    canvas.printf("饱腹 %d%%", pet.hunger);
    canvas.setTextColor(YELLOW);
    canvas.setCursor(16, 111);
    canvas.printf("开心 %d%%", pet.happiness);

    canvas.setTextColor(CYAN);
    canvas.setCursor(174, 94);
    canvas.printf("精力 %d%%", pet.energy);
    canvas.setTextColor(MAGENTA);
    canvas.setCursor(174, 111);
    canvas.printf("清洁 %d%%", pet.clean);

    // 统计信息只占一行，保证按钮区域干净
    canvas.setTextColor(0x7BEF);
    canvas.setCursor(10, 212);
    canvas.printf("喂:%d  玩:%d  摸:%d  总互动:%d",
                  pet.totalFeeds, pet.totalPlays,
                  pet.totalPets, pet.totalInteracts);

    if (isSpeechVisible()) drawSpeechBubble(8,131,304);
    drawButtons("说句话", "回档案", studyUnlocked(30) ? "成就" : "[锁]成就");
    canvas.pushSprite(0, 0);
}



void drawQuestsScreen() {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(0xFBE0);
    canvas.setTextSize(1);
    canvas.setCursor(5, 8);
    canvas.print("=== 每日任务 ===");
    for (int i = 0; i < DAILY_QUEST_COUNT; i++) {
        int y = 35 + i * 45;
        canvas.setCursor(5, y);
        if (dailyQuests[i].completed) {
            canvas.setTextColor(GREEN);
            canvas.printf("[完成] %s", questDesc(dailyQuests[i].type, dailyQuests[i].target));
        } else {
            canvas.setTextColor(WHITE);
            canvas.printf("[    ] %s", questDesc(dailyQuests[i].type, dailyQuests[i].target));
        }
        canvas.setCursor(5, y + 15);
        canvas.setTextColor(YELLOW);
        canvas.printf("  进度: %d/%d", dailyQuests[i].progress, dailyQuests[i].target);
    }
    drawButtons("", "返回", "");
    canvas.pushSprite(0, 0);
}

void drawAchievementsScreen() {
    canvas.fillScreen(BLACK);

    int unlocked = 0;
    for (int i = 0; i < ACHIEVEMENT_COUNT; i++) {
        if (ACHIEVEMENTS[i].unlocked) unlocked++;
    }

    canvas.setTextColor(0xFBE0);
    canvas.setTextSize(1);
    canvas.setCursor(8, 5);
    canvas.printf("成就  %d / %d", unlocked, ACHIEVEMENT_COUNT);

    int page = achvScroll / ACHV_VISIBLE + 1;
    int pages = (ACHIEVEMENT_COUNT + ACHV_VISIBLE - 1) / ACHV_VISIBLE;
    canvas.setTextColor(0x7BEF);

    char pageBuf[20];
    snprintf(pageBuf, sizeof(pageBuf), "%d/%d页", page, pages);
    int pw = canvas.textWidth(pageBuf);
    canvas.setCursor(SCREEN_W - pw - 8, 5);
    canvas.print(pageBuf);

    canvas.drawFastHLine(8, 21, 304, 0x4208);

    for (int i = 0; i < ACHV_VISIBLE; i++) {
        int idx = achvScroll + i;
        if (idx >= ACHIEVEMENT_COUNT) break;

        int y = 27 + i * 29;

        canvas.fillRoundRect(7, y, 306, 25, 6,
                             ACHIEVEMENTS[idx].unlocked ? 0x2104 : 0x1082);

        if (ACHIEVEMENTS[idx].unlocked) {
            canvas.setTextColor(YELLOW);
            canvas.setCursor(13, y + 3);
            canvas.printf("★ %s", ACHIEVEMENTS[idx].name);

            canvas.setTextColor(WHITE);
            canvas.setCursor(145, y + 3);
            canvas.printf("%s", ACHIEVEMENTS[idx].desc);
        } else {
            canvas.setTextColor(DARKGREY);
            canvas.setCursor(13, y + 3);
            canvas.print("☆ 未解锁");
        }
    }

    drawButtons("上", "返回", "下");
    canvas.pushSprite(0, 0);
}



#include "bedroom.h"
void drawSleepScreen() { drawCozyBedroom(); }





void drawLevelUpScreen() {
    canvas.fillScreen(BLACK);
    canvas.setTextColor(YELLOW);
    canvas.setTextSize(3);
    canvas.setCursor(50, 60);
    canvas.print("升级!");
    canvas.setTextSize(2);
    canvas.setCursor(110, 100);
    canvas.printf("Lv.%d", pet.level);
    canvas.setTextColor(WHITE);
    canvas.setTextSize(1);
    canvas.setCursor(80, 140);
    canvas.printf("头衔: %s", TITLES[titleIndex(pet.level)]);
    int t = millis() - levelUpTime;
    if (t < 2000) {
        for (int i = 0; i < 8; i++) {
            float a = i * PI / 4 + t * 0.005;
            int r = t / 10;
            int px = 160 + cos(a) * r;
            int py = 120 + sin(a) * r;
            canvas.fillCircle(px, py, 2, YELLOW);
        }
    }
    canvas.setTextColor(GREEN);
    canvas.setTextSize(1);
    canvas.setCursor(100, 200);
    canvas.print("点击继续");
    canvas.pushSprite(0, 0);
}

// ====== 无阻塞状态切换 ======
void switchTo(GameState newState) {
    if (currentState == newState) return;

    GameState oldState = currentState;
    if (oldState==STATE_PLAY) flush2048Best();
    if (oldState==STATE_MUSIC) stopMusic(true);

    if (oldState == STATE_STUDY && newState != STATE_STUDY && studyRunning) {
        finishStudySession(true);
        studySessionSeconds = 0;
    }

    currentState = newState;
    // Core2's three bezel electrodes lie below the visible display (raw y >= 240).
    M5.setTouchButtonHeight(newState==STATE_IDLE ? 0 : 32);
    studyCalendarOpen=false;
    needRedraw = true;
    activeScreenBtn = -1;
    ignoreTouchUntilRelease = (M5.Touch.getCount() > 0);
    btnCooldown = millis() + 90;
    if (newState==STATE_BATH) startBath();
    if (newState==STATE_FEED) resetKitchen();
    if (newState != STATE_STUDY) studyEditingTarget = false;
    if (newState == STATE_WARDROBE) {
        memcpy(draftCostumes,equippedCostumes,sizeof(draftCostumes));
        draftScene=homeScene;
        wardrobeSlot=0;
        wardrobeMessage[0]=0;
    }

    // 每次进入或离开睡眠，都从新的唤醒连击开始。
    if (newState == STATE_SLEEP || oldState == STATE_SLEEP) {
        bedroomWaking=false;
        sleepTapCount = 0;
        sleepLastTapTime = 0;
        sleepTapFeedbackUntil = 0;
        nextSnoreTime = (newState == STATE_SLEEP) ? millis() + 1100 : 0;
    }

    // The arcade opens its selector once, never reinitializes on a mute toggle.
}





// ====== IDLE输入处理（屏幕点击） ======
void handleIdleInput() {
    const auto& t = M5.Touch.getDetail(0);

    // 从其他页面回来时，只吞掉上一下触摸的残留。
    if (ignoreTouchUntilRelease) {
        activeScreenBtn = -1;
        if (M5.Touch.getCount() == 0 || t.wasReleased()) {
            ignoreTouchUntilRelease = false;
        }
        return;
    }

    if (!t.wasPressed()) return;

    // 主界面右上角：一键切换静音。区域放在 EXP 右侧，不会抢属性或菜单。
    if (t.x >= 286 && t.x <= 319 && t.y <= 24) {
        setMuted(!muted);
        return;
    }

    // ------------------------------------------------------------
    // 点击猪猪 = 抚摸
    // ------------------------------------------------------------
    int cx = HOME_PIG_X;
    int cy = HOME_PIG_Y;
    float d = sqrt((float)(t.x - cx) * (t.x - cx)
                 + (float)(t.y - cy) * (t.y - cy));

    if (d < 58 && t.y<HOME_PIG_Y+50 && millis() > petTouchCooldown) {
        pet.totalPets++;
        pet.totalInteracts++;
        pet.happiness = min(100, pet.happiness + 2);
        reactToCare(MOOD_HAPPY);
        pet.lastInteractTime = millis();

        petEnjoyUntil = millis()+1500;

        updateQuestProgress(QUEST_PET, 1);
        updateQuestProgress(QUEST_INTERACT, 1);
        gainExp(5);
        saveGame();

        sayRandom(3200);
        queueSfx(SFX_PET);
        petTouchCooldown = millis() + 300;
        needRedraw = true;
    }
}








// ====== Core2 底部三按键 ======
// A = 生活手册，B = 游乐园，C = 切换房间。
// 使用 M5Unified 的 BtnA / BtnB / BtnC，不再使用长按。
bool handlePhysicalButtons() {
    // A/B/C 只作为“主界面快捷键”。
    // 进入喂食、玩耍、睡觉、任务、成就、状态后，
    // 不允许物理键把当前功能强行切换到另一个功能。
    if (currentState != STATE_IDLE) return false;
    if (millis() <= btnCooldown) return false;
    if (ignoreTouchUntilRelease) return false;

    if (M5.BtnA.wasClicked()) {homeAction(0);return true;}
    if (M5.BtnB.wasClicked()) {homeAction(1);return true;}
    if (M5.BtnC.wasClicked()) {homeAction(2);return true;}

    return false;
}



// ====== 睡眠呼噜声 ======
// 只在安静睡眠时偶尔播放；开始连点唤醒后会暂停。
void updateSleepSnore() {
    if (currentState != STATE_SLEEP || bedroomWaking) return;

    unsigned long now = millis();

    // 正在被拍醒、手指仍在屏幕上，或者其他音效正在播放时，不打呼噜。
    if (sleepTapCount > 0 || M5.Touch.getCount() > 0 || currentSfx != nullptr || rawSoundActive) {
        if (nextSnoreTime < now + 700) {
            nextSnoreTime = now + 700;
        }
        return;
    }

    if (nextSnoreTime == 0) {
        nextSnoreTime = now + 1100;
        return;
    }

    if ((long)(now - nextSnoreTime) >= 0) {
        playSfx(SFX_SNORE);

        // 不固定间隔，听起来更自然一些。
        nextSnoreTime = now + random(1900, 3000);
    }
}

// ====== 睡眠唤醒小游戏 ======
// 需要连续快速点击 WAKE_TAP_TARGET 次。
// 如果两次点击间隔超过 WAKE_MAX_GAP，则连击重新开始。
void handleSleepWakeInput() {
    if(bedroomWaking) return;
    const auto& t = M5.Touch.getDetail(0);
    unsigned long now = millis();

    // 刚从主界面按 C 进入睡眠时，先等那一下旧触摸释放，
    // 防止进入睡眠的同一次触摸被算成第1次“拍醒”。
    if (ignoreTouchUntilRelease) {
        if (M5.Touch.getCount() == 0 || t.wasReleased()) {
            ignoreTouchUntilRelease = false;
        }
        return;
    }

    // 如果已经开始连击，但停太久，进度清零。
    if (sleepTapCount > 0 &&
        now - sleepLastTapTime > WAKE_MAX_GAP) {
        sleepTapCount = 0;
        sleepLastTapTime = 0;
        needRedraw = true;
    }

    if (!t.wasPressed()) return;

    // Core2 最下面32px保留给 A/B/C。
    // 唤醒小游戏只接受屏幕主体区域的点击。
    if (t.y >= 208) return;
    if(bedroomLampHit(t.x,t.y)) {
        bedroomLampOn=!bedroomLampOn;
        prefs.putBool("bed_lamp",bedroomLampOn);
        needRedraw=true;
        return;
    }

    if (sleepTapCount == 0 ||
        now - sleepLastTapTime <= WAKE_MAX_GAP) {
        sleepTapCount++;
    } else {
        sleepTapCount = 1;
    }

    sleepLastTapTime = now;
    sleepTapFeedbackUntil = now + 120;
    needRedraw = true;

    // 连点音调逐次升高，听感更像“唤醒进度”。
    playWakeTapSfx(sleepTapCount);

    if (sleepTapCount >= WAKE_TAP_TARGET) {
        // 成功拍醒
        sleepTapCount = 0;
        sleepLastTapTime = 0;

        reactToCare(MOOD_HAPPY);
        pet.lastInteractTime = millis();

        playSfx(SFX_WAKE);
        bedroomWaking=true;bedroomWakeStart=now;nextSnoreTime=0;
    }
}

// ====== 开屏动画：只呈现，不写入存档；所有动作由 loop 推进 ======
void drawBootAnimation(uint32_t elapsed) {
    const uint32_t hoppingMs=2160;
    const uint32_t travel=elapsed<hoppingMs ? elapsed : hoppingMs;
    const int cx=72+88*travel/hoppingMs;
    const uint32_t phase=elapsed%720;
    const float lift=elapsed<hoppingMs ? sinf(phase*3.14159265f/720.0f) : 0.0f;
    const int height=(int)(30*lift);
    canvas.fillScreen(0x18C5);
    canvas.drawRoundRect(8,7,304,228,12,0x424B);
    canvas.setTextColor(0xFDD8); canvas.setTextSize(2);
    canvas.setCursor((SCREEN_W-canvas.textWidth("小猪婷"))/2,18);
    canvas.print("小猪婷");
    canvas.setTextSize(1);

    // Small pixel sparkles stay clear of the character and title.
    const int stars[][2]={{33,62},{239,74},{271,120},{39,142}};
    for(int i=0;i<4;++i) {
        int arm=((elapsed/180+i)%3==0) ? 5 : 3;
        uint16_t color=(i%2) ? 0xF6A6 : 0x9DDA;
        canvas.fillRect(stars[i][0]-arm,stars[i][1]-1,arm*2+1,3,color);
        canvas.fillRect(stars[i][0]-1,stars[i][1]-arm,3,arm*2+1,color);
    }
    canvas.fillRoundRect(37,180,246,10,5,0x2946);
    canvas.fillEllipse(cx,184,26-(int)(lift*8),4,0x1083);
    drawPixelPig(canvas,cx,136-height,MOOD_EXCITED,PIG_INTRO);
    if(elapsed<hoppingMs && phase>610) {
        canvas.fillRect(cx-36,177,7,3,0xBDF7);
        canvas.fillRect(cx+30,179,7,3,0xBDF7);
    }
    canvas.setTextColor(0xFFF1);
    const char* greeting=elapsed<hoppingMs ? "蹦蹦跳跳，来陪你啦！" : "今天也一起快乐成长吧";
    canvas.setCursor((SCREEN_W-canvas.textWidth(greeting))/2,198);
    canvas.print(greeting);
    canvas.setTextColor(0x9CF3);
    canvas.setCursor((SCREEN_W-canvas.textWidth("轻触屏幕跳过"))/2,218);
    canvas.print("轻触屏幕跳过");
    canvas.pushSprite(0,0);
}

void startBootAnimation() {
    bootAnimationActive=true;
    bootAnimationStarted=millis();
    bootAnimationLastFrame=bootAnimationStarted;
    drawBootAnimation(0);
}

bool updateBootAnimation() {
    if(!bootAnimationActive) return false;
    const uint32_t now=millis();
    const uint32_t elapsed=now-bootAnimationStarted;
    const bool skip=M5.Touch.getDetail(0).wasPressed() ||
                    M5.BtnA.wasClicked() || M5.BtnB.wasClicked() || M5.BtnC.wasClicked();
    if(elapsed>=BOOT_ANIMATION_MS || skip) {
        bootAnimationActive=false;
        // Consume the skipping gesture, including its later release event.
        ignoreTouchUntilRelease=M5.Touch.getCount()>0;
        btnCooldown=now+200;
        activeScreenBtn=-1;
        needRedraw=true;
        sayRandom(4200);
        drawIdleScreen();
    } else if(now-bootAnimationLastFrame>=33) {
        drawBootAnimation(elapsed);
        bootAnimationLastFrame=now;
    }
    return true;
}

// ====== setup & loop ======
void setup() {
    auto cfg = M5.config();
    cfg.serial_baudrate = 115200;
    M5.begin(cfg);
    M5.Display.setRotation(1);
    // Start in the living room: no visible pixels double as bezel keys.
    M5.setTouchButtonHeight(0);
    M5.Display.setFont(&fonts::efontCN_14);  // LCD 默认字体

    // 所有界面先画到 320x240 离屏画布，再一次性推送到 LCD。
    // 这样不会出现 fillScreen 后逐项绘制造成的肉眼闪烁。
    canvas.setColorDepth(M5.Display.getColorDepth());
    canvas.createSprite(SCREEN_W, SCREEN_H);
    canvas.setFont(&fonts::efontCN_14);
    canvas.setTextWrap(false);
    canvas.fillScreen(BLACK);
    canvas.pushSprite(0, 0);

    M5.Speaker.setVolume(64);
    randomSeed(esp_random());

    prefs.begin("pig_ting", false);
    muted = prefs.getBool(MUTE_KEY, false);
    studyTargetMinutes = prefs.getUShort(TARGET_KEY, 25);
    if (studyTargetMinutes < 5 || studyTargetMinutes > 180 || studyTargetMinutes % 5 != 0) {
        studyTargetMinutes = 25;
        prefs.putUShort(TARGET_KEY, studyTargetMinutes);
    }
    loadGame();
    bedroomLampOn=prefs.getBool("bed_lamp",true);
    loadQuests();
    loadAchievements();
    loginStreak=prefs.getUShort(LOGIN_STREAK_KEY,1);
    loginLastDate=prefs.getUInt(DAY_KEY,0);

    // M5.begin(cfg) already initializes the internal RTC with its I2C bus.
    // Calling Rtc.begin() without that bus can dereference null on hardware.
    loadStudyJournal();
    refreshCalendarClock(true);
    anchorStudyClock();
    loadWardrobe();
    loadSnackBasket();
    if(clockDate==study.lastDateKey) studyPay::submit(clockDate,study.todaySeconds);
    for (int i=0;i<PIG_SONG_COUNT;i++) if(PIG_SONGS[i].count) {musicSelection=i;break;}
    checkStudyDay();
    checkNewDay();
    startBootAnimation();

    Serial.println("小猪婷 v" PIG_TING_VERSION " 启动! " PIG_TING_RELEASE_DATE);
    Serial.printf("等级: %d, 经验: %d/%d\n", pet.level, pet.exp, expForLevel(pet.level));
}

void loop() {
    M5.update();
    updateClockSerial();
    if(updateBootAnimation()) { delay(1); return; }
    updateSfx();         // 非阻塞推进短音效
    updateMusic();
    updateSleepSnore();  // 睡眠时按间歇节奏播放呼噜声
    // A transient NVS error may outlast the round (including a level-up transition).
    if(unsaved2048Best && (uint32_t)(millis()-best2048LastTry)>=10000u) flush2048Best();
    updateDecay(); // Charge the elapsed interval before a completed study target changes state.
    updateStudyClock();  // 学习计时不依赖屏幕刷新帧率
    updateAmbientDialogue(); // 主界面定时显示不重复的纯文字对话

    // 处理事件队列
    int processed = 0;
    GameEvent evt;
    while (popEvent(evt) && processed < EVT_PROCESS_PER_TICK) {
        processEvent(evt);
        processed++;
    }

    // 每天检测
    static unsigned long lastDayCheck = 0;
    if (millis() - lastDayCheck >= 1000) {
        checkNewDay();
        if(!studyRunning) checkStudyDay();
        lastDayCheck = millis();
    }

    // 客厅的导航只用屏幕外的三个机身键，字样本身没有热区。
    handlePhysicalButtons();

    // 状态机分发
    switch (currentState) {
        case STATE_ROOMS:
        case STATE_HOME_TOOLS: updateHomePicker();break;
        case STATE_MUSIC:
            drawMusicScreen();
            if(currentState==STATE_MUSIC) needRedraw=false;
            break;
        case STATE_WARDROBE:
            handleWardrobeInput();
            if (currentState!=STATE_WARDROBE) break;
            if (needRedraw || millis()-lastDrawTime>150) {
                drawWardrobeScreen(); needRedraw=false; lastDrawTime=millis();
            }
            break;
        case STATE_PROFILE: {
            int btn=checkButton();
            if (btn==0) { pet.lastInteractTime=millis(); switchTo(STATE_STATUS); sayRandom(5000); break; }
            else if (btn==1) { switchTo(STATE_IDLE); break; }
            else if (btn==2) { pet.lastInteractTime=millis(); say("哼哼，听见了吗？|这是我开心的声音",5000); playSfx(SFX_PET); }
            if (needRedraw || millis()-lastDrawTime>250) {
                drawProfileScreen(); needRedraw=false; lastDrawTime=millis();
            }
            break;
        }
        case STATE_IDLE:
            handleIdleInput();

            // 抚摸若引发升级等状态变化，不要用客厅覆盖新页面。
            if (currentState != STATE_IDLE) {
                break;
            }

            if (needRedraw || millis() - lastDrawTime > 500) {
                drawIdleScreen();
                needRedraw = false;
                lastDrawTime = millis();
            }
            break;

        case STATE_STUDY:
            handleStudyInput();
            if (currentState != STATE_STUDY) break;
            if (needRedraw || millis() - lastDrawTime > 250) {
                drawStudyScreen();
                needRedraw = false;
                lastDrawTime = millis();
            }
            break;

        case STATE_BATH:
            drawBathScreen();
            break;
        case STATE_FEED:
            drawFeedScreen();
            break;

        case STATE_PLAY:
            drawPlayScreen();
            break;

        case STATE_STATUS:
            if (needRedraw || millis()-lastDrawTime>300) { drawStatusScreen(); needRedraw = false; lastDrawTime=millis(); }
            if (millis() > btnCooldown) {
                int btn = checkButton();
                if (btn == 0) {pet.lastInteractTime=millis();sayRandom(5000);}
                else if (btn == 1) switchTo(STATE_PROFILE);
                else if (btn == 2) {
                    if (studyUnlocked(30)) switchTo(STATE_ACHIEVEMENTS);
                    else {
                        say("成就墙还看不懂|学习30分钟解锁");
                        queueSfx(SFX_LOCKED);
                    }
                }
            }
            break;

        case STATE_QUESTS:
            if (needRedraw) { drawQuestsScreen(); needRedraw = false; }
            if (millis() > btnCooldown && checkButton() == 1) {
                switchTo(STATE_IDLE);
            }
            break;

        case STATE_ACHIEVEMENTS:
            if (needRedraw) {
                achvScroll = 0;  // 仅在进入成就界面时重置滚动
                drawAchievementsScreen();
                needRedraw = false;
            }
            if (millis() > btnCooldown) {
                int btn = checkButton();
                if (btn == 0) {
                    achvScroll = max(0, achvScroll - ACHV_VISIBLE);
                    drawAchievementsScreen();  // 直接重绘，不触发 needRedraw
                    btnCooldown = millis() + 200;
                } else if (btn == 1) {
                    switchTo(STATE_STATUS);
                } else if (btn == 2) {
                    achvScroll = min(max(0, ACHIEVEMENT_COUNT - ACHV_VISIBLE), achvScroll + ACHV_VISIBLE);
                    drawAchievementsScreen();
                    btnCooldown = millis() + 200;
                }
            }
            break;

        case STATE_SLEEP:
            handleSleepWakeInput();
            if(bedroomWaking) {
                unsigned long elapsed=millis()-bedroomWakeStart;
                if(elapsed>=BEDROOM_WAKE_MS) {switchTo(STATE_IDLE);break;}
                if(needRedraw || millis()-lastDrawTime>=33) {
                    drawBedroomWake(elapsed);needRedraw=false;lastDrawTime=millis();
                }
                break;
            }

            // handleSleepWakeInput() 可能已经成功唤醒并切换到 IDLE。
            // 不要在同一帧继续重画睡眠界面。
            if (currentState != STATE_SLEEP) {
                break;
            }

            // 睡眠页保持较低刷新率即可：
            // 星星、呼吸动画和连击进度仍然足够流畅。
            if (needRedraw || millis() - lastDrawTime > 250) {
                drawSleepScreen();
                needRedraw = false;
                lastDrawTime = millis();
            }
            break;

        case STATE_LEVELUP:
            drawLevelUpScreen();
            if (millis() - levelUpTime > 3000 && M5.Touch.getCount() > 0) {
                switchTo(STATE_IDLE);
            }
            break;
    }

    // 帧率控制：每一帧只在 loop() 开头调用一次 M5.update()。
    // 不要在这里再次 M5.update()，否则 wasPressed/wasHold/wasReleased
    // 这类只持续一个更新周期的触摸事件可能被提前推进掉。
    static unsigned long lastFrameTime = 0;
    unsigned long elapsed = millis() - lastFrameTime;
    if (elapsed < 16) {
        delay(16 - elapsed);
    }
    lastFrameTime = millis();
}
