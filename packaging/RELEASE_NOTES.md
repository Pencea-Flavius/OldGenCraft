<div align="center"><img src="https://raw.githubusercontent.com/Pencea-Flavius/OldGenCraft/main/.github/assets/splash.gif" width="640" alt="Minecraft: Old-Gen Edition"></div>

Fixes for the Xbox, zombie pigmen and split screen, plus fog and crosshair settings.

## Downloads

| Platform | File | Status |
|---|---|---|
| **PSP** | `Minecraft-Old-Gen-Edition-v2.2.1-PSP.zip` | Stable |
| **PlayStation 2** | `Minecraft-Old-Gen-Edition-v2.2.1-PS2.zip` | Playable |
| **Android** 2.0 and newer | `Minecraft-Old-Gen-Edition-v2.2.1-Android.apk` | Playable |
| **PC (Linux)** | `Minecraft-Old-Gen-Edition-v2.2.1-PC-Linux-x86_64.zip` | Playable |
| **Wii** | `Minecraft-Old-Gen-Edition-v2.2.1-Wii.zip` | Playable |
| **Nintendo 3DS** | `Minecraft-Old-Gen-Edition-v2.2.1-3DS.cia` (install with FBI), or the `.zip` for the Homebrew Launcher | Playable |
| **Original Xbox** | `Minecraft-Old-Gen-Edition-v2.2.1-Xbox.zip` | Playable |
| **GameCube** | `Minecraft-Old-Gen-Edition-v2.2.1-GameCube-WIP.zip` | 🚧 Work in progress |

Each zip has a `README.txt` with the install steps.

> [!IMPORTANT]
> **You need to own Minecraft: Java Edition.** The PC version does not include its textures, sounds and music: the `README.txt` in the zip shows how to get them from your own copy.

> [!WARNING]
> **The GameCube build has not been tested much.** Expect bugs, and please report them.

**Updating from any 2.x version?** Your worlds still open. Back up your `saves` folder, then copy the new version over the old one. Worlds from v1.x and from Pocket Edition do not open.

## Changed since 2.2.0

**Xbox**
- Hearts, the experience bar and item numbers no longer vanish for a frame now and then.

**PSP, Wii, GameCube, Xbox and 3DS**
- Parts of the world no longer vanish while you stand in a Nether portal or have Nausea.

**PSP-2000 and newer, Wii, Xbox, 3DS, Android and PC**
- Ghasts and the Ender Dragon can be seen as far as your view distance goes, instead of 32 blocks. Ghasts out there also move and shoot.

**PlayStation 2**
- Started from a USB drive or an SD card, the game no longer touches an internal hard drive. With one in a fat PS2, the game did not start until the drive was taken out.

**Nintendo 3DS**
- The game no longer starts with a black screen and music. It happened when the console had been on for more than about half an hour, and could also happen after a long time in sleep mode.

**All platforms**
- What you build no longer goes missing when the card or drive fails for a moment. One failed read was enough for the game to take a place as never visited and make new land there. Now it tries again, for reading and for saving. A place that was already replaced and saved does not come back.
- After you die far from your bed, you no longer come back stuck in the floor. In a room two blocks high you could also end up on the roof, or at the surface.
- Less stutter when a crowd of mobs is after you. Many of them could search for a way to you at the same moment. Now they take turns, so in a big crowd some set off a little later.
- Zombie pigmen leave you alone until you hit one of them. Before, they attacked anyone who came within 5 blocks. Once angry, they come faster.
- **Distance Fog** can be turned off, and is thinner than before.
- A player in bed lies the right way round.

**Split screen** (PlayStation 2, Wii, GameCube, Xbox and PC)
- Runs faster when the two players are far apart or flying around, most of all on the PlayStation 2. The sky and a search over the whole map were done again for each player in every frame.
- Two players at different edges of the world no longer make the game rebuild the sea there over and over.
- Blocks broken far away from the other player disappear at once. It could take a second, most of all on the PlayStation 2.
- The crosshair is smaller with two players. **Large Split Screen Crosshair** brings the big one back.
- With **Vertical Split Screen**, long rows of button prompts are no longer cut off at the edge of a player's half. What does not fit goes on a second row.
- **Large Crosshair** does the same for playing alone: turn it off for a smaller one.
- The chat says who joined and who left the game.

**New to split screen?** Press START on the second controller while you are in a world. The [2.2.0 notes](https://github.com/Pencea-Flavius/OldGenCraft/releases/tag/v2.2.0) have the details and everything else that came with it. This version has it all.
