![Desktop Vine · 把今天敲下的字，种在桌边](docs/cover.png)

# Desktop Vine · 桌边葡萄藤

在 Windows 任务栏上种一小块菜地。你敲键盘，葡萄就沿着屏幕边缘抽出新叶；等你停下来，园丁猫会挎着水壶巡视，有时也会自己放一会儿风筝。

**[下载 Windows 安装包 ↓](https://github.com/shenruilin/DesktopVine/releases/latest/download/DesktopVine-Setup-x64.exe)**　·　[单文件版](https://github.com/shenruilin/DesktopVine/releases/latest/download/DesktopVine.exe)　·　[发行记录](https://github.com/shenruilin/DesktopVine/releases)　·　[English](README.en.md)

![实际游戏动图：沿藤长出的西瓜，给萝卜浇水、随后放风筝的小猫](watermelon-idle.gif)

## 第一块菜地

1. 在 Windows 10 / 11 x64 上安装并打开 **Desktop Vine**。第一次启动，任务栏旁会出现土豆、萝卜和葡萄。
2. 像平时一样打字。空格也算一次，每天的按键数可以在托盘菜单里查看。把鼠标放在泥土上按住片刻，看看地下长出了什么，松手就能放下。
3. 想换个位置，按住泥土直接拖走。松手后菜地会落回任务栏，已经长出的葡萄藤也会随支撑位置慢慢调整。
4. 右键植物或点托盘里的葡萄图标，可以换种、收获、查看果实筐，也能关闭字母飘动和登录自启。退出后，下次从上一次的生长进度继续。

## 你会在桌边看到什么？

| 葡萄沿屏幕边缘结果 | 掀起泥土，看看根系 |
| --- | --- |
| ![葡萄梗连接着果串，葡萄逐渐转色](grape-trusses.gif) | ![抬起土层露出萝卜和土豆，再缓缓放下](raised-bed.gif) |
| 葡萄先沿侧边往上爬，拐过屏幕顶角才挂果。 | 叶子在地上舒展，萝卜和土豆藏在地表下面。 |

三格土地可以搭配七种植物。**葡萄、樱桃番茄、圆叶牵牛**种在最右格；**土豆、萝卜、西瓜、南瓜**可以种在任意一格。瓜藤顺着任务栏横着爬，开花时有小蜜蜂来访。收获交给园丁猫，它会把果实送进筐里。

## 关于按键与存档

游戏通过 Windows Raw Input 在后台计算按键次数。开启飘字时，最近的英文字母和空格会在内存中短暂停留，用来绘制动画。存档只在本机，保存计数、植物、收获和偏好，不保存输入文本。**暂停计数**可从托盘菜单打开。

## 自己编译

在 Windows x64 上准备带有 `g++` 和 `windres` 的 LLVM-MinGW 工具链，用 PowerShell 运行：

```powershell
.\build.ps1
```

生成的程序在 `dist\DesktopVine.exe`。构建脚本会运行内置自检。制作安装包时安装 Inno Setup 6，再运行 `.\build.ps1 -Installer`；这一步会获取固定版本的简体中文安装向导翻译并校验 SHA-256。

如果这块小菜地在你的桌面安了家，欢迎点一颗 **Star**。也欢迎带一张桌边收获的截图，到 [Issues](https://github.com/shenruilin/DesktopVine/issues) 说说你想种的下一株植物。
