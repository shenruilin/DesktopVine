![Desktop Vine, a garden for Windows](docs/cover.png)

# Desktop Vine

A tiny garden that grows along your Windows taskbar as you type. Grapes climb the edge of your screen. Potatoes grow under the soil. When you take a break, the gardener cat might water a radish or let out a kite.

**[Download for Windows x64 ↓](https://github.com/shenruilin/DesktopVine/releases/latest/download/DesktopVine-Setup-x64.exe)** · [Standalone EXE](https://github.com/shenruilin/DesktopVine/releases/latest/download/DesktopVine.exe) · [Release notes](https://github.com/shenruilin/DesktopVine/releases) · [简体中文](README.md)

![A watermelon on its vine while the gardener waters a radish and flies a kite](watermelon-idle.gif)

## Your first garden

| Gesture | What happens |
| --- | --- |
| Type in any app | Your plants grow. Space counts too. |
| Hold the soil, then release | Lift the bed for a peek at roots and tubers, then lower it. |
| Drag the soil and let go | The bed settles back onto the taskbar. Established vines adjust to their new support. |
| Right-click a plant or click the grape in the system tray | Pick crops, replant, see the harvest basket or turn off floating letters and launch at login. |

Plant grapes, cherry tomatoes or morning glory in the rightmost plot. Potatoes, radishes, watermelons and pumpkins can grow in any of the three plots. The garden saves locally and resumes at the same stage on your next visit. The game menus are in Simplified Chinese. **暂停计数** pauses counting and **保存并退出** saves and exits.

| Grapes ripening along the screen edge | A look under the soil |
| --- | --- |
| ![Grape bunches attached to the canopy](grape-trusses.gif) | ![A raised bed revealing underground vegetables](raised-bed.gif) |

## Keyboard input

Desktop Vine uses Windows Raw Input to count key presses in the background. With floating letters enabled, recent letter and space keys are briefly held in memory for the animation. The local save contains counts, crops, harvests and preferences. It does not store typed text.

## Build

On Windows x64, put LLVM-MinGW's `g++` and `windres` on your PATH, then run `.\build.ps1` in PowerShell. The script builds `dist\DesktopVine.exe` and runs the built-in checks. To package the installer, install Inno Setup 6 and run `.\build.ps1 -Installer`. This step fetches and verifies the pinned Chinese installer translation.

If the cat earns a spot on your taskbar, a **Star** helps other people find the garden. [Share a harvest or suggest the next crop.](https://github.com/shenruilin/DesktopVine/issues)
