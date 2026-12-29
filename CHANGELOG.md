# GVidra changelog

## 3.9.0-beta - 2026-12-29
- Update ID: `GV-20261229-390B-CHATGPT-GPT6-01`
- Update attribution: AI-assisted by ChatGPT (GPT-6); original project author/maintainer: M4Lych
- Restored complete camera interaction: one-finger/mouse drag rotates, pinch or wheel zooms, two-finger/right-drag pans, and on-screen zoom/reset controls work on touch devices
- Zoom now affects selected worlds, selected servers, Realms, and the overview camera rather than only the overview distance
- Camera controls support pan/zoom reset when switching menu tabs or reopening the menu
- Removed the 22 ms frame gate that made 60 Hz devices render at roughly 30 FPS; the render loop now follows the display animation cadence with a capped WebGL pixel ratio
- Deferred starfield creation and build planet/galaxy buffers in short batches; equivalent planetary classes share cached geometry rather than generating duplicate meshes for every saved world
- Galaxy point clouds use 1,300 points per shape (down from 2,400) with brighter layered nuclei and spiral arms
- Expanded the planetary class sequence to Mercury-/Venus-/Earth-/Mars-like terrestrial bodies, Jupiter/Saturn-like giants, Uranus/Neptune-like ice giants and dwarf-planet variants
- Increased orbit gaps, reduced the visual dominance of the Sun, added varied moon systems and a second outer Kuiper-belt dust ring
- Improved server galaxy rendering with a brighter nucleus, layered spiral body and fewer points per galaxy for better mobile performance
- Saved-server parsing now tolerates IPv6-style addresses, legacy/current timestamps, malformed rows, invalid ports and duplicate server entries
- Re-scans current shared and version-isolated LeviLauncher profiles plus legacy internal/external storage roots; logs missing/inaccessible files, imported rows and the final count that passes HTML validation
- Reads the Google Play Minecraft server file separately when Android permits access, without mixing those worlds into the active launcher world list
- WebView preload waits for the first title-screen animation frames to settle, reducing intro/start-screen hitching
- Close now hides the HTML overlay, waits 90 ms, then sends Back once to return directly from the vanilla Play screen to the title screen
- World/Realms mesh creation is deferred; the Realms black-hole core no longer gets generated synchronously during its first render frame
- Validation note: JavaScript syntax, JSON files, shell scripts and ZIP integrity checked; native Android/NDK and on-device WebGL still require a device build/test

## 3.8.0-beta - 2026-12-29
- Fixed the Dreams menu render loop: initialized frame timing, zoom and background particle data
- WebView preload no longer builds the same planet system multiple times before the menu is opened
- The menu appears as soon as the WebView is ready; worlds and thumbnails load asynchronously afterward with a bounded initial payload
- Planet meshes and the Milky Way texture are generated progressively after the first menu frame; rendering stops while the menu is closed
- Milky Way background texture is generated in small frame-sized batches instead of blocking WebView startup
- Added WebGL shader/context checks and a visible fallback message instead of a silent black screen
- Kept the preloaded WebView hidden until its page and world data are ready


## 3.7.0 - 2026-12-29
- Servers and Realms each open as their own vanilla screen; Back returns to the GebraVidra menu
- Built from the game's own play_screen.json

## 3.6.0 - 2026-12-29
- Menu preloads on the start screen; shorter intro and transitions
- Horizontal Worlds / Servers / Realms tabs are back; English only
- Play and Join close the Play screen by themselves
- Fixed pause and start screen UI errors and the clipped Hero Settings button
- Saves the game's play_screen.json to Download/GVidra/logs

## 3.5.0 - 2026-12-29
- Intro shows the glTF title (unchanged, small) over a new night background

## 3.4.0 - 2026-12-29
- Play screen: only Create New World and Back
- Play/Join closes the menu at once (black screen)
- Splash video 720p, read from a file (picture and sound)
- Menu renamed GebraVidra; Server and Realms have their own views
- Menu drawn inside the game window when possible

## 3.3.1 - 2026-12-29
- Fixed include order that stopped splash.cpp from compiling
- Old letter animation removed; video pauses with the game instead of skipping
- Create New retries the game's button

## 3.3.0 - 2026-12-29
- Modified from GVidra 3.2.0 by M4Lych
- Video loading screen, built into libGVidra.so (assets/splash.mp4)
- Dreams menu: Create New World presses the game's create_new_world_button

## 3.2.0 (2026-12-28)
- Play screen: the Dreams Menu 0.16 page, built into libGVidra.so
- Create New and featured servers use the game's own screens
- Dreams options stored in config.json, log lines in gvidra.log


## 3.1.0 - 2026-12-28
- Space world screen built on the vanilla play screen (all buttons keep working)
- Native planet (sphere or cube), moons, rocket, jump transition

## 3.0.0 - 2026-12-25
- New native opening animation (replaces the loading video and its import)
- DLC: themes, gacha, resource/behavior/skin packs, worlds, servers
- Removed cosmetics and the ForceCloseOreUI buttons (run that mod beside GVidra)
- View distance now reports what it did
- Source tree with a GitHub Actions build

## 2.8.0 - 2026-12-25
- Cosmetics are built into the player model at load; no data folder or pack needed
- ForceCloseOreUI switch now updates every config file it finds

## 2.7.1 - 2026-12-25
- Fog removal also overrides the fog values sent to the shaders
- Game data folder is searched in the launcher's storage (render distance, cosmetics)

## 2.7.0 - 2026-12-25
- Horizon tab: remove distance fog, set render distance (experimental)

## 2.6.0 - 2026-12-25
- Cosmetics are now client side (no world add-on), chosen from the pause menu
- Cosmetics folder can be filled on the phone

## 2.5.0 - 2026-12-25
- ForceCloseOreUI switch in the Mod Menu (uses its config file)
- GVidra Wardrobe cosmetics add-on: six categories, synced in the world
- Updates no longer overwrite your edited UI JSON

## 2.4.0 - 2026-12-25
- Classic crafting/inventory rearranged: gear left, wide item browser right
- Full-screen Play menu, red death screen
- Meant to run beside ForceCloseOreUI

## 2.3.0 - 2026-12-25
- Dark buttons, panels, tabs and slots, now done in UI JSON (the texture swap never worked)
- Chat framed window, inventory heading (classic UI)
- World shader off by default

## 2.2.0 - 2026-12-25
- Tabs use the same dark plate as buttons; the open tab has a gold edge
- Loading screen and phone inventory rearranged (can be switched off)
- Pause menu entrance animation, floating embers in menus
- Works alongside ForceCloseOreUI (install it separately)

## 2.1.0 - 2026-12-25
- Every button skin is dark with white text
- Fixed: old light button files left over from earlier versions
- Chat: welcome line, player name, support link
- Faster loading: UI archives are patched once, texture archives skipped

## 2.0.0 - 2026-12-25
- Theme packs (DLC), installable from a .zip
- New pause menu layout, loading screen heading and footer
- Darker theme, white text, clearer world behind menus
- Discord button, safe mode, cheaper shader glow
- License, config schema, release signature

## 1.9.0
- Gold button and tab indicators, pause menu slide-in
## 1.8.0
- Gold window frames, HUD textures, sub-folder UI files
## 1.7.0
- Dungeon textures, tap ripples, loading fade, Skip removed
## 1.6.0
- New start screen, asset folders, world shader
## 1.5.0
- Loading screen video
## 1.4.0
- One Mod Menu page, playlist, UI archive patching
## 1.3.1
- Fixed startup crash (SDK mismatch)
## 1.3.0
- Playlist, audio sync, built-in start screen
## 1.2.0
- Zoom, pictures, GPU video path
## 1.1.0
- Video replaces the panorama without a resource pack
## 1.0.0
- First version
