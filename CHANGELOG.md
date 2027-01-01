# Changelog

User-visible changes to Unified Limit Adjuster, newest first. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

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
