# 魔法屏幕 · Magic Mirror

PICO Space Program 2026 参赛作品。

用 PICO 头显的透视相机作为输入，经过实时视频编辑处理后，把画面显示在一块跟随左手柄的悬浮“魔法屏幕”上。

![Magic Mirror](docs/screenshot.png)

- 左手柄：悬浮大屏 + 菜单
- 右手柄：放大缩小 / 拉近拉远 / 拍照
- 输入：头显透视相机（真机）；编辑器/模拟器回退到内置测试视频或测试图案
- 输出：840×480 实时风格化画面 + 可保存的编辑后原始帧

## 功能

- **人物替换**：黑西装少年 / 古装白衣 / 动漫长发 / 红围巾萌娃（参考图实时换人，背景保持不变，无需人物检测）
- **风格切换**：像素风 / 动漫风
- **相册**：拍照保存编辑后的原始帧，头显内可预览
- **设置**：切换服务器（116 / A40）、自定义 API 地址（VR 内完整键盘，支持 `host:port` 或 `ws://host:port/ws`）、分辨率、画质、重连
- **桌面测试模式**：无头显时自动切换为鼠标可点的 2D 面板；`Tab` 可在 2D 与 3D 悬浮面板之间切换

## 操作

| 输入 | 功能 |
|---|---|
| 左摇杆 / 方向键 | 菜单选择 |
| 左扳机 / Enter | 确认、进入子菜单 |
| 左菜单键 / M | 返回 |
| 右摇杆（上下） / W、S | 屏幕放大缩小 |
| 右摇杆（左右） / A、D | 屏幕拉近拉远 |
| 右扳机 / F | 拍照 |
| Tab（桌面） | 2D / 3D 预览切换 |

## 架构

```
PICO passthrough camera (XR_PICO_camera_image, RGBA)
        │  UJMCameraSource: crop/scale -> 840x480 JPEG
        ▼
UJMStreamClient  ── WebSocket (JPEG 帧) ──►  实时编辑服务
        ▲                                      │
        └────────  处理后的 JPEG 帧  ◄──────────┘
        │
        ▼
UTexture2D ──► UJMMirrorWidget（Slate，世界空间面板 + 2D 测试面板）
```

- 引擎：Unreal Engine 5.7（C++）
- XR：PICO OpenXR SDK 6.0.0（`Plugins/PICOOpenXR`，Source 已包含）
- 服务：WebSocket 实时编辑服务（地址可配置）
- 分辨率：840×480（24 的倍数），JPEG 上行/下行

## 目录

```
JoyMirror.uproject
Config/                 引擎/Android 配置
Source/JoyMirror/       C++ 源码
  JMCameraSource.*      PICO 透视相机取帧 + JPEG 编码（含测试帧回退）
  JMStreamClient.*      WebSocket 客户端（start / 推帧 / 收帧 / 重连）
  JMMirrorWidget.*      纯 Slate 面板（状态栏 + 视频 + 菜单 + 弹层）
  JMPlayerController.*  菜单状态机、鼠标/手柄输入、拍照、面板跟随
  JMPawn.*              HMD + 左右手柄 + 世界空间面板组件
Content/TestFrames/     桌面/无相机时的测试视频帧（840×480）
Plugins/PICOOpenXR/     PICO Unreal Integration SDK 6.0.0（UE_5.7，Source）
run_desktop.bat         桌面测试启动脚本
README_测试.md           桌面测试说明
README_真机.md           真机安装/联调清单
```

## 构建

### 桌面（编辑器）

1. 安装 UE 5.7 与 Visual Studio 2022（C++ 工具链）
2. 打开 `JoyMirror.uproject`，等待插件/模块编译完成
3. 点 Play，或双击 `run_desktop.bat`

### Android（PICO 真机）

需要：

- Android SDK（platform 35、build-tools 35.0.0）
- NDK 27.2.12479018
- JDK 17

```bash
export JAVA_HOME=/path/to/jdk-17
export ANDROID_HOME=/path/to/Android/Sdk
export NDKROOT=$ANDROID_HOME/ndk/27.2.12479018
export SDKROOT=$ANDROID_HOME

"<UE_5.7>/Engine/Build/BatchFiles/RunUAT.bat" BuildCookRun \
  -project="JoyMirror.uproject" -platform=Android -cookflavor=ASTC \
  -clientconfig=Development -build -cook -stage -package -apk \
  -archivesubdir=Android -utf8output -nocompileeditor
```

产物在 `Binaries/Android/`：`JoyMirror-arm64.apk`、`main.1.com.videostream.joymirror.obb`、安装脚本。
安装步骤见 [README_真机.md](README_真机.md)。

## 服务连接

默认连接 `ws://10.0.1.116:8080/ws`，可在应用内「设置 → 自定义 API 地址」修改。
客户端通过 WebSocket 发送 JPEG 帧并接收处理后的 JPEG 帧。

## 已知限制

- 模拟器没有真实透视相机：PICO 模拟器的相机扩展设备创建会失败，应用自动回退到 `Content/TestFrames` 测试视频；真机使用 `XR_PICO_camera_image`
- 模拟器里手柄不被追踪：面板会自动放到头显正前方（真机跟随左手柄）
- 仓库不包含 `Plugins/PICOOpenXR/Binaries`（596MB 预编译库），首次打开会由 UBT 从 Source 编译

## 参赛

PICO Space Program 2026 · 团队作品

PICO SDK：[PICO-Unreal-Integration-SDK](https://github.com/Pico-Developer/PICO-Unreal-Integration-SDK)（6.0.0 / UE_5.7）
