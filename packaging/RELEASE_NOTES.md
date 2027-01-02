<div align="center"><img src="https://raw.githubusercontent.com/Pencea-Flavius/OldGenCraft/main/.github/assets/splash.gif" width="640" alt="Minecraft: Old-Gen Edition"></div>

A fix release after the first days of LAN multiplayer. If something is still wrong, tell me on [Discord](https://discord.gg/uQddmU7Vra) or in the issues.

## Downloads

| Platform | File | Status |
|---|---|---|
| PSP | `Minecraft-Old-Gen-Edition-v2.2.3-PSP.zip` | Stable |
| Wii | `Minecraft-Old-Gen-Edition-v2.2.3-Wii.zip` | Stable |
| Original Xbox | `Minecraft-Old-Gen-Edition-v2.2.3-Xbox.zip` | Stable |
| PlayStation 2 | `Minecraft-Old-Gen-Edition-v2.2.3-PS2.zip` | Playable |
| GameCube | `Minecraft-Old-Gen-Edition-v2.2.3-GameCube.zip` | Playable |
| Nintendo 3DS | `Minecraft-Old-Gen-Edition-v2.2.3-3DS.cia` (FBI) or the `.zip` (Homebrew Launcher) | Playable |
| Android 2.0+ | `Minecraft-Old-Gen-Edition-v2.2.3-Android.apk` | Playable |
| PC (Linux) | `Minecraft-Old-Gen-Edition-v2.2.3-PC-Linux-x86_64.zip` | Playable |

The install steps are in the `README.txt` inside each zip. The PC version needs the files from your own copy of Java Edition, that's explained there too.

Worlds from any 2.x version still work. Copy the new version over the old one and keep your `saves` folder. Worlds from v1.x and Pocket Edition don't open.

## Fixes

- 3DS: new land loads faster again on the old models, 2.2.2 was 2-3 times slower than 2.0.0 there. Luma's menu still works like before.
- Boats no longer break by themselves. It happened on lily pads and when a second player sat in one.
- Joining somebody's flat world no longer gives you a black sky in the daytime.
- Wii: guests could lose the connection while joining a world hosted on a Wii, that should be much better now.
- PS2: newer driver for memory cards with an SD card (MMCE, like SD2PSX). Someone had the textures and the sound stop loading from one. I don't have such a card, so please tell me if it helped.
- You can't start split screen in an online game for now. The others couldn't see the second player.

## LAN multiplayer (beta)

- Turn on Online Game when you create or load a world. Everyone on the same network will see it in Join Game.
- All platforms can play together. Get 2.2.3 on all of them, the host and the guests.
- A PC takes 7 guests, Android takes 3 (1 on phones with little memory), everything else takes 1.
- Two PSPs can play over Ad Hoc and two 3DSes over Local Play, no router needed.
- The PS2 needs a network adapter and the GameCube a Broadband Adapter.
- LAN only for now, you can't play over the internet yet. It's still a beta, so back up your world before you let people in.
