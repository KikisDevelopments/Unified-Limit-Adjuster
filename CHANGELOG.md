# Changelog

## 0.1.0
First test release. GTA V Legacy, Steam, build 1.0.3889.

- Vehicle bone limit raised from 128 to 255.
- Physics part limit raised from 64 to 128.
  - The collision tree of a vehicle with more than 64 parts no longer
    overruns its header buffer when the game copies it.
  - Breaking glass on part 64 or higher no longer hides another part.
- Vehicle extras extra_13 to extra_16 added.
- Parts on bone 128 and up are skipped for bullet holes, scrapes and dirt.
- Applies all 50 code changes or none. It checks the original bytes at every
  place first and writes the result to ula.log.

Tested in game on build 3889 with:
- a 133-bone car with 68 physics parts
- a 127-bone car with 68 physics parts
- a 108-bone car with 16 extras
- a 64-siren car with SentinelSirenExpanderV loaded
- stock cars

Not tested yet:
- the original SirenSetting Limit Adjuster (32 sirens) in game
- siren bones at index 128 or higher
- another vehicle extras adjuster loaded at the same time
