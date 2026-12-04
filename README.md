# Pig Ting · 小猪婷

小猪婷是运行在 **M5Stack Core2** 上的离线像素电子宠物。它用内置时钟记录专注时长和打卡天数，按学习进度解锁装扮、对话和小游戏。仓库包含 Arduino 固件源码、使用同一份游戏逻辑的 Windows 仿真器，以及装扮、台词、音效和音乐的生成工具。

**[阅读《小猪婷使用说明书》](docs/manual/README.md)** · [下载 Windows 仿真器](https://github.com/HoseaZou/Pig_Ting/releases/latest)

### 上海外滩窗景

| 白天 · 06:00 起 | 夜晚 · 18:00 起 |
| :---: | :---: |
| ![白天，窗外的东方明珠与黄浦江](docs/shanghai-day.png) | ![夜晚，东方明珠亮灯后的江景](docs/shanghai-night.png) |

## 快速开始

| 用途 | 方法 |
| --- | --- |
| 在 Windows 上运行 | 从 [最新 Release](https://github.com/HoseaZou/Pig_Ting/releases/latest) 下载 Windows x64 压缩包，解压到可写目录，双击 `Play.cmd`。无需 Arduino IDE、Node.js 或编译器。 |
| 在 M5Stack Core2 上运行 | 克隆仓库到 `Pig_Ting` 文件夹。在 Arduino IDE 中安装 M5Stack 的 ESP32 开发板包、M5Unified 和 M5GFX，打开 `Pig_Ting.ino`，选择 **M5Stack-Core2** 和设备对应的串口后上传。请勿启用全片擦除，以保留已有存档。 |
| 修改后在电脑上测试 | 安装 Node.js 和支持 C++17 的 MinGW-w64，将 `g++` 加入 PATH，双击 `Start-Simulator.cmd` 重新构建并启动。 |

## 功能

- **学习计时**：目标可设为 5–180 分钟，支持暂停、每日记录和累计打卡。每累计学习 5 分钟奖励 100 金币，每日上限 500。
- **宠物养成**：管理饱腹、开心、精力和清洁四项属性，支持抚摸、洗澡、睡眠、装扮和电子旋律播放。
- **厨房和菜场**：用金币购买 19 种原料，使用共享冰箱备菜、烹饪或制作点心。
- **小游戏**：滑动操作的 2048 和限时翻牌配对，分别记录最高分。
- **窗景**：10 个地点，包括上海外滩。每天 06:00 切换到白天，18:00 切换到夜晚。

## 自定义工具

| 文件 | 用途 |
| --- | --- |
| [customization/pig.json](customization/pig.json) | 修改装扮、台词和宠物音效 |
| [customization/songs.json](customization/songs.json) | 编辑歌单和音符，或指定要导入的 MIDI 旋律轨 |
| [Generate-Customization.cmd](Generate-Customization.cmd) | 运行两个 Node.js 生成器，生成固件和仿真器共用的资源头文件 |

生成资源后需要重新编译；现成的 EXE 不会自动读取修改后的 JSON。仓库已包含默认资源头文件，直接编译默认固件不需要 Node.js。

[图文使用说明书](docs/manual/README.md) · [操作速查](GUIDE.md) · [仿真器操作与测试](simulator/README.md) · [装扮与台词配置](customization/README.md) · [音乐及 MIDI 导入](customization/MUSIC.md)
