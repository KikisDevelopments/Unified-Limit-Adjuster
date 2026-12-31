# Unified Limit Adjuster (ULA)
Version 0.1.0, beta. By Kiki's Development. MIT license, see [LICENSE](LICENSE).

GTA V Legacy, Steam, build 1.0.3889 only. Story mode only.

## What it does
- Raises the vehicle bone limit from 128 to 255.
- Raises the physics part limit from 64 to 128. Above 64 parts the stock game
  hides the wrong part when glass breaks, for example the whole chassis.
  Keep cars to 123 parts for now, see Known limits.
- Adds the vehicle extras extra_13 to extra_16.

It changes game code in memory only. It does not change any file on disk.

## Install
1. You need an ASI loader (dinput8.dll), the same one ScriptHookV uses.
2. Copy UnifiedLimitAdjuster.asi into the GTA V folder, beside GTA5.exe.
3. Start the game. ula.log and UnifiedLimitAdjuster.ini appear in the same
   folder.

To remove it, delete UnifiedLimitAdjuster.asi and UnifiedLimitAdjuster.ini.

## Check that it loaded
Open ula.log. The last line should read:
  `=== ULA done: 50 applied, 0 refused ===`
Above it there is one line for each feature: applied, off in the ini, or
skipped because another mod has changed that code. If the log says "aborted"
or "nothing changed", ULA changed nothing. That happens on any other game
build. Send the log.

## Settings
UnifiedLimitAdjuster.ini has one switch for each feature. 1 is on, 0 is off.
All three are on by default. Restart the game after a change.

- `Bones255 = 1`: vehicle bones 128 to 255
- `Parts128 = 1`: vehicle physics parts 64 to 128
- `Extras16 = 1`: vehicle extras 13 to 16

Switch a feature off when another mod already does the same job.

## Works with
- SirenSetting Limit Adjuster style siren plugins. ULA does not touch siren
  code and does not include a siren plugin. Tested in game with
  SentinelSirenExpanderV (64 sirens). The original SSLA (32 sirens) is
  checked against its source only, not yet run in game.
- Lenny's Mod Loader, ScriptHookV, TrainerV.

## Do not run it together with
- Any other adjuster for the vehicle bone limit, the physics part limit or
  vehicle extras, unless you switch the matching ULA feature off in the ini.
  They change the same places in the game. If another mod has changed one of
  those places first, ULA skips that feature and says so in ula.log. If
  another mod has already added extras 13 to 16, ULA is written to skip its
  own, but that combination has not been run yet.

## Known limits
- Parts on bone 128 and up get no bullet holes, scrapes or dirt. Put parts
  that should show damage in the first 128 bones.
- extra_1 to extra_16 bones must sit at a bone index below 128.
- carcols kits can name extra_13 and extra_14 but not extra_15 or extra_16.
- Above 64 physics parts, a wheel can be hidden when the part 64 places
  after it breaks off. Keep that part unbreakable.
- Keep cars to 123 physics parts or fewer. From 124 parts up the game can
  crash when the car is hit. This is found in the game code and not yet
  fixed. More than 128 parts is not supported at all.
- Without ULA, or with Extras16 off, parts on extra_13 to extra_16 are
  always visible. Use them for optional equipment, not for parts that must
  be hidden by default.
- A game update needs a new ULA build.

## What to test and report
- Stock cars: drive, crash, break and repair windows. Anything different
  from the game without ULA?
- Your own cars with more than 128 bones, more than 64 physics parts, or
  extras 13 to 16: spawn, lights, damage, parts breaking off, repair.
- Cars with siren bones at index 128 or higher. This is not tested yet.

## Sharing
You may share and change this under the MIT license. Please link to the
official release page instead of re-uploading the file, so people get the
build that matches their game version.

## Reporting a problem
Send:
- ula.log from the GTA V folder
- the newest .dmp file from
  `%LOCALAPPDATA%\Rockstar Games\GTAV\CrashLogs`
- the car and what you did just before it happened
- your list of other ASI files

## About
ULA is written by Kiki's Development. It is independent code and contains no
code or files from other mods.

## Build from source
Needs Visual Studio 2022 Build Tools with the C++ workload. Run `srcuild.bat`.
It assembles `detours.asm` with ml64, compiles `ula.cpp` with cl and links
`UnifiedLimitAdjuster.asi`.
