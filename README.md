# DeskMon (C port, formerly WinShell)

Taskbar, Start panel, full desktop, game mode, title bars and Wine colours for Winlator / Wine.
Uses `config.json` in `%PROGRAMDATA%\WinShell`. Right-click the taskbar > **Settings**.
Command line: `WinShell.exe [--game] [--restart] [--open <path>]`.

## Build on GitHub
1. Upload this whole folder to a repository (keep `.github/workflows/build.yml`).
2. **Actions > Build DeskMon > Run workflow**.
3. Download artifact **DeskMon-exe** (`DeskMon-x64.exe`, `DeskMon-x86.exe`, `FileAngel-x64.exe`, `FileAngel-x86.exe` and the installers `DeskMon-Setup-x86.exe`, `DeskMon-Setup-x64.exe`, `DeskMon-Setup-x86_x64.exe`). Failed? Download **build-log** (`build.log`, `errors.log`, `warnings.log`); the run page also shows a report and marks the failing lines.
4. Tag `v7.1.0` to attach the exes to a release.

Local: `sudo apt install gcc-mingw-w64-x86-64 gcc-mingw-w64-i686 && make`. Without MinGW: `tools/syntax-check/check.sh` type-checks everything against stub headers.

## Update 1.7 (DeskMon + FileAngel)
- **FileAngel is the default file manager.** `FileAngel/` holds its source; the build makes `FileAngel-x64/x86.exe` and the installers carry it. Everything that used to open `explorer.exe` (Computer, Documents..., "open file location", `--open <path>`, pinned/tiles that point at folders) now opens in FileAngel. Settings > Startup and user > **File manager** switches this off or sets the path of `FileAngel.exe` (empty = automatic: registry `SOFTWARE\DeskMon\FileManager`, then `FileAngel\FileAngel.exe` next to DeskMon.exe).
- **Setup and About look like FileAngel's** (wizard with the blue side banner, option check boxes, progress log; About with the developer picture, link rows and the same three buttons). Setup installs DeskMon, FileAngel (own sub-folder, own shortcuts) and can put DeskMon in `C:\Windows\wfm.exe` (original kept as `wfm_original.exe`). Silent: `Setup.exe /S [/D=folder] [/ARCH=32|64] [/NODESKTOP] [/NOSTART] [/NOREG] [/WFM] [/NOFA]`.
- **Developer picture:** put it in the repository as `assets/author.png` (any capitals). The build embeds it in DeskMon.exe and FileAngel.exe. Without it the About window shows a monogram. A copy next to the exe also works.
- **Title bar at the top of the screen:** window and custom bar now move in one call and the window can no longer be dragged above the room the bar needs, so the flicker is gone. **Wine title bar off + maximise:** a maximised window now fills exactly the work area below the custom bar and stops at the taskbar (also when maximised by double-click or keyboard).
- **App list tiles:** new switch "Random background colour for each app tile" (off = one plain colour, choose it). The app-list shuffle button works only in the tiles view and no longer changes the view mode or row height.
- **Automatic shuffle = flip:** a share of the visible tiles (default 50 %, Settings > Tile colours) flips to a new colour, as a card flip or a cube rotation (or both at random); pinned tiles, and the app list in the tiles view.
- **Shuffle buttons are Start elements:** Settings > Start elements > "Start: shuffle button for the pinned tiles / for the app list": on/off, your own icon image, colour, position and size.

Not run on a real Wine/Windows machine: the flip animations, the maximise fit and the installer were only type-checked here.

## Update (1.5)
- **Default settings from your backup:** `assets/default.wsbk` (your uploaded backup) is built into WinShell.exe and applied on the first run and on "RESET ALL settings", with all its icons. Shortcuts that point at the author's own programs are left out; the user is "Monty" with the author photo.
- **Pin:** the double pin is removed (one pin button again). Auto-pin now also works while you move the window by its title bar.
- **Maximise with the reveal bar on = full screen** (kept for a moment because programs re-size themselves after maximising).
- **Taskbar button and title bar appear at once** when a program opens (80 ms refresh burst).
- **Power column:** all buttons sit above the power button; only "collapse the app list" stays at the start.
- **Shuffle icons:** your own image for each dice button; the app-list dice only exists in tiles view.
- **Clock** shrinks its text until time and date fit its box.
- **New popup menu engine:** scroll bar + mouse wheel for tall menus, cascading sub-menus (the 26 sizes are under "Size"), keyboard support.
- **Desktop shortcuts:** only Small / Normal / Large; "Add to desktop (shortcut)" in the app-list right-click menu.
- **Setup:** new "Ready to install" page, size estimate, percentage on the progress bar. **About:** card layout, feature line, Settings button.

Note: the default backup sets "Tile size (1-20)" to 3 (30 px tiles). Change it in Start panel sizes if the tiles look too small.

## Update (1.4)
- **Black corners fixed (screenshot):** Winlator / Wine paint everything outside a `SetWindowRgn` shape solid black. Rounded windows (taskbar, Start panel) now use per-pixel transparency instead: the corner pixels really are transparent (smooth edge) and the glass opacity is part of the same image. Glass and corners > "Corner method" (per-pixel is the default; "Window shape" is the old way).
- **Start panel attached to the screen / taskbar edge** (Start panel page, "Attach..."): flush with the screen edge and the taskbar edge, no gap; not used when the taskbar is centred.
- **Dice shuffle buttons:** two separate buttons next to the right-pane switch: dice with 5 pips = Start tiles, dice with 3 pips = app list.
- **Pin button:** one button cycles off, pin, double pin. Double pin keeps the window above every other program's window (re-asserted several times a second). Needs "Pin button also has a double-pin state" on (Title bar page).
- **Reveal bar on + maximise button:** with "Automatically hide the taskbar and show the reveal bar" on, the custom title bar's maximise button makes the window fill the whole screen.
- **Animations, second pass:** new windows are hidden the moment they are created and the snapshot takes over (no flash); minimise starts the snapshot before the real window leaves; restore hides the real window before it comes back.
- **Wine controls:** Apply button, and save / load a Wine control theme file (`.wsctrl` in D:\Games\WinTaskbarByMonty).
- **Quick settings** (was the notification panel): choose your own tiles: a switch for ANY on/off setting, a shortcut to ANY Settings page, or a built-in action. Settings > Quick settings, reorder with v / ^.
- **Move added apps:** every list row has v / ^ arrows (taskbar apps, tray apps, auto-start, Start list ...); fake apps have Move up / Move down.
- **Settings reorganised:** groups Look, Taskbar, Start panel, Quick settings and apps, Desktop, Title bar, Wine controls, System. The OS theme lives in Personalization; Start button, search and clock are one page; the Start panel's style is part of the Start panel page.

Not verified: type-checked only. The per-pixel corners, the double-pin lock and the pre-hide animation need a real test on Winlator; send a screenshot and `winshell.log` if anything is off. Sliders can not be added to the quick settings yet (switches, page shortcuts and actions only).

## Update (1.3)
- **Stale files:** the last GitHub build still compiled `gamemode.c` (uploading a zip over a repo does not delete files that were removed). The Makefile now ignores `src/gamemode.c` and `src/dwm.c`, and the remaining compiler warnings are fixed. You can also delete those two files from the repo.
- **Fix glitchy / stacked elements:** Settings > Layout editor page, the layout editor ("Fix stacked / glitchy elements"), and a "Fix layout" tile in the Quick panel. When two taskbar or Start-panel elements cover each other, the later one goes back to automatic placement; the desktop is re-arranged.
- **About window:** the whole picture is shown in a frame that follows its own ratio (nothing is cropped). The photo is embedded in WinShell.exe when `assets/author.png` exists at build time, so it also shows for installed copies.
- **Setup wizard:** real installer look: Welcome, options (folder, shortcuts, optional wfm.exe replacement), a live progress bar with step names, and a Finish page with "Start WinShell". Uninstall uses the same wizard.
- **Animations you can see:** Settings > Animations > Smoothness: duration multiplier (default 150 %), frames per second (15-144) and motion curve (smooth, linear, ease in-out, elastic).
- **Text:** Settings > Appearance > Text colour and boldness. Own colour for the taskbar, Start panel and title bars (empty = automatic), automatic adaption to the background, its opacity and the theme, and a boldness bar (300-900).
- **3D liquid glass** with "where to apply": taskbar, Start panel, tiles, title bars, quick panel (Glass and corners page). Gloss, light bending at the bottom, specular line and a bevelled rim.
- **Glass blur bar:** frosts a soft copy of the wallpaper behind the glass (it blurs the wallpaper, not other windows).
- **Desktop shortcut icons:** the icon size is automatic (about 1/20 of the screen's short side) or set by a bar.
- **Reveal bar for maximised / full-screen apps:** Reveal bar page: "Automatically hide the taskbar and show the reveal bar while an app is maximised or full screen".
- **Text box in the layout editor:** "Add a text box" now asks for the text straight away; edit text, bold and colour afterwards.
- **Drag to move the Start tiles:** drag a pinned tile onto another tile to put it there, or onto empty space to move it to the end.
- **Two new OS themes** from your concept images: Deepin (DDE) and KDE Plasma 6 (floating dock).

Not verified: all of this is type-checked, not run. The blur, liquid glass and tile drag in particular need a real look; send screenshots and `winshell.log` if something looks wrong.

## Update (1.1)
- **Setup (installer):** the build now also produces `WinShell-Setup-x64.exe` and `WinShell-Setup-x86.exe`. One file, WinShell is embedded. It has its own window with: install folder (default Program Files\\WinShell), a Programs-list (Start menu) shortcut, a Wine desktop shortcut, an optional replacement of Winlator's `C:\\windows\\wfm.exe` (the original is kept as `wfm_original.exe` and gets its own shortcut), and an optional "start WinShell afterwards". It also adds a Programs and Features entry and installs `Uninstall.exe` (or run the setup with `/uninstall`), which removes everything and puts the original `wfm.exe` back. Put `assets\\author.png` next to the setup and it is installed too.
- **Right pane:** new modes "Tiles above links" and "Links above tiles" (Start panel > Right pane shows, and the switch button cycles through all four).
- **Move and resize in the layout editor:** 8 handles like Office shapes (corners and edge midpoints, the opposite edge stays put); "Add a text box" button for the taskbar and the Start panel.
- **Tile size 1-20** (10 px per step; the old level 8 is now 16). **26 size modes** for tiles, the app list (tiles view, per app) and desktop items: squares 1x1 to 10x10, vertical rectangles 1x2 to 8x16, horizontal rectangles 2x1 to 16x8.
- **Random shuffle** button in the Start panel (next to the right-pane switch): sizes and colours of the app list and the tiles together. When the panel size is "large" or smaller, only 4x4 and below are used.
- **Smoother animations:** minimise, maximise, restore, open and close all animate a snapshot of the window with one atomic `UpdateLayeredWindow` call per frame (position, size, opacity and picture together); the real window is never resized step by step.
- **Taskbar buttons no longer move** when you use a right-click menu (a stale press can no longer start a reorder drag).
- **Auto-pin:** only normal top-level windows (no dialogs, tool windows or full-screen windows), debounced, and always released when it stops applying.

Not verified: everything here is type-checked, not run. In particular the installer, the snapshot animation on Wine 10.10 and the new pane modes need a real test; send the `build-log` artifact and `winshell.log` if anything misbehaves.

## Update (this round)
- **Random title bar colour and gradient per window** (on/off each): Settings > Title bar > "Random title bar colours". Every window gets its own colour; the gradient option adds a left-to-right gradient to a second random hue. Colours are stable for each window; "Re-roll" picks a new set. Inactive windows are muted.
- **Runtime build + error log:** `winshell.log` in the config folder records the build (date, time, 32/64-bit), start-up, programs that failed to start, theme-file errors and crashes (exception code and address). Settings > Startup and user > "Open the build and error log". Rotated at 512 KB.
- **About window** (Support me on GitHub, DESKMON, Files by Monty, two GitHub buttons, developer photo): shown on first run and every 15 days; also under Settings > Startup and user. Put the photo at `assets\author.png` next to the exe (the build artifact now includes the `assets` folder).
- **Double pin** title bar button (own size slider and icon): keeps the window on top even when it loses focus; auto-pin leaves it alone. Auto-pin is debounced and never un-pins a window that was already topmost.
- **Drag to maximise / restore:** drag a title bar to the top edge to maximise; drag a maximised window's title bar to restore it under the pointer. Each can be turned off.
- **Minimise / maximise / restore animation redone:** a snapshot of the window scales smoothly while the real window changes state at once. The real window is never resized step by step, so restoring returns to the size and place where the button was clicked, and the glitching is gone.
- **Title bar opacity bars:** buttons, icon and text. The whole-Start-panel opacity bar is removed.
- **Icons:** programs with no icon of their own now get the letter badge on the taskbar, Start list and tiles (even when Wine supplies a default class icon). New "Random shuffle: icon shape and colours" button.
- **Previews:** a minimised window now shows its last picture (kept from the last time it was in front or was minimised).
- **Taskbar and reveal bar over full-screen / maximised windows and desktop mode:** both are re-asserted on top about every 0.2 s and the taskbar is re-shown if something hid it.
- **Theme files** are saved to `D:\Games\WinTaskbarByMonty` (falls back to the config folder if there is no D: drive).

Not possible / not done: separate colours for OK, Cancel, checkbox, radio, progress bar and so on (Windows and Wine draw all of these from a few shared system colours; they cannot be set per control from outside each program), and the general "look more polished" request (I need to know which screens bother you most).

## Update (latest round)
- **Game mode removed** (window, menu entries, `--game`, Settings page, game library).
- **Reset all settings:** Settings > Startup and user > RESET ALL. Theme files on disk are kept.
- **Focused title bar pinned automatically:** Settings > Title bar > "Pin the focused window automatically" (on by default). Only the focused window is topmost; when it loses focus it returns to normal.
- **Taskbar background image:** a position slider moves it up and down.
- **Save and recover looks:** Settings > Personalization > "Save current look as a theme file" asks for a name and writes `ProgramData\WinShell\themes\<name>.wstheme`. "Apply a saved theme file" restores it. The file covers colours, title bar style, Wine colours, icon shape, pill style, glass and corners.
- **Auto-start programs:** Settings > System > Auto-start programs (remove a row to turn it off).

Not done yet: draggable app tiles, the -1 to -5 tile levels and 1.5x to 5.5x sizes, automatic vertical-mode layout for the clock and Start elements, and random-shuffle buttons for every element type. The theme save covers the main look, not every element.

## Update (this round)
- **Title bar z-order (request 14):** the title bar is now created as an *owned* window of its target, so Windows keeps it directly above the target and brings them forward together on activate, minimise and restore. Only the topmost band is matched, so inactive bars never cover other windows. A re-entrancy guard prevents event loops. Wine's X11 driver honours owner stacking; if a particular Wine build does not, tell me the build and I will add a re-assert workaround.
- **Round corners:** the radius is now a percentage of the shorter side (0 = square, 50 = full circle). Setting 50 on a square window gives a circle.
- **DWM section removed.**
- **Size modes:** 12 sizes in the drop-downs for tiles and desktop items (added 2x1, 4x2, 6x3). Shuffle picks random sizes and colours for tiles.
- **Auto-start programs:** Settings > System > Auto-start programs. Remove a row to turn that program off.
- **Notification panel:** columns 3-8 and rows 3-6 are set in Settings.

Not done in this round: fractional sizes (.5x.5, .25x.25, .1x.1), per-icon sizes in the app list, reset-to-default buttons, installed-font picker, drag-to-move for every element type, the restore animation fix, and the custom-theme-on-change behaviour. Each of these needs its own pass.

## Latest update (20 requests + analog clock, multi-select, title-bar icon sizes)
The previous GitHub build compiled with no errors; its one real warning (the WinEvent callback type) is fixed and the harmless indentation warnings are silenced.

| # | Request | Where |
|---|---|---|
| 1 | Add programs to right-pane links from a folder or the Start list, custom text | Start panel > Categories and dividers > Right pane links (click a name to edit it); Start tiles and app list accept the same |
| 2 | Categories and divider lines with thickness bar | Same page, for the Start app list, Start tiles and right-pane links; v / ^ reorder, drag the divider bar for thickness |
| 3 | Set the default taskbar | Settings > Startup and user > Default taskbar: renames `C:\windows\wfm.exe` to `wfm_original.exe`, creates a shortcut in the Start list, copies WinShell to `wfm.exe`; "Restore" undoes it |
| 4 | "Where to apply" multiple choice | Icon shapes, first-letter badges, pill style, glass, rounded corners each have target chips (taskbar, Start list, tiles, power bar, desktop, tray, settings, title bar...) |
| 5 | Transparency bars | Appearance > Transparency: running app windows, title bars, full Start panel, app list, tiles, power bar |
| 6 | Animations | Appearance > Animations: bounce, fade / zoom / slide / pop, minimise, maximise, restore, open, close. New windows are found by polling (Wine-safe) |
| 7 | Toggle groups instead of drop-downs; icons in Settings | Every choice is now a toggle group (wraps to several lines); navigation items have icons |
| 8 | Profile picture | Start panel > Profile picture and name: shape, border thickness bar, name font; resize in the layout editor |
| 9 | Taskbar length, background image, search height, text | Taskbar page; text and buttons: Taskbar > Buttons and text (also movable in the layout editor); desktop widget text colour |
| 10 | Random shuffles | Wine controls, desktop tiles, desktop shortcuts, Start app list, Start tiles |
| 11 | DWM | Own page group: backdrop, blur, dark mode, corners, caption / border colour, shadows (Windows 10/11; Wine ignores most) |
| 12 | Title bar bug after minimise / restore | Fixed: the bar was flip-flopping between topmost and normal; now it is placed just above its window, re-synced instantly on minimise / restore / focus / move |
| 13 | Start panel opening position per direction | Start panel sizes: distance from the taskbar up / down / left / right + slide distance |
| 14 | Close Start on outside click | Works for app windows, taskbar, desktop and desktop shortcuts (mouse polling) |
| 15 | Colour presets | Every colour setting opens a 48-colour palette (+ More colours, Default) |
| 16 | Running app marks | Taskbar: line thickness (up to whole-button highlight), colour (app / chosen / random), separate button per window |
| 17 | Taskbar icons | Notification / quick panel button, 4 custom image buttons, desktop / normal mode button |
| 18 | Change any app's icon by an image | Right-click a taskbar button or Start item > Change icon (image); fake apps; desktop items |
| 19 | Auto-hide | The bar appears only while the pointer is on the reveal bar |
| 20 | Size modes | 1x1, 2x2, 3x3, 4x4, 5x5, 6x6, 1x2, 2x4, 3x6 for Start tiles and desktop items (right-click > Size) |
| + | Analog clock | Desktop: circle or square, optional second hand, transparency |
| + | Multi-select on the desktop | Drag a box, Ctrl / Shift-click, or "Selection mode"; move, lock, resize modes, remove as a group |
| + | Title bar icon sizes | Title bar page: window icon, minimise, maximise, close, pin / snap / roll-up sizes |

## Honest limits
- Not run on a real Wine/Windows machine; only compiled in CI and type-checked here. Send the `build-log` artifact or any odd behaviour.
- Running-window transparency uses layered windows; a few programs ignore it.
- Minimise / maximise / restore animations run when WinShell triggers them (taskbar, title bar, menus), not for a program minimising itself.
- DWM options are honoured on Windows 10/11; Wine ignores most of them.
- Default taskbar copies WinShell over `C:\windows\wfm.exe` (the original is kept); it needs write access there.
