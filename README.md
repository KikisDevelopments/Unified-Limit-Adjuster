<h1 align="center">Unified Limit Adjuster</h1>

<p align="center">
  <b>Raises GTA V's vehicle bone, physics part and extras limits, for detailed emergency vehicles in LSPDFR, single player and FiveM.</b><br>
  One ASI file. It changes the game in memory only, checks every place before it writes, and each feature has its own switch.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/GTA%20V%20Legacy-build%201.0.3889-0078d4.svg" alt="GTA V Legacy build 1.0.3889">
  <img src="https://img.shields.io/badge/platform-Windows-0078d4.svg" alt="Platform: Windows">
  <a href="LICENSE"><img src="https://img.shields.io/badge/licence-MIT-3a3a3a.svg" alt="Licence: MIT"></a>
  <a href="#status"><img src="https://img.shields.io/badge/status-beta-d69e2e.svg" alt="Status: beta"></a>
</p>

<p align="center">
  <a href="https://upfit.dev"><b>upfit.dev</b></a> · <a href="https://discord.gg/9SbVyeq8ZY"><b>Discord</b></a>
</p>

| | |
|---|---|
| **For** | People who build or drive police, fire and ambulance cars with more detail than the game allows |
| **Raises** | Vehicle bones 128 to 255, physics parts 64 to 128, vehicle extras 12 to 16 |
| **State** | Beta. [Tried in the game](#status) on one PC, in single player and in FiveM with one player |
| **Cost** | Free and open source, [MIT licence](#licence-and-credits) |
| **Get it** | [Download the beta](#install), or [build it from source](#build-from-source) |
| **Needs** | GTA V Legacy on Steam, build 1.0.3889, and an ASI loader. Story mode, or [FiveM](#fivem) |
| **Help** | [Discord](https://discord.gg/9SbVyeq8ZY), or [open an issue](https://github.com/KikisDevelopments/Unified-Limit-Adjuster/issues) |

<p align="center">
  <a href="#status">Status</a> ·
  <a href="#what-it-does">What it does</a> ·
  <a href="#install">Install</a> ·
  <a href="#fivem">FiveM</a> ·
  <a href="#settings">Settings</a> ·
  <a href="#works-with">Works with</a> ·
  <a href="#known-limits">Known limits</a> ·
  <a href="#getting-help">Getting help</a>
</p>

## Status

> [!IMPORTANT]
> **ULA is a beta for one game build, 1.0.3889.** On any other build it changes nothing and says so in `ula.log`.
> A game update needs a new ULA.

**Tried in GTA V:** in single player, on one PC, by the developer, with GTA V Legacy build 1.0.3889 on Steam.

- A 133-bone car with 68 physics parts: spawns and drives; windows shot out; hard crashes; bonnet, boot and doors torn off.
- A 127-bone car with 68 physics parts: the same.
- A 108-bone car with extras 1 to 16: all sixteen can be switched, and 1 to 12 work as before.
- A 64-siren car with a 64-siren plugin loaded beside ULA.
- Stock cars: windows break and repair as they do without ULA.
- Each feature switched off in the settings file.

**Tried in FiveM:** by the developer, with one player on a local server, on game build 3889.

- The 133-bone car, the 127-bone car with 68 physics parts and the car with 16 extras: the same results as in single player.

**Not tried in the game yet:** the original SirenSetting Limit Adjuster (32 sirens) beside ULA, siren bones at index 128 or
higher in FiveM or with a 32-siren plugin, another extras adjuster loaded at the same time, a car with more than 68 physics parts, and two players on one FiveM server.

## What it does

| Limit | Game | With ULA |
|---|---|---|
| Bones per vehicle | 128 | 255 |
| Physics parts per vehicle | 64 | 128 |
| Vehicle extras | `extra_1` to `extra_12` | `extra_1` to `extra_16` |

- **Bones.** A vehicle with more than 128 bones no longer crashes the game when it takes damage. Parts the game knows by name
  must still be among the first 128, see [Known limits](#known-limits).
- **Physics parts.** Above 64 parts the stock game hides the wrong part when glass breaks, for example the whole chassis, and
  can overrun a buffer when it copies the collision tree. ULA corrects both.
- **Extras.** The bone names `extra_13` to `extra_16` are added to the game's list. The game already handles them.

ULA changes game code in memory only. It does not change any file on disk. The ASI file is code-signed; Windows shows the
developer's own name as the publisher, not Kiki's Development.

## Install

1. You need an ASI loader (`dinput8.dll`), the same one ScriptHookV uses.
2. Get the newest beta from the [releases page](https://github.com/KikisDevelopments/Unified-Limit-Adjuster/releases). The
   SHA-256 sums are listed there.
3. Copy `UnifiedLimitAdjuster.asi` into the GTA V folder, beside `GTA5.exe`.
4. Start the game. `ula.log` and `UnifiedLimitAdjuster.ini` appear in the same folder.

To remove it, delete `UnifiedLimitAdjuster.asi` and `UnifiedLimitAdjuster.ini`.

### Check that it loaded

Open `ula.log`. The last line should read:

```
=== ULA done: 50 applied, 0 refused ===
```

Above it there is one line for each feature: applied, off in the ini, or skipped because another mod has changed that code.
If the log says "aborted" or "nothing changed", ULA changed nothing. That happens on any other game build.

## FiveM

ULA works in FiveM while FiveM runs game build 3889.

1. Open the FiveM Application Data folder and copy `UnifiedLimitAdjuster.asi` into its `plugins` folder. Make the folder if
   it is not there.
2. Start FiveM and join a server. `ula.log` and `UnifiedLimitAdjuster.ini` appear in the `plugins` folder.

- **Every player needs ULA.** A server cannot send it to its players.
- A player without ULA is expected to crash near a damaged car with more than 128 bones, as the game does without ULA. This
  has not been tried.
- A server that sets `sv_pureLevel 2` blocks all plugins.
- Not tested between two players yet. From the size of the game's network message, extras 13 to 15 should match between
  players and extra 16 should not.
- FiveM allows plugins [at your own risk](https://docs.fivem.net/docs/client-manual/) and gives no support for them.
- ULA gives no gameplay advantage, but it cannot promise how FiveM's or any server's anti-cheat treats a plugin. Ask the server's staff before you join with it if you are unsure.

## Settings

`UnifiedLimitAdjuster.ini` has one switch for each feature. 1 is on, 0 is off. All three are on by default. Restart the game
after a change.

| Switch | Feature |
|---|---|
| `Bones255 = 1` | Vehicle bones 128 to 255 |
| `Parts128 = 1` | Vehicle physics parts 64 to 128 |
| `Extras16 = 1` | Vehicle extras 13 to 16 |

Switch a feature off when another mod already does the same job.

## Works with

- **Siren limit plugins** in the style of SirenSetting Limit Adjuster. ULA does not touch siren code and does not include a
  siren plugin. Tried in the game with SentinelSirenExpanderV (64 sirens). The original SSLA (32 sirens) is checked against
  its source only.
- **Lenny's Mod Loader, ScriptHookV, TrainerV.**

**Do not run it together with** any other adjuster for the vehicle bone limit, the physics part limit or vehicle extras,
unless you switch the matching ULA feature off. They change the same places in the game. If another mod has changed one of
those places first, ULA skips that feature and says so in `ula.log`.

## Known limits

- Parts on bone 128 and up get no bullet holes, scrapes or dirt. Put parts that should show damage in the first 128 bones.
- **Parts the game knows by name must be among the first 128 bones.** The game has this limit and ULA does not lift it.
  A car that breaks the rule can spawn without wheels, fall through the ground or freeze the game.
  Tested on two cars, one in single player and one in FiveM: both failed with wheels and chassis parts past the first 128 and worked once the bones were renumbered.
  - Count the hierarchy from the top, with `chassis` as 0. The order in the modelling tool is the order in the file.
  - Must be in the first 128: `chassis`, `chassis_lowlod`, `chassis_dummy`, `bodyshell`, wheels, suspension, hubs, doors, handles, bonnet, boot, bumpers, wings, windows, windscreens, all lights, dials, steering wheel, engine, exhausts, `siren1` to `siren20`, `siren_glass1` to `siren_glass20`, all extras, `misc_a` to `misc_z` and mod parts.
  - May come after: seats, wheel meshes, `siren21` and up, and parts with names of your own. `siren33` to `siren44` past the first 128 flashed with a 64-siren plugin on one test car in single player; FiveM and other siren plugins are not tried.
- **Building in ZModeler 3: raise its own bone limit too.**
  - ZModeler stops at 128 bones per vehicle by default. Its author gives these steps to raise it.
  - Open Settings > Profile > Editor, then go to Preferences > Filters > GTA Rage.
  - Set "Max bones" from 128 to 256, press OK and restart ZModeler.
  - If the value goes back to 128, set it again and use "Save profile" to keep it.
  - The first-128 rule for named parts still applies after this.
- **Cars over 128 bones from some modelling tools need their files repaired.**
  - Above 128 bones, some tools write each mesh with its own short bone list. The game does not read that list on vehicles, so most of the car follows the wrong bones.
  - Signs: the body disappears when an extra is switched off, windows move with the sirens, and doors leave their paint behind when they open.
  - Reordering the hierarchy does not cure this. The model files have to be rewritten into the form the game's own cars use. ULA does not do that yet.
  - A repair tool is in preparation and is not released yet. It has repaired one such car, which then worked in FiveM.
- Without ULA, or with `Extras16` off, parts on `extra_13` to `extra_16` are always visible. Use them for optional equipment,
  not for parts that must be hidden by default.
- `carcols` kits can name `extra_13` and `extra_14` but not `extra_15` or `extra_16`.
- Keep cars to 123 physics parts or fewer. From 124 parts up the game can crash when the car is hit. This was found in the
  game code and is not fixed yet. More than 128 parts is not supported at all.
- Above 64 physics parts, a wheel can be hidden when the part 64 places after it breaks off. Keep that part unbreakable.
- GTA Online and GTA V Enhanced are not supported.

## Getting help

Ask on [Discord](https://discord.gg/9SbVyeq8ZY) or [open an issue](https://github.com/KikisDevelopments/Unified-Limit-Adjuster/issues/new/choose).
Please include:

- `ula.log` from the GTA V folder, or from the FiveM `plugins` folder
- the newest `.dmp` file from `%LOCALAPPDATA%\Rockstar Games\GTAV\CrashLogs`, if the game crashed
- the car, and what you did just before it happened
- your list of other ASI files

Please never attach game files or other people's models.

## Build from source

1. Install the Visual Studio 2022 Build Tools with the *Desktop development with C++* workload.
2. Get the source and build it:

   ```
   git clone https://github.com/KikisDevelopments/Unified-Limit-Adjuster.git
   cd Unified-Limit-Adjuster
   src\build.bat
   ```

3. The result is `src\UnifiedLimitAdjuster.asi`.

[src/ula.cpp](src/ula.cpp) holds the installer and the table of every change with its expected bytes.
[src/detours.asm](src/detours.asm) holds the routines the hooks jump to.

## How ULA is built

ULA is made by one person with heavy use of AI coding assistants. The maintainer decides what gets built and tests it in the
game; the AI did the analysis of the game code and wrote the code and most of the documentation. ULA itself has no AI in it,
works on your PC and sends nothing anywhere. The source is open, so you can check for yourself.

## Licence and credits

ULA is by Kiki's Development, under the [MIT licence](LICENSE). It is independent code and contains no code or files from
other mods. Please link to the release page instead of re-uploading the file, so people get the build that matches their
game version.

ULA is a fan-made tool. **It is not affiliated with or endorsed by Rockstar Games or Take-Two Interactive.** Grand Theft
Auto V is a trademark of Take-Two Interactive. The other products named here belong to their owners.
