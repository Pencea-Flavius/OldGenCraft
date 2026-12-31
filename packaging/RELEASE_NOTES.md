<div align="center"><img src="https://raw.githubusercontent.com/Pencea-Flavius/OldGenCraft/main/.github/assets/splash.gif" width="640" alt="Minecraft: Old-Gen Edition"></div>

A fix for late and lost controller presses on the PlayStation 2, and for missing chunks on the GameCube.

## Downloads

| Platform | File | Status |
|---|---|---|
| **PSP** | `Minecraft-Old-Gen-Edition-v2.1.4-PSP.zip` | Stable |
| **PlayStation 2** | `Minecraft-Old-Gen-Edition-v2.1.4-PS2.zip` | Playable |
| **Android** 2.0 and newer | `Minecraft-Old-Gen-Edition-v2.1.4-Android.apk` | Playable |
| **PC (Linux)** | `Minecraft-Old-Gen-Edition-v2.1.4-PC-Linux-x86_64.zip` | Playable |
| **Wii** | `Minecraft-Old-Gen-Edition-v2.1.4-Wii.zip` | Playable |
| **Nintendo 3DS** | `Minecraft-Old-Gen-Edition-v2.1.4-3DS.cia` (install with FBI), or the `.zip` for the Homebrew Launcher | Playable |
| **Xbox** (the first one) | `Minecraft-Old-Gen-Edition-v2.1.4-Xbox.zip` | Playable |
| **GameCube** | `Minecraft-Old-Gen-Edition-v2.1.4-GameCube-WIP.zip` | 🚧 Work in progress |

Each zip has a `README.txt` with the install steps.

> [!IMPORTANT]
> **You need to own Minecraft: Java Edition.** The PC version does not include its textures, sounds and music: the `README.txt` in the zip shows how to get them from your own copy.

> [!WARNING]
> **The GameCube build has not been tested much.** Expect bugs, and please report them.

**Updating from any 2.x version?** Your worlds still open. Back up your `saves` folder, then copy the new version over the old one. Worlds from v1.x and from Pocket Edition do not open.

## Changed since 2.1.3

**PlayStation 2**
- Button presses came late or got lost, and the camera went on turning after you let go of the stick. When started from USB or a hard drive, the game kept looking for an MX4SIO SD card adapter, and the controller could not be read while it did, about 0.1 seconds in every second. Now it only looks for one when the game is not found anywhere else. Thank you to Sawkez, who found the cause in [#63](https://github.com/Pencea-Flavius/OldGenCraft/issues/63). **We could not test this on a real PS2 yet**, so please tell us if it is better.
- If you start the game from an MX4SIO card through an older launcher, the start can take about 6 seconds longer.
- The menu background could show up with a black land and a purple sky.
- After leaving a world, the menu background could be missing, with dirt in its place and a red "TEX LOAD FAIL" line at the top. New in the second upload, from December 31. The PSP got the same fix.

**GameCube**
- In jungles and other dense places the memory filled up: parts of the world were missing or dark, and "STORAGE OOM" could show up. The view distance now gets shorter by itself when a place does not fit. Only tested in an emulator so far.

**All platforms**
- The same memory fixes are in every version.
- Torches and other light blocks are brighter at night, as on the consoles. They were too dark.
- Chests, signs, mob heads and enchanting tables no longer glow in the dark: they are as dark as the blocks around them. New in the second upload.
- Climbing into a boat from the water while you hold jump no longer throws you out again. Press jump once more to get out.
- A baby zombie riding a chicken now chases you and hits, and its body turns with its head.
- The end poem is twice as big on PS2, Wii, GameCube and Xbox. Speeding it up is slower now, so you can still read it, and the text no longer runs over the buttons.
- Fewer monsters appear outside at night. Nothing appears within 6 blocks of a torch, as before.
- A map you take from the Creative menu in the End or the Nether is now a map of that place. It was always the Overworld's, so in the End it stayed blank.
- The saving screen shows up right away.
- What's New, in Help & Options > How To Play, now lists 2.1.3 and 2.1.4. New in the second upload.

Coming from an older version? The [2.1.3 notes](https://github.com/Pencea-Flavius/OldGenCraft/releases/tag/v2.1.3) and [2.1.2 notes](https://github.com/Pencea-Flavius/OldGenCraft/releases/tag/v2.1.2) list what else changed, and this version has it all.
