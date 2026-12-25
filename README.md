# 像素小店桌面时钟与蓝牙音箱

适配像素小店 V1.2.2 底板、V1.2.2B 机壳和微雪 ESP32-DEV-KIT-WROOM-32E-N4-M（4 MB Flash）。本目录独立于硬件工程。代码仓库为 [fei98/Bluetooth-speaker](https://github.com/fei98/Bluetooth-speaker)。

## 日常使用

1. 用主控 USB-C 数据线接电脑。只从这里供电。屏幕开机显示 `SYNC TIME`。
2. 在这台电脑上双击 [校时.cmd](校时.cmd)。收到 `SYNC UTC+08` 后会显示 24 小时制北京时间。默认 COM3、115200 波特。若端口变更，关闭其他串口工具，在本目录运行 `校时.cmd --port COM5`，将 COM5 换成实际端口。
3. 手机蓝牙连接 **Pixel Bakery**，选择它作为媒体输出。先把手机媒体音量调至约 25%，播放已有音频。播放时自动显示音乐页，暂停约两秒后回到数字时钟。请用手机调节音量，旋钮尚未启用。
4. 断电前先暂停播放，等屏幕回到星际时钟。固件和配对记录保存在 Flash，重启后需重新校时。没有独立带电池的 RTC。通电时 ESP32 独立走时，长期可能有漂移，可再次双击校时。无需联网。

## 星际穿梭时钟

左侧大字显示 24 小时制时分，右侧青色小字为秒数。右上角蓝牙图标在手机连接后变亮。星光从行星后方飞出，亮点沿星环绕行。暂停音乐后直接恢复当前时间。未校时显示横杠和 `SYNC TIME`。

背景由 `art/orbit.py` 生成，`src/orbit.h` 在设备上计算运动轨迹和遮挡关系。每帧按 16×8 像素的小块刷新星光，时间变化时单独刷新对应数字。串口中的 ORBIT 统计累计绘制帧数、当帧刷新像素数和动画缓冲溢出次数。

时钟采用固定 UTC+8。校时程序从电脑系统时间读取时间戳并转换为北京时间，每次发送毫秒数。串口协议为大写 T、8 位十进制当日毫秒数、换行符。时钟在 24 小时处回绕。未校时时显示横杠，蓝牙仍可连接。

## 安卓酷狗歌词

打开酷狗音乐的「车载蓝牙歌词」开关。部分版本在「我的 → 右上角菜单 → 设置 → 桌面与歌词」下。用有歌词的歌曲试播，切换歌曲后观察画面。手机负责决定推送哪些文字，设备不联网搜索、保存或预置歌曲的歌词。

音频通过 A2DP 传输。`src/metadata.h` 通过 AVRCP 查询标题、歌手、专辑，并订阅曲目变化。手机将每句歌词放在这些字段中时，设备会同步显示。只收到固定曲目信息时显示歌名和歌手，未收到文字时显示 MUSIC。串口中的 META 只记录字段编号、字节数和计数，编号 0、1、2 分别代表标题、歌手、专辑。

音乐页采用[月薪喵捂鼻扇风动画](art/dance.py)，按用户提供的截图和参考视频中的关键姿势描摹。小猫在胸前扇风，左右换步。每 100 毫秒推进一帧，每四帧根据本机音频峰值调整一次步幅。动作随声音强弱变化，未做歌曲节拍识别。两侧保留音量条。主文字最多两行，每行可显示 14 个全宽汉字，长度超限时显示省略号。字库未覆盖的字符显示问号。

在开发环境里执行 `python tools/dance_preview.py` 可生成 480×320 的无声预览 `local/dance_v2.gif`。预览使用模拟音量和示例文字，设备上使用手机提供的音频和文字。`DANCE poses` 统计已绘制的姿势，`stride` 为步幅等级。相同姿势复用数据，刷新时仅重画有变化的区域。

## 硬件与固件

| 部件 | 接线与实现 |
| --- | --- |
| 屏幕 | 480×320 ST7796，CS13、RST26、DC14、MOSI23、SCK18、MISO19、BL16。只写 SPI，8 MHz，RGB565。 |
| 实装方向 | 参考 LCDWIKI MSP3525 的初始化序列，开启反显。实装相对裸屏旋转 180°，方向寄存器用 `0xE8`。GPIO13 和 14 开机明确切换到 GPIO 功能。 |
| 蓝牙 | 经典蓝牙 A2DP Sink，使用 Arduino-ESP32 内置的 ESP-IDF Bluedroid。手机负责提供音频，设备不保存音频。 |
| 喇叭 | MAX98357A，8 Ω 2 W。BCLK25、LRCLK33、DIN32。左右声道取平均后以 20% 增益发到两个声道，起播渐入。先输出 I²S 静音帧，再把 GPIO21 拉低。 |
| 电源 | 上电先拉低 GPIO22，GPIO21 高电平静音，背光和 GPIO17 关闭。待外设电源稳定再驱动屏和功放。GPIO17 始终保持低电平，灯带不接。TP5 不接主控。 |

## Windows 开发

本机工具安装在 `%LOCALAPPDATA%\PixelShopTools`，不依赖旧 RAM 测试临时目录。新电脑可用 Python 3.13 创建同路径虚拟环境并安装 [requirements.txt](requirements.txt)。在固件目录用 PowerShell 执行以下命令，已有环境从加载 env.ps1 开始。

```powershell
python -m venv "$env:LOCALAPPDATA\PixelShopTools\venv"
. .\tools\env.ps1
python -m pip install -r requirements.txt
pio run -e shop
```

- 歌词版需安装最新的 `requirements.txt`。构建前 `tools/assets.py` 会自动生成插画和中文字库。默认使用 Windows 的 `C:/Windows/Fonts/NotoSansSC-VF.ttf`，也可通过 `PIXEL_SHOP_FONT` 指定同款可变字体的绝对路径。字库遵循 [SIL OFL 1.1](fonts/OFL.txt)，分发固件时请附上该许可。构建产物在 `local/` 中，无需提交。
- `src/main.cpp` 负责校时和状态显示，`src/face.h` 保留给独立 RAM 测试。`src/display.h` 控制屏幕，`src/speaker.h` 管理蓝牙、音频缓冲和 I²S 输出，`src/music.h` 负责音乐页。
- 编译固件生成素材后，可用 C++14 编译器构建 `tools/orbit_check.cpp` 做电脑端测试。在固件根目录运行测试程序并传入输出路径 `local/clock-frames.raw`，再运行 `python tools/orbit_preview.py`，生成 `local/orbit-firmware.gif`。这是由固件绘制代码生成的预览，实际屏幕帧率以串口统计为准。
- 运行 `python tools/sync.py --seconds 60 > local/session.log` 校时并观察 60 秒。运行 `python tools/report.py local/session.log` 检查时间连续性、运行时间回退和音频统计。只在一个进程中打开串口。
- `up` 为开机毫秒，`sec` 为北京时间当日秒数，`bt=4` 表示正在输出。累计计数中 `frames` 为 I²S 写入帧，`nz` 为非零帧，`drop` 统计未送达帧，`gap` 统计等待音频超时。暂停附近也可能遇到缓冲读空。实际出声和画面仍需现场确认。
- 独立 RAM 测试可用 `.\tools\build_ram.ps1` 编译，`python tools/ram_test.py` 加载。会复位并中断现有应用。仅 RAM 测试和初始备份读取本机 `local/usb-serial.txt` 中的 USB 序列号来核验目标。

## Flash 与恢复

本机已完成首烧。后续在授权范围内更新时，先暂停播放、关闭串口监测，编译成功后执行 `python tools/flash.py --app`。该脚本检查两份出厂备份、芯片身份和分区表，只写应用起始地址 `0x10000`。不要用首烧流程更新。

初次备份脚本 `tools/backup.py` 对原板读取两遍 4 MB，比较全部字节及芯片校验值，校验引导、分区和应用。首烧模式 `--initial` 要求芯片内容仍与出厂备份一致，写引导、分区、空白 NVS、OTA 数据和固件。首次烧录后该前提不再成立。

`local/factory/` 内含两份完整镜像与 `verified.json`。恢复前需核对芯片身份、两份文件的 SHA-256 和长度 4,194,304 字节。恢复会覆盖当前固件和配对记录，须另行确认。恢复目标为原板 Flash 的 `0x000000`，写入完整原始镜像，保持镜像头参数并在重启前比对整片校验值。本次未执行恢复试写。

`local/` 含设备专属备份、串口记录和已验收的本机构建产物，不进入 Git。不要公开出厂备份或把它作为应用固件分发。
