# GVidra

Dungeons style menus, video backgrounds and DLC for Minecraft Bedrock on
Android, loaded by [LeviLauncher](https://levimc.org). By **M4Lych**.
Community: https://discord.gg/YJscqJknMZ

Version 3.9.0-beta (2026-12-29), arm64 only. Not an official Minecraft product.

## Features
- Native opening animation
- Space Play screen (Dreams Menu): worlds as planets, servers, Realms
- Fast menu startup with delayed WebView preload and background asset/world-list loading
- Touch camera controls: drag to rotate, pinch/wheel to zoom, two-finger/right-drag to pan
- Expanded solar-system orbit spacing, planetary classes, moons, asteroid belt and Kuiper belt
- Galaxy server map with lower-cost layered rendering and broader saved-server discovery
- Video or photo main menu background with playlist
- Dungeons style UI (merged over the game's JSON UI)
- DLC: themes, gacha, packs, worlds, servers
- World colour filter, distance fog removal, view distance setting
- Safe mode after two starts that did not finish

## Install
Import `GVidra-x.y.z.levipack` in LeviLauncher. For screens that use Ore UI,
install ForceCloseOreUI by QYCottage as a separate mod next to GVidra.

## Build
GitHub: every push builds the package; download it from the run's **Artifacts**
(Actions tab). To sign it, add the private key as repository secret
`GVIDRA_SIGNING_KEY`.

Locally (Linux, NDK r27 or newer, CMake, Ninja):

    export ANDROID_NDK=/path/to/ndk
    tools/build.sh && tools/package.sh

## Layout
| path | content |
|---|---|
| `src/` | native code |
| `override/`, `layouts/` | UI JSON merged over the game's UI |
| `config/` | config schema |
| `examples/dlc/` | sample DLC |
| `tools/` | build, package, sign, verify |

## Making a DLC
A `.zip` (Mod Menu > GVidra > DLC > Install). Data only, no native code.

    dlc.json                {"name", "author", "version"}
    theme.json              {"palette": [[r,g,b] x 5]}
    assets/video/menu/      menu videos
    assets/image/           menu photos
    override/ui/            UI JSON
    gacha.json, gacha/      {"title", "items": [{"name","rarity","weight","image"}]}
    content/resource_packs/<pack>/    enabled globally
    content/behavior_packs/<pack>/    turn on per world
    content/skin_packs/<pack>/
    content/worlds/<world>/           copied once, never overwritten
    content/servers.txt               name:address:port per line

Rarities: common, rare, epic, legendary. Only ship art you have the right to use.

## License
GPL-3.0 with an attribution term, see `LICENSE` and `NOTICE`. UI JSON under
`override/` and `layouts/` derives from Mojang's files and stays Mojang's.


## Update attribution
- Project maintainer / original author: M4Lych
- AI-assisted update: ChatGPT (GPT-6)
- Release: 3.9.0-beta (2026-12-29)
- Update ID: `GV-20261229-390B-CHATGPT-GPT6-01`
