# GVidra (GebrVidra) 5.0.0-a1 — by M4Lych

Mission-control style play menu for LeviLauncher (Android arm64), for Minecraft Bedrock 26.71.x.
**Alpha: syntax-checked against stub headers only; not yet built with the NDK or tested on a device.**

| Tab | Content |
|---|---|
| Worlds | Solar system. Local worlds orbit the sun; tap the sun to create a new world |
| Servers | One galaxy; saved servers are stars. Add server at the bottom |
| Realms | Black hole. Realm codes joined through GVidra are saved and orbit as meteorites |

Controls: drag to pan, pinch to zoom (or - / + / RESET), CUBE / SPHERE toggle.

Limits: friend worlds have no data source yet (none are drawn). Meteorites are saved invite codes,
not a live "Realm is online" status. The `/create-new-world` route is unverified.

Preview: `tests/preview_host.cpp` dumps frames and `tests/preview.py` renders them with the mod's GLSL.

## Build (GitHub Actions)
1. Create a GitHub repository and upload this folder, keeping `.github/workflows/build.yml`.
2. Actions → Build GVidra → Run workflow.
3. Download the `GVidra-levipack` artifact, unzip it and import `GVidra.levipack` in LeviLauncher.

## Version notes
In-world hiding, New World and Realms routing use offsets for build `fe42af0577971740c92ff18cd32978ef4287d824`.
On other builds they are skipped: the menu overlay just closes, and the GVIDRA button stays visible in game.

## Credits
URI dispatch approach, build-ID gate and offsets come from DreamsMenuPE by Lavish Thakur (MIT).
`third_party/stb_truetype.h` by Sean Barrett (public domain / MIT).
