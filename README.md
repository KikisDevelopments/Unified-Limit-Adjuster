# Unified Limit Adjuster (ULA)
Version 0.1.0, test build. By Kiki's Development. MIT license, see [LICENSE](LICENSE).

GTA V Legacy, Steam, build 1.0.3889 only. Story mode only.

## What it does
- Raises the vehicle bone limit from 128 to 255.
- Raises the physics part limit from 64 to 128. Above 64 parts the stock game
  hides the wrong part when glass breaks, for example the whole chassis.
- Adds the vehicle extras extra_13 to extra_16.

It changes game code in memory only. It does not change any file on disk.

## Install
1. You need an ASI loader (dinput8.dll), the same one ScriptHookV uses.
2. Copy UnifiedLimitAdjuster.asi into the GTA V folder, beside GTA5.exe.
3. Start the game. ula.log appears in the same folder.

To remove it, delete UnifiedLimitAdjuster.asi.

## Check that it loaded
Open ula.log. The last line should read:
  `=== ULA done: 50 applied, 0 refused ===`
If it says "aborted" or "nothing changed", ULA changed nothing. That happens
on any other game build, or when another mod has already changed one of the
same places in the game. Send the log.

## Works with
- SirenSetting Limit Adjuster style siren plugins. ULA does not touch siren
  code and does not include a siren plugin. Tested in game with
  SentinelSirenExpanderV (64 sirens). The original SSLA (32 sirens) is
  checked against its source only, not yet run in game.
- Lenny's Mod Loader, ScriptHookV, TrainerV.

## Do not run it together with
- Any other adjuster for the vehicle bone limit, the physics part limit or
  vehicle extras. They change the same places in the game, and ULA already
  covers all three. If another mod has changed one of those places first, ULA
  changes nothing and says so in ula.log. If another mod has already added
  extras 13 to 16, ULA is written to skip its own, but that combination has
  not been run yet.

## Known limits
- Parts on bone 128 and up get no bullet holes, scrapes or dirt. Put parts
  that should show damage in the first 128 bones.
- extra_1 to extra_16 bones must sit at a bone index below 128.
- carcols kits can name extra_13 and extra_14 but not extra_15 or extra_16.
- Above 64 physics parts, a wheel can be hidden when the part 64 places
  after it breaks off. Keep that part unbreakable.
- More than 128 physics parts is not supported.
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
