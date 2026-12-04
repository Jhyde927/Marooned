# Marooned dungeon PNG color legend

Use the exact RGB values with full opacity for color-coded pixels. For `Void`, erase the pixel to full transparency (alpha `0`). Hex values use `#RRGGBB`.

- [Terrain and architecture](#terrain-and-architecture)
- [Player start, doors and portals](#player-start-doors-and-portals)
- [Enemies and NPCs](#enemies-and-npcs)
- [Pickups and containers](#pickups-and-containers)
- [Lighting](#lighting)
- [Traps, switches and markers](#traps-switches-and-markers)
- [Props and ship pieces](#props-and-ship-pieces)

## Terrain and architecture

| Code | RGB | Hex | Notes |
| --- | --- | --- | --- |
| `Void` | — | — | Transparent pixel (alpha 0) |
| `Wall` | `0, 0, 0` | `#000000` | Black |
| `Floor` | `255, 255, 255` | `#FFFFFF` | White. The dungeon generator fills the floor by default. |
| `LavaTile` | `200, 0, 0` | `#C80000` |  |
| `InvisibleWall` | `255, 203, 164` | `#FFCBA4` | Peach |
| `WindowedWall` | `83, 104, 120` | `#536878` | Payne’s gray |
| `woodWall` | `78, 46, 26` | `#4E2E1A` | Dark brown |
| `woodWallHalf` | `137, 77, 40` | `#894D28` | Medium brown |
| `shopWall` | `13, 1, 1` | `#0D0101` |  |
| `woodFloor` | `196, 155, 96` | `#C49B60` | Tan |

## Player start, doors and portals

| Code | RGB | Hex | Notes |
| --- | --- | --- | --- |
| `PlayerStart` | `0, 255, 0` | `#00FF00` | Green |
| `Doorway` | `128, 0, 128` | `#800080` | Purple |
| `DoorPortal` | `200, 0, 200` | `#C800C8` |  |
| `ExitTeal` | `0, 128, 128` | `#008080` | Teal |
| `NextLevelOrange` | `255, 128, 0` | `#FF8000` | Orange |
| `LockedDoorAqua` | `0, 255, 255` | `#00FFFF` | Aqua |
| `EventLocked` | `0, 255, 128` | `#00FF80` | Spring green |
| `MonsterDoor` | `96, 0, 0` | `#600000` | Oxblood |
| `SecretDoor` | `64, 0, 64` | `#400040` | Very dark purple |
| `SilverDoor` | `0, 64, 64` | `#004040` | Dark cyan |
| `SkeletonDoor` | `230, 225, 200` | `#E6E1C8` | Aged ivory |
| `PortalTile` | `0, 180, 200` | `#00B4C8` | Deep cyan |
| `PortalID` | `220, 140, 40` | `#DC8C28` | Amber |

## Enemies and NPCs

| Code | RGB | Hex | Notes |
| --- | --- | --- | --- |
| `Skeleton` | `255, 0, 0` | `#FF0000` | Red |
| `PirateMagenta` | `255, 0, 255` | `#FF00FF` | Magenta |
| `SpiderDarkGray` | `64, 64, 64` | `#404040` | Dark gray |
| `GiantSpider` | `96, 96, 96` | `#606060` | Medium gray |
| `GhostVeryLightGray` | `200, 200, 200` | `#C8C8C8` | Very light gray |
| `SlimeGreen` | `128, 255, 0` | `#80FF00` | Spider egg |
| `Wizard` | `148, 0, 211` | `#9400D3` | Dark violet |
| `Bat` | `75, 0, 130` | `#4B0082` | Deep purple |
| `bloatBat` | `110, 0, 110` | `#6E006E` | Bruised purple |
| `Hermit` | `110, 74, 45` | `#6E4A2D` | Weathered oak |
| `ShopKeeper` | `93, 47, 117` | `#5D2F75` | Grave violet |
| `Zombie` | `51, 130, 9` | `#338209` | Zombie green |
| `tentacle` | `100, 0, 100` | `#640064` | Purple |
| `tentacleRight` | `125, 0, 125` | `#7D007D` | Purple |
| `kraken` | `142, 69, 133` | `#8E4585` | Plum |
| `captain` | `255, 100, 255` | `#FF64FF` | Light magenta |
| `spawner` | `255, 64, 128` | `#FF4080` | Bright orange-pink |
| `iceWizard` | `0, 211, 211` | `#00D3D3` | Wizard blue |
| `arcaneWizard` | `200, 0, 243` | `#C800F3` |  |
| `lightningWizard` | `64, 160, 255` | `#40A0FF` | Electric blue |
| `bug` | `126, 255, 37` | `#7EFF25` | Electric lime |

## Pickups and containers

| Code | RGB | Hex | Notes |
| --- | --- | --- | --- |
| `Barrel` | `0, 0, 255` | `#0000FF` | Blue |
| `HealthPotPink` | `255, 105, 180` | `#FF69B4` | Pink |
| `KeyGold` | `255, 200, 0` | `#FFC800` | Gold |
| `ChestSkyBlue` | `0, 128, 255` | `#0080FF` | Sky blue |
| `MagicStaffDarkRed` | `128, 0, 0` | `#800000` | Dark red |
| `Blunderbuss` | `204, 204, 255` | `#CCCCFF` | Periwinkle |
| `SilverKey` | `180, 190, 205` | `#B4BECD` | Cool silver |
| `ManaPotion` | `0, 0, 128` | `#000080` | Dark blue |
| `Harpoon` | `96, 128, 160` | `#6080A0` | Gunmetal blue |
| `SkeletonKey` | `192, 192, 192` | `#C0C0C0` | Steel |
| `quadDamage` | `50, 100, 255` | `#3264FF` | Light blue |
| `haste` | `229, 229, 15` | `#E5E50F` | Yellowish |
| `overHealth` | `200, 17, 17` | `#C81111` | Reddish |
| `doubleShot` | `60, 80, 100` | `#3C5064` |  |

## Lighting

| Code | RGB | Hex | Notes |
| --- | --- | --- | --- |
| `Light` | `255, 255, 0` | `#FFFF00` | Yellow |
| `InvisibleLight` | `255, 255, 100` | `#FFFF64` | Light yellow |
| `LavaGlow` | `178, 34, 34` | `#B22222` | Firebrick |
| `BlueLight` | `100, 149, 237` | `#6495ED` | Cornflower blue |
| `YellowLight` | `255, 216, 0` | `#FFD800` | Safety yellow |
| `GreenLight` | `80, 200, 120` | `#50C878` | Emerald green |

## Traps, switches and markers

| Code | RGB | Hex | Notes |
| --- | --- | --- | --- |
| `LauncherTrapVermillion` | `255, 66, 52` | `#FF4234` | Vermilion |
| `IceLauncher` | `173, 216, 230` | `#ADD8E6` | Ice blue |
| `DirectionYellowish` | `200, 200, 0` | `#C8C800` | Yellowish |
| `TimingMediumYellow1` | `200, 50, 0` | `#C83200` |  |
| `TimingMediumYellow2` | `200, 100, 0` | `#C86400` |  |
| `TimingMediumYellow3` | `200, 150, 0` | `#C89600` |  |
| `TimingMediumYellow4` | `200, 175, 0` | `#C8AF00` |  |
| `SwitchInvis` | `159, 226, 191` | `#9FE2BF` | Seafoam green |
| `SwitchFire` | `255, 99, 71` | `#FF6347` | Tomato |
| `switchID` | `0, 102, 85` | `#006655` | Payne’s green |
| `Switch` | `178, 190, 181` | `#B2BEB5` | Ash gray |
| `GrapplePoint` | `70, 100, 130` | `#466482` | Steel blue |

## Props and ship pieces

| Code | RGB | Hex | Notes |
| --- | --- | --- | --- |
| `SpiderWebLightGray` | `128, 128, 128` | `#808080` | Light gray |
| `Box` | `139, 69, 19` | `#8B4513` | Saddle brown |
| `shipMast` | `49, 28, 15` | `#311C0F` | Very dark brown |
| `raftMast` | `49, 30, 20` | `#311E14` | Dark brown |
| `raftSail` | `225, 200, 180` | `#E1C8B4` |  |
| `cannon` | `80, 40, 20` | `#502814` | Cannon brown |
| `cannonBalls` | `77, 77, 77` | `#4D4D4D` | Single cannonball |
| `tableSet` | `127, 0, 0` | `#7F0000` | Red |
| `barTop` | `139, 90, 43` | `#8B5A2B` | Medium wood |
