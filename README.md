# DarkKeys

开机时自动关闭联想笔记本键盘背光的轻量小工具。

## 功能

- 每次登录 Windows 时把键盘背光设为关闭一次，然后立即退出（不常驻、无托盘、无定时器）
- 之后可随时用 Fn+Space 手动切换背光，完全不受干扰
- 一个简单的设置窗口，用来开关「开机自启动」
- 带「检查更新」按钮：发现新版本时显示下载链接，点击即可打开下载

## 使用方法

1. 把 `DarkKeys.exe` 放到一个固定目录（例如 `D:\Tools\DarkKeys\`）
2. 双击运行，勾选 **开机自启动**，点 **确定**
3. 完成。以后每次开机登录会自动关闭键盘背光

如果移动了 `DarkKeys.exe` 的位置，从新位置打开再点一次「确定」，自启路径会自动更新。

## 系统要求

- Windows 10 / 11 x64
- 适用于带 Lenovo Energy Management 驱动的小新 / IdeaPad / ThinkBook，或带 Lenovo Power Management 驱动的 ThinkPad

## 命令行

```
DarkKeys.exe /startup             登录自启用：关闭背光后退出
DarkKeys.exe /autostart on|off    开启 / 关闭开机自启动
```

## 卸载

打开 DarkKeys，取消勾选「开机自启动」，点「确定」即可。不写其他任何文件。

## 隐私

平时不联网；只有点击「检查更新」时才会访问 Gitee 的发行版接口。不写日志，不常驻。

## 构建

需要 MinGW-w64：

```sh
cd src
sh build.sh
```

编译产物输出到 `dist/DarkKeys.exe`。
