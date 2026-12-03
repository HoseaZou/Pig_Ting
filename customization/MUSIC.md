# 小猪婷的电子旋律音乐盒

在客厅主页按物理 A 或屏幕 A“生活手册”，再点“唱歌”。默认选中第一个有旋律的曲目，音乐页内 A/C 或屏幕两侧按钮切歌，B 或中间按钮播放/暂停；右上“返回”退出，扬声器图标静音。静音会暂停歌曲，解除静音后需要手动点播放。退出即停止，不在学习或睡眠页后台唱歌。

当前内置五首可播放原创电子曲：《花瓣星河》《极光舞步》《梦境泡泡》《星糖漫游》和《小猪散步》。使用非阻塞单音电子音，猪猪随节奏播放期间跳动。

之前的三个空歌曲位置现在使用三首原创曲名；原先的《花之舞》《漠河舞厅》《Dreamland》（Glass Animals）名称不再出现在默认歌单中，避免把原创旋律误认为原曲。你仍然可以用下方 MIDI 导入流程替换成自己拥有权限的素材。

## 方法一：直接写音符

编辑本目录 `songs.json`。每首歌的 `notes` 是 `[MIDI 音高, 时值毫秒]` 列表：60=C4、69=A4、72=C5；0 表示休止。例如：

```json
{
  "id":"my_song",
  "title":"我的小曲",
  "artist":"自己创作",
  "notes":[[72,250],[76,250],[79,500],[0,250],[72,750]]
}
```

可以新增对象，或把任意原创曲目的 `notes` 替换成你准备的旋律。只改标题不会自动获得相应歌曲。

支持 1–24 首、每首最多 4000 个音符/休止，总计最多 16000 个。音高为 21–108 或 0；每个时值为 1–60000 毫秒，整曲最多 20 分钟。标题和作者各不超过 14 字符；`id` 必须是唯一的小写字母开头标识符，后面可用小写字母、数字、下划线。

## 方法二：导入 MIDI 主旋律

把你有权使用的 `.mid` 文件放在本目录下，例如 `customization/midi/dreamland.mid`。这是本地导入工具，不会搜索或下载音乐。

在项目根目录运行以下命令查看音轨（编号从 **0** 开始）：

```powershell
node customization/music.mjs --inspect customization/midi/dreamland.mid
```

会显示每条轨的名称、音符数量和通道。找出只有主旋律的轨，把歌曲改为：

```json
{
  "id":"dreamland",
  "title":"Dreamland",
  "artist":"Glass Animals",
  "midi":"midi/dreamland.mid",
  "track":1,
  "channel":0
}
```

`track:1`、`channel:0` 只是示例，需要按自己的文件填写；不需要通道过滤时可省略 `channel`。使用 `midi` 时不要再填非空 `notes`。路径相对于 `customization`，不能指向该目录之外。

支持标准格式 0/1、PPQN 计时 MIDI，正确转换速度变化、音符持续时长和休止。不支持 SMPTE 计时、格式 2、踏板延音、伴奏混音、原 MIDI 乐器音色。多声部重叠会报错，请在音乐编辑器中导出**单声部主旋律**，或选择独立的旋律轨/通道；工具不会擅自挑一个音当作原曲。MP3/WAV 不能直接作为旋律导入，改扩展名也不行。

## 生成与运行

保存配置后，双击根目录 `Generate-Customization.cmd`，或运行：

```powershell
node customization/music.mjs
```

输出根目录的 `music_assets.h`，只包含紧凑的频率/时值数据，不嵌入整首 PCM，也不需要 SD 卡。生成器校验全部歌单后才替换该头文件；无效 MIDI 或配置不会覆盖已有音乐资源。

然后双击 `Start-Simulator.cmd` 自动重新生成、编译并启动。Arduino 上传前也要先生成；固件使用已保存的头文件，不会在设备上解析 MIDI。音乐实际音色和音量仍需 Core2 实机试听。

暂停后从当前音符开头继续，进度按完成的音符累计，所以不是逐采样定位。切歌、退出和重启都会清除播放进度。歌曲播放不计入学习时长，也不会刷经验。

## 自检

```powershell
node customization/music.mjs --check
node --test customization/music.test.mjs
powershell.exe -NoProfile -ExecutionPolicy Bypass -File simulator/build.ps1 -Test
```

测试覆盖三首原创曲目资源、MIDI 速度变化、休止、running status、通道过滤、多声部拒绝、截断文件、无效时值，以及桌面播放/暂停/续播/静音/切页停止/结束重播。仿真回归测试使用默认歌曲顺序；重排或删除默认歌曲时需要调整测试预期，普通运行不受影响。
