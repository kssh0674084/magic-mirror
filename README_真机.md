# Video Stream VR — PICO 真机安装与联调清单

## 1. 产物

| 文件 | 说明 |
|---|---|
| `Binaries/Android/JoyMirror-arm64.apk` | 主 APK（约 100MB） |
| `Binaries/Android/main.1.com.videostream.joymirror.obb` | 资源包（约 50MB） |
| `Binaries/Android/Install_JoyMirror-arm64.bat` | 一键安装（adb install APK + push OBB） |
| `Binaries/Android/Uninstall_JoyMirror-arm64.bat` | 卸载 |

包名：`com.videostream.joymirror`

## 2. 设备与网络

- 支持机型：PICO 4 / PICO 4 Ultra（OpenXR + `XR_PICO_camera_image`）
- 头显和 GPU 机器（10.0.1.116）连同一个 Wi-Fi/局域网
- 先在头显浏览器打开 `http://10.0.1.116:8080/` 确认能连通

## 3. 开启开发者模式

1. PICO 设置 → 通用 → 关于本机 → 连续点击「软件版本号」7 次
2. 设置 → 开发者 → 打开「USB 调试」
3. USB 连电脑，命令行执行 `adb devices`，能看到设备即可

## 4. 安装

双击 `Binaries/Android/Install_JoyMirror-arm64.bat`，或手动：

```bat
adb install -r Binaries\Android\JoyMirror-arm64.apk
adb push Binaries\Android\main.1.com.videostream.joymirror.obb /sdcard/Android/obb/com.videostream.joymirror/
```

首次启动如果弹出相机权限，选择「允许」。

## 5. 玩法与操作

- 左手柄上方出现悬浮大屏（镜像屏），跟随左手移动
- **左手摇杆**：菜单里上下选择
- **左手扳机**：确认 / 进入子菜单
- **左手菜单键**：返回
- **右手摇杆**：上下=放大缩小，左右=拉近拉远
- **右手扳机**：拍照（保存当前编辑后的原始帧）
- 菜单：人物替换（黑西装少年/古装白衣/动漫长发/红围巾萌娃）、风格切换（像素风/动漫风）、相册、设置
- 设置里可以改服务器（116 / A40 / 自定义 IP 键盘）

## 6. 常见问题

| 现象 | 处理 |
|---|---|
| 画面显示「等待人脸入镜」 | 让画面里出现人脸 |
| 右上角「未连接」 | 检查 Wi-Fi 和 116 服务；设置 → 重新连接并重启会话 |
| 一直显示彩色测试图案 | 相机权限未授予，或该机型不支持透视相机扩展；到设置里允许相机权限后重开 |
| 画面卡顿 | 设置里把分辨率降到 840×480、画质 60 |
| 保存的照片在哪 | 头显内 `Android/data/com.videostream.joymirror/files/JoyMirror/Saved/Photos/`，可 `adb pull` |

## 7. 联调顺序建议

1. 先确认 APK 能启动、菜单能用手柄操作
2. 再确认状态能到「模型已就绪」（说明推流和服务器都通）
3. 然后看透视相机是否出画面（不是测试图案）
4. 最后测拍照、相册、切换风格
