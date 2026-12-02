**English** · [简体中文](README.zh-CN.md)

![Desktop Vine, a garden for Windows](docs/cover-en.png)

# Desktop Vine

A tiny garden that grows along your Windows taskbar as you type. Grapes climb the edge of your screen. Potatoes grow under the soil. When you take a break, the gardener cat might water a radish or let out a kite.

**[Download for Windows x64 ↓](https://github.com/shenruilin/DesktopVine/releases/latest/download/DesktopVine-Setup-x64.exe)** · [Standalone EXE](https://github.com/shenruilin/DesktopVine/releases/latest/download/DesktopVine.exe) · [Release notes](https://github.com/shenruilin/DesktopVine/releases)

When you open the installer, **English** is selected. Choose **简体中文** to use Chinese in both the installer and the game. You can switch later under **Language** in the tray menu.

### Verify your download

Download the installer or standalone EXE and `SHA256SUMS.txt` from the same [GitHub release](https://github.com/shenruilin/DesktopVine/releases/latest). From the download folder, run the command below and compare the result with the line for that file in `SHA256SUMS.txt`. For the standalone version, use `DesktopVine.exe` in the command.

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\DesktopVine-Setup-x64.exe
```

If the hashes differ, discard the file and download it again. The v0.1.2 binaries are unsigned. A matching SHA-256 confirms that the download matches the release checksum. Windows uses an Authenticode signature to verify publisher identity.

## How much of the desktop does it take up?

This is a **1920 × 1080 screenshot from Windows**. WordPad is open with a set of walking notes. Look just above the taskbar for the basket, cat and radish, then follow the grape leaves halfway up the right edge. Open the image to see the plants at their actual size.

[![A real Windows desktop with a document open in WordPad and Desktop Vine growing along its right edge](docs/windows-workspace.png)](docs/windows-workspace.png)

## Try typing `GROW VINE`

Press **G** and a little leaf carrying the letter lifts out of the grass, turns and fades. Watch the gap between the two words: the space bar sends up a **␣** of its own. The cat’s front paws respond to the keystrokes too.

![The letters in GROW VINE and a space float out of the garden as the corresponding example keys light up](docs/typing-leaves.gif)

Holding down a key counts once until you release it. The key strip is a guide added to this demo. On your desktop, only the garden and floating characters appear. You can turn off **Floating letters** in the tray menu and keep growing plants as you type.

## Seven crops, three plots

| Where to plant | Crops | What to watch for |
| --- | --- | --- |
| Rightmost plot | Grapes, cherry tomatoes, morning glory | Grapes turn the top corner before they hang in bunches. Tomatoes set fruit after their yellow flowers. Morning glory opens trumpet-shaped blooms and produces seed pods. |
| Any plot | Potatoes, radishes | Potato flowers appear above ground while the tubers swell below. A radish opens a rosette of leaves before its red shoulder peeks through the soil. |
| Any plot | Watermelons, pumpkins | The runners follow the taskbar. Look for the short stalk joining each swelling fruit to a node on the vine. |

![Grape bunches ripen on stems along the top edge](docs/grape-trusses.gif)

Hold the soil for a moment to lift the bed. This detail from the running Windows app shows how much of the radish is hidden beneath its red shoulder. Release to lower the soil; a quick click toggles it open or closed.

![Cropped Windows screenshot of a raised bed with a radish below ground and the cat standing above it](docs/windows-roots.png)

## Meet the gardener

During a break, the cat might carry a watering can over to a radish or look up at a kite. During the growing season it tends the plots and delivers ripe produce to the basket. Tiny bees visit some crops in bloom. Grapes keep their old wood for another season; pulling a radish makes room for a new seed.

![A watermelon on its vine while the gardener waters a radish and flies a kite](docs/watermelon-idle.gif)

## Your first garden

| Gesture | What happens |
| --- | --- |
| Launch Desktop Vine on Windows 10 or 11 x64 | Potatoes, radishes and grapes are already planted. Type in your usual apps to help them grow. |
| Drag the soil and let go | The bed settles onto the taskbar. Established vines adjust to their new support. |
| Right-click a plant or click the grape in the tray | Prune eligible shoots, harvest ripe crops or clear a plot to choose another crop. **Garden journal** shows milestones and **Harvest basket** shows your harvest. |
| Take a break or stop for the day | **Pause counting** pauses counting. **Save and exit** saves and exits. On your next visit, the plants resume where you left them. |

You can also see today’s key count, hide the garden or change launch-at-login in the tray menu.

<details>
<summary>Watch the bed rise and settle back down</summary>

![A raised bed revealing underground vegetables](docs/raised-bed.gif)

</details>

## Keyboard input

Desktop Vine uses Windows Raw Input to count key presses in the background. With floating letters enabled, recent letter and space keys are briefly held in memory for the animation. The local save contains counts, crops, harvests and preferences. It does not store typed text.

## Build

On Windows x64, put LLVM-MinGW's `g++` and `windres` on your PATH, then run `.\build.ps1` in PowerShell. The script builds `dist\DesktopVine.exe` and runs the built-in checks. To package the installer, install Inno Setup 6 and run `.\build.ps1 -Installer`. This step fetches and verifies the pinned Chinese installer translation.

If the cat earns a spot on your taskbar, a **Star** helps other people find the garden. [Share a harvest or suggest the next crop.](https://github.com/shenruilin/DesktopVine/issues)

## License

Desktop Vine's application source and build and packaging scripts are licensed under the [GNU General Public License, version 3 only](LICENSE) (`GPL-3.0-only`). Game artwork and icons in `src/assets/`, along with screenshots, GIFs, and cover art in `docs/`, are outside this grant. The Inno Setup language file fetched by the build keeps its upstream terms.
