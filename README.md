<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/brand/ula-dark.svg">
    <img src="assets/brand/ula-light.svg" alt="ULA" width="300">
  </picture>
</p>

<h1 align="center">Unified Limit Adjuster</h1>

<p align="center">
  <b>Raises GTA V's vehicle bone, physics part and extras limits, for detailed emergency vehicles in LSPDFR and single player.</b><br>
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
| **State** | Beta. [Tried in the game](#status) on one PC, in single player |
| **Cost** | Free and open source, [MIT licence](#licence-and-credits) |
| **Get it** | [Download the beta](#install), or [build it from source](#build-from-source) |
| **Needs** | GTA V Legacy on Steam, build 1.0.3889, and an ASI loader. Story mode only |
| **Help** | [Discord](https://discord.gg/9SbVyeq8ZY), or [open an issue](https://github.com/KikisDevelopments/Unified-Limit-Adjuster/issues) |

<p align="center">
  <a href="#status">Status</a> ·
  <a href="#what-it-does">What it does</a> ·
  <a href="#install">Install</a> ·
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

**Not tried in the game yet:** the original SirenSetting Limit Adjuster (32 sirens) beside ULA, siren bones at index 128 or
higher, another extras adjuster loaded at the same time, and a car with more than 68 physics parts.

## What it does

| Limit | Game | With ULA |
|---|---|---|
| Bones per vehicle | 128 | 255 |
| Physics parts per vehicle | 64 | 128 |
| Vehicle extras | `extra_1` to `extra_12` | `extra_1` to `extra_16` |

- **Bones.** A vehicle with more than 128 bones no longer crashes the game when it takes damage.
- **Physics parts.** Above 64 parts the stock game hides the wrong part when glass breaks, for example the whole chassis, and
  can overrun a buffer when it copies the collision tree. ULA corrects both.
- **Extras.** The bone names `extra_13` to `extra_16` are added to the game's list. The game already handles them.

ULA changes game code in memory only. It does not change any file on disk.

## Install

1. You need an ASI loader (`dinput8.dll`), the same one ScriptHookV uses.
2. Get the newest beta from the [releases page](https://github.com/KikisDevelopments/Unified-Limit-Adjuster/releases). Compare
   the file with the SHA-256 sum listed there.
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
- `extra_1` to `extra_16` bones must sit at a bone index below 128.
- Without ULA, or with `Extras16` off, parts on `extra_13` to `extra_16` are always visible. Use them for optional equipment,
  not for parts that must be hidden by default.
- `carcols` kits can name `extra_13` and `extra_14` but not `extra_15` or `extra_16`.
- Keep cars to 123 physics parts or fewer. From 124 parts up the game can crash when the car is hit. This was found in the
  game code and is not fixed yet. More than 128 parts is not supported at all.
- Above 64 physics parts, a wheel can be hidden when the part 64 places after it breaks off. Keep that part unbreakable.
- Story mode only. ULA is not made for GTA Online or FiveM, and GTA V Enhanced is not supported.

## Getting help

Ask on [Discord](https://discord.gg/9SbVyeq8ZY) or [open an issue](https://github.com/KikisDevelopments/Unified-Limit-Adjuster/issues/new/choose).
Please include:

- `ula.log` from the GTA V folder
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
