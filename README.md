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
| **Raises** | Vehicle bones 128 to 255, physics parts 64 to 128, vehicle extras 12 to 26, add-on model slots 640 to 768 |
| **Also** | Repairs cars with more than 128 bones while they load, as an option |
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
  <a href="#for-vehicle-builders">For vehicle builders</a> ·
  <a href="#known-limits">Known limits</a> ·
  <a href="#getting-help">Getting help</a>
</p>

## Status

> [!IMPORTANT]
> **ULA is a beta for one game build, 1.0.3889.** On any other build it changes nothing and says so in `ula.log`.
> A game update needs a new ULA.

**Tried in GTA V:** in single player, on one PC, by the developer, with GTA V Legacy build 1.0.3889 on Steam.

- A 133-bone car and a 127-bone car, each with 68 physics parts: driven, windows shot out, crashed hard, bonnet, boot and doors torn off.
- Cars with 123 and 128 physics parts: hit and broken up without a crash.
- A car with more than 64 physics parts: a wheel stays visible when the part 64 places after it breaks off.
- A car with extras 1 to 26: all 26 switch on and off.
- Nine add-on cars loaded at once with no gameconfig.
- Test panels on bones 127 to 132: the panels on bones 128 and up take bullet holes and scrapes with `DecalsHighBones` on and none with it off.
- A 136-bone car with three wheels and two chassis helpers past bone 127:
  - Without ULA's help it sinks through the ground.
  - With `NamedBoneGuard` it stays on the ground, and `ula.log` names the five bones.
  - With `AutoBoneFix` it has four wheels and drives, and its doors, extras and sirens work.
- A car with `siren33` to `siren44` on bones 128 to 139, with a 64-siren plugin: they flash.
- Stock cars, a jet and a helicopter: no change.

**Tried in FiveM:** by the developer, with one player on a local server, on game build 3889.

- The 133-bone car, the 127-bone car and the car with 26 extras: the same results as in single player.
- The signed release with its default settings: `ula.log` ends `117 applied, 0 refused`. A 136-bone car with named parts past bone 127 stays on the ground there too, and the log names the bones.
- `AutoBoneFix` on a builder's 136-bone car that needed both repairs. Before, its body followed `extra_1` and its windows followed siren bones. With the switch on, the body, windows, doors and steering wheel are right. The car was deleted and spawned again several times, with a 64-siren plugin loaded.

**Not tried in the game yet:**

- two players on one FiveM server
- `AutoBoneFix` on more than two cars, on a car with cloth, or over a long session
- a 32-siren plugin beside ULA
- another bone, part or extras adjuster loaded at the same time

## What it does

| Limit | Game | With ULA |
|---|---|---|
| Bones per vehicle | 128 | 255 |
| Physics parts per vehicle | 64 | 128 |
| Vehicle extras | `extra_1` to `extra_12` | `extra_1` to `extra_26` |
| Add-on vehicle model slots | 640 | 768 |

- **Bones.** A vehicle with more than 128 bones no longer crashes the game when it takes damage. Parts on bones 128 and up take bullet holes and scrapes like any other part.
- **Physics parts.** Above 64 parts the stock game hides the wrong part when glass or a panel breaks, and from 124 parts it can crash when the car is hit. ULA corrects both.
- **Extras.** `extra_13` to `extra_26` are added.
- **Model slots.** More add-on vehicles load without a gameconfig. A larger value in your own gameconfig is kept.
- **Safety net.** A car with a named part past bone 127 no longer falls through the ground, and `ula.log` names the misplaced bones. The freeze that some such cars cause is also prevented; that part is checked against the game code and not yet seen in the game. See [For vehicle builders](#for-vehicle-builders).
- **Repair at load, off by default.** `AutoBoneFix` repairs a car with more than 128 bones in memory each time it loads. The car's files are not changed.

ULA changes game code in memory only. It does not change any file on disk. The ASI file is code-signed. Windows shows the
developer's own name as the publisher, not Kiki's Development.

## Install

1. You need an ASI loader (`dinput8.dll`), the same one ScriptHookV uses.
2. Get the newest beta from the [releases page](https://github.com/KikisDevelopments/Unified-Limit-Adjuster/releases). The
   SHA-256 sums are listed there.
3. Copy `UnifiedLimitAdjuster.asi` into the GTA V folder, beside `GTA5.exe`.
4. Start the game. `ula.log` and `UnifiedLimitAdjuster.ini` appear in the same folder.

To remove it, delete `UnifiedLimitAdjuster.asi` and `UnifiedLimitAdjuster.ini`.

**Updating from 0.1.x:** replace the ASI. Your old ini still works. The new features count as on when their switch is
missing, except `AutoBoneFix`. To see every switch, delete the ini and ULA writes a new one.

### Check that it loaded

Open `ula.log`. With the default settings the last line of the start-up part reads:

```
=== ULA done: 117 applied, 0 refused ===
```

Above it there is one line for each feature: applied, off in the ini, or skipped because another mod has changed that code.
The number is lower when a feature is switched off. If the log says "aborted" or "nothing changed", ULA changed nothing.
That happens on any other game build.

## FiveM

ULA works in FiveM while FiveM runs game build 3889.

1. Open the FiveM Application Data folder and copy `UnifiedLimitAdjuster.asi` into its `plugins` folder. Make the folder if
   it is not there.
2. Start FiveM and join a server. `ula.log` and `UnifiedLimitAdjuster.ini` appear in the `plugins` folder.

- **Every player needs ULA.** A server cannot send it to its players.
- **`AutoBoneFix` is a setting on each player's PC.** A player who leaves it off sees an unrepaired car. A car whose files are already repaired needs no switch.
- **Extras 1 to 15 are sent to other players by the game. Extras 16 to 26 are not.** Other players may see them differently from the driver.
- A player without ULA is expected to crash near a damaged car with more than 128 bones, as the game does without ULA. This
  has not been tried.
- A server that sets `sv_pureLevel 2` blocks all plugins.
- FiveM already has more model slots than ULA asks for, so `AddonCapacity` changes nothing there.
- FiveM allows plugins [at your own risk](https://docs.fivem.net/docs/client-manual/) and gives no support for them.
- ULA gives no gameplay advantage, but it cannot promise how FiveM's or any server's anti-cheat treats a plugin. Ask the server's staff before you join with it if you are unsure.

## Settings

`UnifiedLimitAdjuster.ini` has one switch for each feature. 1 is on, 0 is off. Restart the game after a change.

| Switch | Default | Feature |
|---|---|---|
| `Bones255` | 1 | Vehicle bones 128 to 255 |
| `DecalsHighBones` | 1 | Bullet holes and scrapes on bones 128 to 254. Needs `Bones255` |
| `Parts128` | 1 | Vehicle physics parts 64 to 128 |
| `Extras16` | 1 | Vehicle extras 13 to 16 |
| `Extras26` | 1 | Vehicle extras 17 to 26. Needs `Extras16` |
| `AddonCapacity` | 1 | Add-on vehicle model slots, 640 to at least 768 |
| `NamedBoneGuard` | 1 | A named part past bone 127 counts as missing and is listed in `ula.log` |
| `AutoBoneFix` | 0 | Repairs cars with more than 128 bones while they load. Needs `Bones255` |

Switch a feature off when another mod already does the same job.

## Works with

- **Siren limit plugins.** ULA does not touch siren code and does not include a siren plugin. Tried in the game with a
  64-siren plugin, in single player and in FiveM. A 32-siren plugin is checked against its source only.
- **Lenny's Mod Loader, ScriptHookV, TrainerV.**

**Do not run it together with** any other adjuster for the vehicle bone limit, the physics part limit or vehicle extras,
unless you switch the matching ULA feature off. They change the same places in the game. If another mod has changed one of
those places first, ULA skips that feature and says so in `ula.log`.

## For vehicle builders

### The first-128 rule

**Parts the game knows by name must be among the first 128 bones.** The game stores the position of each named part in a
slot that counts to 127. ULA cannot widen that slot.

- Count the hierarchy from the top, with `chassis` as 0. The order in the modelling tool is the order in the file.
- **Must be in the first 128:** every name in [docs/known-bone-names.txt](docs/known-bone-names.txt), which is the game's
  own list of 609, and `extra_13` to `extra_26`. The main groups are `chassis`, `chassis_lowlod`, `chassis_dummy`,
  `bodyshell`, wheels, suspension, hubs, doors, handles, bonnet, boot, bumpers, wings, roof, spoiler, windows, windscreens,
  all lights, number plate, dials, steering wheel, engine, petrol cap and tank, exhausts, `siren1` to `siren20`,
  `siren_glass1` to `siren_glass20`, all extras, `misc_a` to `misc_z`, `misc_1`, `misc_2`, `misc_10` to `misc_12` and
  mod parts.
- **May come after:** seats, wheel meshes, `siren21` and up, `siren_glass21` and up, and most parts with names of your
  own.
- **About one invented name in a hundred counts as a known one.** The game matches parts by a short code made from the
  name, and some names share a code. `misc_f42` is one example. `NamedBoneGuard` lists such a bone in `ula.log` like any
  other, under the known name it collides with.
- **Extra 10 must be named `extra_ten`.** The game does not know `extra_10` as an extra.
- Planes, helicopters, bikes, boats and trailers have more known names than cars.
- A car can have up to 255 bones, but no more than 128 of them can be named parts.

A car that breaks the rule loses those parts. Without ULA's safety net it can also spawn without wheels, fall through the
ground or freeze the game. With `NamedBoneGuard` on, `ula.log` lists each misplaced bone with its position.

### Three ways to follow it

1. **Order the hierarchy yourself.** Move seats, wheel meshes and parts with your own names to the bottom.
2. **Let ULA renumber the bones when the car loads.** Set `AutoBoneFix = 1`. Every player needs the switch on.
3. **Repair the files once.** A repair tool is in preparation. A repaired car works for every player who has ULA, with no
   switch.

### ZModeler 3: raise its own bone limit

ZModeler stops at 128 bones per vehicle by default. Raise the limit before you export a car with more than 128 bones.
Its author gives these steps.

1. Open Settings > Profile > Editor, then go to Preferences > Filters > GTA Rage.
2. Set "Max bones" from 128 to 256, press OK and restart ZModeler.
3. If the value goes back to 128, set it again and use "Save profile" to keep it.

### When the body or the windows follow the wrong part

Some cars with more than 128 bones are exported with a short bone list on each mesh. The game does not read that list on
vehicles, so most of the car follows the wrong bones.

- Signs: the body disappears when an extra is switched off, windows move with the sirens, and doors leave their paint
  behind when they open.
- Reordering the hierarchy does not cure this.
- `AutoBoneFix` repairs it at load. Seen on one builder's car, in FiveM.
- Raise ZModeler's bone limit before you export a car with more than 128 bones. One builder exported the same car
  before and after raising it to 256. The export before had the fault and the export after did not. This is one car, so
  check your own export in the game.

### What `AutoBoneFix` does and does not do

- It acts only on cars with more than 128 bones that need it. Every other vehicle passes through unchanged.
- It changes the car in memory. The files on disk, and any lock on them, stay as they are.
- It writes one line per repaired file to `ula.log`, so two per car, or the reason it left a car alone.
- It leaves a car alone when no order fits all named parts in the first 128, when the car has cloth, or when the file is
  not what it expects. `NamedBoneGuard` still covers such a car.
- It is off by default because it is new. It has repaired two cars so far.

### Other notes

- Please link to the release page and do not put the ASI in your pack. Players then get the build that matches their game.
- Without ULA, parts on `extra_13` to `extra_26` are always visible. Use them for optional equipment, not for parts that
  must be hidden by default.

## Known limits

- More than 128 physics parts is not supported.
- `carcols` kits: ULA adds the names `extra_15` to `extra_26` for kits. Extras 13 and up are not tried in a kit in the game.
- Parts named `siren_glass1` to `siren_glass20` take no bullet holes, on any bone. The game works that way.
- In FiveM, extras 16 to 26 are not sent to other players.
- GTA Online and GTA V Enhanced are not supported.
- A game update needs a new ULA build.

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

Thanks to Chris' Creations for first finding the fault in cars with more than 128 bones, and for letting his car be used for testing.

ULA is a fan-made tool. **It is not affiliated with or endorsed by Rockstar Games or Take-Two Interactive.** Grand Theft
Auto V is a trademark of Take-Two Interactive. The other products named here belong to their owners.
