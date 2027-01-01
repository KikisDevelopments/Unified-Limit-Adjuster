# Changelog

User-visible changes to Unified Limit Adjuster, newest first. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

### Documentation

- The first-128 rule in the readme is corrected and now links the game's full list of known bone names.
- Extra 10 must be named `extra_ten`.

## [0.2.0] More limits and a repair for cars over 128 bones - 2027-01-01

### Added

- **Vehicle extras `extra_17` to `extra_26`** (`Extras26`).
- **Bullet holes and scrapes on bones 128 to 254** (`DecalsHighBones`). Before, parts on those bones took none.
- **Add-on vehicle model slots raised from 640 to at least 768** (`AddonCapacity`). A larger value in a gameconfig is kept.
- **Safety net for misplaced named parts** (`NamedBoneGuard`). A part the game knows by name that sits past bone 127 now
  counts as missing, and `ula.log` names it with its position. Before, such a car could fall through the ground or freeze
  the game.
- **Repair at load** (`AutoBoneFix`, off by default). For a car with more than 128 bones, ULA renumbers the bones in memory
  so that named parts are among the first 128, and rewrites mesh bone numbers into the form the game reads. The car's
  files are not changed.

### Fixed

- A car with 124 to 128 physics parts no longer risks a crash when it is hit.
- Above 64 physics parts, a wheel is no longer hidden when the part 64 places after it breaks off.

### Changed

- The default settings file has eight switches. An old settings file still works: a missing switch counts as on, except
  `AutoBoneFix`.
- With the default settings `ula.log` ends `117 applied, 0 refused`.

### Tried in the game

- Single player: every feature above. The two fixes ran on a test build, the rest on the signed file. See the readme for
  the cars.
- FiveM, one player on a local server: the signed release file with default settings, extras 1 to 26, and `AutoBoneFix` on a builder's 136-bone car with a 64-siren
  plugin loaded.

### Not tried yet

- two players on one FiveM server
- `AutoBoneFix` on more than two cars, on a car with cloth, or over a long session

### Thanks

- Thanks to Chris' Creations for first finding the fault in cars with more than 128 bones, and for letting his car be used for testing.

### Known limits

- Parts the game knows by name must be among the first 128 bones, or the car needs `AutoBoneFix` or repaired files.
- In FiveM, extras 16 to 26 are not sent to other players.
- More than 128 physics parts is not supported.

## [0.1.1] FiveM - 2026-12-31

### Added

- **ULA now loads in FiveM** on game build 3889. The file carries the build tag that FiveM asks for. Nothing else in the
  program changed.

### Tried in the game

- FiveM, one player on a local server: the 133-bone car, the 127-bone car with 68 physics parts and the car with 16 extras.

### Not tried yet

- two players on one FiveM server

## [0.1.0] First public beta - 2026-12-31

For GTA V Legacy, Steam, build 1.0.3889.

### Added

- **Vehicle bones 128 to 255.**
- **Vehicle physics parts 64 to 128.**
  - The collision tree of a vehicle with more than 64 parts no longer overruns its header buffer when the game copies it.
  - Breaking glass on part 64 or higher no longer hides another part.
- **Vehicle extras `extra_13` to `extra_16`.**
- The ASI file is code-signed.
- **`UnifiedLimitAdjuster.ini`** switches each of the three features on or off.
- Each feature is applied whole or not at all. ULA checks the original bytes at every place first. When another mod has
  changed a place that one feature needs, only that feature is skipped. The result is written to `ula.log`.

### Known limits

- Parts on bone 128 and up are skipped for bullet holes, scrapes and dirt.
- Keep cars to 123 physics parts or fewer.

### Tried in the game

- a 133-bone car with 68 physics parts
- a 127-bone car with 68 physics parts
- a 108-bone car with 16 extras
- a 64-siren car with SentinelSirenExpanderV loaded
- stock cars
- each feature switched off in the ini

### Not tried yet

- the original SirenSetting Limit Adjuster (32 sirens) in the game
- siren bones at index 128 or higher
- another vehicle extras adjuster loaded at the same time
- a car with more than 68 physics parts
