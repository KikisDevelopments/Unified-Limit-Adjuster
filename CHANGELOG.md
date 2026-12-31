# Changelog

## 0.1.0
First public beta. GTA V Legacy, Steam, build 1.0.3889.

- Vehicle bone limit raised from 128 to 255.
- Physics part limit raised from 64 to 128.
  - The collision tree of a vehicle with more than 64 parts no longer
    overruns its header buffer when the game copies it.
  - Breaking glass on part 64 or higher no longer hides another part.
- Vehicle extras extra_13 to extra_16 added.
- Parts on bone 128 and up are skipped for bullet holes, scrapes and dirt.
- UnifiedLimitAdjuster.ini switches each of the three features on or off.
- Each feature is applied whole or not at all. ULA checks the original bytes
  at every place first. When another mod has changed a place that one feature
  needs, only that feature is skipped. The result is written to ula.log.

Tested in game on build 3889 with:
- a 133-bone car with 68 physics parts
- a 127-bone car with 68 physics parts
- a 108-bone car with 16 extras
- a 64-siren car with SentinelSirenExpanderV loaded
- stock cars
- each feature switched off in the ini

Not tested yet:
- the original SirenSetting Limit Adjuster (32 sirens) in game
- siren bones at index 128 or higher
- another vehicle extras adjuster loaded at the same time
- a car with more than 68 physics parts
