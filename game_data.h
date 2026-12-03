// game_data.h - 宠物游戏数据定义
// 借鉴 PORKCHOP 的 RPG 系统设计：等级/头衔/情绪/任务/成就

#pragma once

// ====== 屏幕常量 ======
#define SCREEN_W 320
#define SCREEN_H 240

// ====== RGB565 颜色常量 ======
#define BLACK   0x0000
#define WHITE   0xFFFF
#define RED     0xF800
#define GREEN   0x07E0
#define YELLOW  0xFFE0
#define CYAN    0x07FF
#define MAGENTA 0xF81F
#define PINK    0xFD9F
#define DARKGREY 0x7BEF

// ====== 等级系统 ======
#define MAX_LEVEL 50
#define TITLES_COUNT 10

// 10个职业头衔，每5级晋升一次
const char* TITLES[TITLES_COUNT] = {
    "小猪仔",    // Lv1-5
    "贪吃猪",    // Lv6-10
    "活力猪",    // Lv11-15
    "机灵猪",    // Lv16-20
    "勇敢猪",    // Lv21-25
    "智慧猪",    // Lv26-30
    "皇家猪",    // Lv31-35
    "传奇猪",    // Lv36-40
    "神话猪",    // Lv41-45
    "猪神"       // Lv46-50
};

// 升级所需经验：指数曲线，越后期越难
int expForLevel(int level) {
    return level * 100 + (level * level * 20);
}

// 根据等级返回头衔索引
int titleIndex(int level) {
    int idx = (level - 1) / 5;
    if (idx >= TITLES_COUNT) idx = TITLES_COUNT - 1;
    return idx;
}

// ====== 情绪系统 ======
enum Mood {
    MOOD_HAPPY,     // 开心 - 喂食/玩耍后
    MOOD_BORED,     // 无聊 - 长时间无互动
    MOOD_HUNGRY,    // 饥饿 - 饥饿值低
    MOOD_SLEEPY,    // 困倦 - 精力低
    MOOD_EXCITED,   // 兴奋 - 升级/成就解锁
    MOOD_SAD        // 难过 - 被忽视太久
};

const char* moodName(Mood m) {
    switch (m) {
        case MOOD_HAPPY:   return "^_^";
        case MOOD_BORED:   return "-_-";
        case MOOD_HUNGRY:  return ">_<";
        case MOOD_SLEEPY: return "@_@";
        case MOOD_EXCITED: return "*_*";
        case MOOD_SAD:     return "T_T";
    }
    return "?_?";
}

// ====== 游戏状态机 ======
enum GameState {
    STATE_IDLE,         // 主界面，显示宠物
    STATE_STUDY,        // 学习计时与智慧成长
    STATE_FEED,         // 喂食小游戏
    STATE_PLAY,         // 玩耍小游戏
    STATE_STATUS,       // 查看详细状态
    STATE_QUESTS,       // 每日任务
    STATE_ACHIEVEMENTS, // 成就墙
    STATE_SLEEP,        // 睡觉/充电
    STATE_LEVELUP,      // 升级动画
    STATE_WARDROBE,
    STATE_PROFILE,
    STATE_MUSIC,
    STATE_BATH,
    STATE_ROOMS,
    STATE_HOME_TOOLS
};

const char* stateName(GameState s) {
    switch (s) {
        case STATE_IDLE:         return "主界面";
        case STATE_STUDY:        return "学习";
        case STATE_FEED:         return "喂食";
        case STATE_PLAY:         return "玩耍";
        case STATE_STATUS:       return "聊聊 · 近况";
        case STATE_QUESTS:       return "任务";
        case STATE_ACHIEVEMENTS: return "成就";
        case STATE_SLEEP:        return "睡觉";
        case STATE_LEVELUP:      return "升级!";
        case STATE_WARDROBE:     return "装扮";
        case STATE_PROFILE:      return "档案";
        case STATE_MUSIC:        return "唱歌";
        case STATE_BATH:         return "浴室";
        case STATE_ROOMS:        return "切换房间";
        case STATE_HOME_TOOLS:   return "生活手册";
    }
    return "?";
}

// ====== 事件总线 ======
// 借鉴 PORKCHOP 的 EventBus：产生者和消费者解耦
enum EventType {
    EVT_NONE,
    EVT_FEED_SUCCESS,     // 喂食成功
    EVT_FEED_MISS,        // 喂食失败
    EVT_PLAY_SUCCESS,     // 玩耍成功
    EVT_PLAY_MISS,        // 玩耍失败
    EVT_LEVEL_UP,         // 升级
    EVT_ACHIEVEMENT_UNLOCK, // 成就解锁
    EVT_QUEST_COMPLETE,   // 任务完成
    EVT_MOOD_CHANGE,      // 情绪变化
    EVT_HUNGER_LOW,       // 饥饿警报
    EVT_ENERGY_LOW,       // 精力警报
    EVT_NEW_DAY,          // 新的一天（触发每日任务刷新）
    EVT_TASTE_MYSTERY
};

// ====== 学习成长系统 ======
// 单独存档，避免改变 PetState 后破坏旧版 NVS 数据。
#define STUDY_SAVE_MAGIC 0x54554750UL  // "PGUT"
#define STUDY_SAVE_VERSION 1

struct StudyData {
    uint32_t magic;
    uint16_t version;
    uint16_t reserved;
    uint32_t totalSeconds;
    uint32_t todaySeconds;
    uint32_t longestSession;
    uint32_t completedSessions;
    uint32_t lastDateKey;
};

enum KnowledgeStage {
    KNOWLEDGE_CURIOUS,
    KNOWLEDGE_BEGINNER,
    KNOWLEDGE_LEARNER,
    KNOWLEDGE_SMART,
    KNOWLEDGE_WISE,
    KNOWLEDGE_STAGE_COUNT
};

const uint16_t KNOWLEDGE_MINUTES[KNOWLEDGE_STAGE_COUNT] = {0, 5, 15, 30, 60};
const char* KNOWLEDGE_NAMES[KNOWLEDGE_STAGE_COUNT] = {
    "好奇宝宝", "识字小猪", "勤学小猪", "聪明小猪", "智慧小猪"
};

int knowledgeStageForSeconds(uint32_t seconds) {
    uint32_t minutes = seconds / 60;
    int stage = KNOWLEDGE_CURIOUS;
    for (int i = 1; i < KNOWLEDGE_STAGE_COUNT; i++) {
        if (minutes >= KNOWLEDGE_MINUTES[i]) stage = i;
    }
    return stage;
}

#define EVT_QUEUE_SIZE 32
#define EVT_PROCESS_PER_TICK 16

struct GameEvent {
    EventType type;
    int data;  // 附加数据，如获得的经验值
};

// ====== 每日任务 ======
#define DAILY_QUEST_COUNT 3
#define QUEST_TYPES 6

enum QuestType {
    QUEST_FEED,       // 喂食X次
    QUEST_PLAY,       // 玩耍X次
    QUEST_PET,        // 抚摸X次
    QUEST_HAPPINESS,  // 幸福度达到X
    QUEST_LEVEL,      // 等级达到X
    QUEST_INTERACT    // 总互动X次
};

struct Quest {
    QuestType type;
    int target;
    int progress;
    bool completed;
    bool claimed;
};

const char* questDesc(QuestType t, int target) {
    static char buf[40];
    switch (t) {
        case QUEST_FEED:      sprintf(buf, "喂食%d次", target); break;
        case QUEST_PLAY:      sprintf(buf, "玩耍%d次", target); break;
        case QUEST_PET:       sprintf(buf, "抚摸%d次", target); break;
        case QUEST_HAPPINESS: sprintf(buf, "开心度达%d%%", target); break;
        case QUEST_LEVEL:     sprintf(buf, "达到%d级", target); break;
        case QUEST_INTERACT:  sprintf(buf, "互动%d次", target); break;
    }
    return buf;
}

// ====== 成就系统 ======
#define ACHIEVEMENT_COUNT 12

struct Achievement {
    const char* name;
    const char* desc;
    int checkId;  // 检查条件ID
    bool unlocked;
};

// 成就检查条件ID对应：
// 0=首次喂食, 1=首次玩耍, 2=Lv5, 3=Lv10, 4=Lv25, 5=Lv50
// 6=完成首个任务, 7=全任务完成, 8=互动100次, 9=互动500次
// 10=幸福度满, 11=连续3天登录
Achievement ACHIEVEMENTS[ACHIEVEMENT_COUNT] = {
    {"初次喂食",  "第一次喂食",         0,  false},
    {"玩伴",      "第一次玩耍",         1,  false},
    {"成长中",    "达到5级",            2,  false},
    {"少年猪",    "达到10级",           3,  false},
    {"老练猪",    "达到25级",           4,  false},
    {"猪传奇",    "达到50级",           5,  false},
    {"任务大师",  "完成首个任务",       6,  false},
    {"任务英雄",  "完成所有日常任务",   7,  false},
    {"社交猪",    "互动100次",         8,  false},
    {"猪明星",    "互动500次",         9,  false},
    {"快乐猪",    "达到100%%开心",     10, false},
    {"忠诚猪",    "连续登录3天",        11, false}
};

// ====== 宠物核心数据结构 ======
struct PetState {
    // 成长
    int exp;
    int level;
    // 属性值 0-100
    int hunger;     // 饱腹度，100=吃饱，随时间下降
    int energy;     // 精力，100=精力充沛，活动消耗
    int happiness;   // 幸福度，100=最开心
    int clean;       // 清洁度
    // 情绪
    Mood mood;
    // 统计
    int totalFeeds;
    int totalPlays;
    int totalPets;
    int totalInteracts;
    int loginDays;
    int lastLoginDay;  // 上次登录的天数（用于连续登录判断）
    // 时间
    unsigned long lastInteractTime;
    unsigned long lastDecayTime;  // 上次属性衰减时间
};
