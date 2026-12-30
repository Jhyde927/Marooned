# Mod support
Each pixel in a mod's PNG map represents one dungeon tile. Place your map in `mods/`, add its name to `mods/order.txt`, and enable **Use Mods** in the main menu before starting a level.

Use an existing map as a template or create a square PNG at 16×16, 32×32, 48×48 or 64×64 pixels. Save it with a lowercase `.png` extension.

To test edits to the current map, save the PNG, open the console with `~`, type `restart` and press Enter. Restart the game to refresh the map list after adding or renaming maps.

## Common issues
If there's an issue with the map, it simply won't load. There are multiple issues that could occur when creating a map:

### Image is not PNG
All maps should be PNGs.

### Image could not load
There's a small chance that the image failed to load. This shouldn't normally happen. Maybe you don't have permission to load the file.

### Image is not the right size
All maps should be either 16x16, 32x32, 48x48 or 64x64 pixels in size. No other sizes are allowed.

### Image contains multiple or no players or no exits
Place exactly one green player pixel (`0, 255, 0`) and at least one orange next level door (`255, 128, 0`). A teal exit alone will fail validation.

### Map is missing elements
Probably a color mismatch. Colors must match perfectly. If the color is not recognized, it's defaulted to a floor and that could explain some missing elements. See full color map [here](#color-map).

## order.txt
List each map once in play order, one filename per line without the `.png` extension. Match capitalization exactly. Unlisted maps are appended in an unspecified order.
> mods/
```
mod1.png
mod2.png
order.txt
```

> order.txt
```
mod2
mod1
```

## Color Map
There are two palettes ([marooned.gpl](marooned.gpl) and [marooned.aseprite](marooned.aseprite)) ready for usage. Use the RGB values below for colors missing from your palette.

Use the exact RGB values with full opacity. Only exception is void, which should have 0 alpha. If the color is not in the map, then the tile will be floor by default.

- [Walls and Floors](#walls-and-floors)
- [Bridges and elevators](#bridges-and-elevators)
- [Player, doors and portals](#player-doors-and-portals)
- [Enemies and NPCs](#enemies-and-npcs)
- [Pickups and containers](#pickups-and-containers)
- [Lighting](#lighting)
- [Traps, switches and markers](#traps-switches-and-markers)
- [Props and ship pieces](#props-and-ship-pieces)
- [Bridge and elevator mapping guide](#bridge-and-elevator-mapping-guide)

## Walls and Floors

| Name | RGB | Hex | Notes |
| --- | --- | --- | --- |
| void | — | — | Transparent pixel (alpha 0) |
| wall | `0, 0, 0` | `#000000` | Black |
| floor | `255, 255, 255` | `#FFFFFF` | White. The dungeon generator fills the floor by default. |
| lava | `200, 0, 0` | `#C80000` |  |
| invisible wall | `255, 203, 164` | `#FFCBA4` | Peach |
| windowed wall | `83, 104, 120` | `#536878` | Payne’s gray |
| wooden wall | `78, 46, 26` | `#4E2E1A` | Dark brown |
| wooden wall half | `137, 77, 40` | `#894D28` | Medium brown |
| shop wall | `13, 1, 1` | `#0D0101` |  |
| wood floor | `196, 155, 96` | `#C49B60` | Tan |

## Bridges and elevators

| Name | RGB | Hex | Notes |
| --- | --- | --- | --- |
| bridge tile | `255, 180, 0` | `#FFB400` | Golden amber |
| bridge start | `255, 195, 65` | `#FFC341` | Honey amber. First tile to rise. |
| bridge anchor | `255, 120, 40` | `#FF7828` | Orange. Reads the bridge ID. |
| bridge ID (void) | `95, 40, 55` | `#5F2837` | Dark rose. Diagonal marker around the anchor. |
| bridge ID | `190, 80, 110` | `#BE506E` | Dusty rose. Diagonal marker around the switch. |
| elevated floor | `60, 160, 160` | `#3CA0A0` | Dark teal |
| elevated bridge | `0, 235, 210` | `#00EBD2` | Bright turquoise |
| elevator | `160, 255, 235` | `#A0FFEB` | Pale mint |

## Player, doors and portals

| Name | RGB | Hex | Notes |
| --- | --- | --- | --- |
| player | `0, 255, 0` | `#00FF00` | Green |
| doorway | `128, 0, 128` | `#800080` | Purple |
| door portal | `200, 0, 200` | `#C800C8` |  |
| exit | `0, 128, 128` | `#008080` | Teal |
| next level door | `255, 128, 0` | `#FF8000` | Orange |
| locked door | `0, 255, 255` | `#00FFFF` | Aqua |
| event locked | `0, 255, 128` | `#00FF80` | Spring green |
| monster door | `96, 0, 0` | `#600000` | Oxblood |
| secret door | `64, 0, 64` | `#400040` | Very dark purple |
| silver door | `0, 64, 64` | `#004040` | Dark cyan |
| skeleton door | `230, 225, 200` | `#E6E1C8` | Aged ivory |
| portal tile | `0, 180, 200` | `#00B4C8` | Deep cyan |
| portal ID | `220, 140, 40` | `#DC8C28` | Amber |

## Enemies and NPCs

| Name | RGB | Hex | Notes |
| --- | --- | --- | --- |
| skeleton | `255, 0, 0` | `#FF0000` | Red |
| pirate | `255, 0, 255` | `#FF00FF` | Magenta |
| spider | `64, 64, 64` | `#404040` | Dark gray |
| giant spider | `96, 96, 96` | `#606060` | Medium gray |
| ghost | `200, 200, 200` | `#C8C8C8` | Very light gray |
| spider egg | `128, 255, 0` | `#80FF00` | |
| wizard | `148, 0, 211` | `#9400D3` | Dark violet |
| bat | `75, 0, 130` | `#4B0082` | Deep purple |
| bloated bat | `110, 0, 110` | `#6E006E` | Bruised purple |
| hermit | `110, 74, 45` | `#6E4A2D` | Weathered oak |
| shop keeper | `93, 47, 117` | `#5D2F75` | Grave violet |
| zombie | `51, 130, 9` | `#338209` | Zombie green |
| tentacle | `100, 0, 100` | `#640064` | Purple |
| tentacle (right) | `125, 0, 125` | `#7D007D` | Purple |
| kraken | `142, 69, 133` | `#8E4585` | Plum |
| captain | `255, 100, 255` | `#FF64FF` | Light magenta |
| spawner | `255, 64, 128` | `#FF4080` | Bright orange-pink |
| ice wizard | `0, 211, 211` | `#00D3D3` | Wizard blue |
| arcane wizard | `200, 0, 243` | `#C800F3` |  |
| lightning wizard | `64, 160, 255` | `#40A0FF` | Electric blue |
| bug | `126, 255, 37` | `#7EFF25` | Electric lime |

## Pickups and containers

| Name | RGB | Hex | Notes |
| --- | --- | --- | --- |
| barrel | `0, 0, 255` | `#0000FF` | Blue |
| health potion | `255, 105, 180` | `#FF69B4` | Pink |
| gold key | `255, 200, 0` | `#FFC800` | Gold |
| chest | `0, 128, 255` | `#0080FF` | Sky blue |
| magic staff | `128, 0, 0` | `#800000` | Dark red |
| blunderbuss | `204, 204, 255` | `#CCCCFF` | Periwinkle |
| silver key | `180, 190, 205` | `#B4BECD` | Cool silver |
| mana potion | `0, 0, 128` | `#000080` | Dark blue |
| harpoon | `96, 128, 160` | `#6080A0` | Gunmetal blue |
| skeleton key | `192, 192, 192` | `#C0C0C0` | Steel |
| quad damage powerup | `50, 100, 255` | `#3264FF` | Light blue |
| haste powerup | `229, 229, 15` | `#E5E50F` | Yellowish |
| over-health powerup | `200, 17, 17` | `#C81111` | Reddish |
| double-shot powerup | `60, 80, 100` | `#3C5064` |  |

## Lighting

| Name | RGB | Hex | Notes |
| --- | --- | --- | --- |
| light | `255, 255, 0` | `#FFFF00` | Yellow |
| invisible light | `255, 255, 100` | `#FFFF64` | Light yellow |
| invisible void light | `255, 245, 120` | `#FFF578` | Pale yellow. Lights a void tile. |
| lava glow | `178, 34, 34` | `#B22222` | Firebrick |
| blue light | `100, 149, 237` | `#6495ED` | Cornflower blue |
| yellow light | `255, 216, 0` | `#FFD800` | Safety yellow |
| green light | `80, 200, 120` | `#50C878` | Emerald green |

## Traps, switches and markers

| Name | RGB | Hex | Notes |
| --- | --- | --- | --- |
| launcher trap | `255, 66, 52` | `#FF4234` | Vermilion |
| ice launcher trap | `173, 216, 230` | `#ADD8E6` | Ice blue |
| direction trap | `200, 200, 0` | `#C8C800` | Yellowish |
| timing trap 1 | `200, 50, 0` | `#C83200` |  |
| timing trap 2 | `200, 100, 0` | `#C86400` |  |
| timing trap 3 | `200, 150, 0` | `#C89600` |  |
| timing trap 4 | `200, 175, 0` | `#C8AF00` |  |
| invisible switch | `159, 226, 191` | `#9FE2BF` | Seafoam green |
| fire switch | `255, 99, 71` | `#FF6347` | Tomato |
| switch ID | `0, 102, 85` | `#006655` | Payne’s green |
| switch | `178, 190, 181` | `#B2BEB5` | Ash gray |
| crystal switch | `138, 43, 226` | `#8A2BE2` | Blue violet. Toggle with Chain Lightning. |
| grapple point | `70, 100, 130` | `#466482` | Steel blue |

## Props and ship pieces

| Name | RGB | Hex | Notes |
| --- | --- | --- | --- |
| spider web | `128, 128, 128` | `#808080` | Light gray |
| box | `139, 69, 19` | `#8B4513` | Saddle brown |
| ship mast | `49, 28, 15` | `#311C0F` | Very dark brown |
| raft mast | `49, 30, 20` | `#311E14` | Dark brown |
| raft sail | `225, 200, 180` | `#E1C8B4` |  |
| cannon | `80, 40, 20` | `#502814` | Cannon brown |
| cannonballs | `77, 77, 77` | `#4D4D4D` | Single cannonball |
| table | `127, 0, 0` | `#7F0000` | Red |
| bar top | `139, 90, 43` | `#8B5A2B` | Medium wood |



# Bridge and Elevator Mapping Guide

## 1. Bridges

Paint a continuous path of bridge tiles across the void. All horizontally
and vertically connected bridge tiles belong to the same bridge.

| Tile | RGB | Purpose |
|---|---|---|
| BridgeTile | `255, 180, 0` | Standard bridge tile |
| BridgeStart | `255, 195, 65` | First tile to rise |
| BridgeAnchor | `255, 120, 40` | Identifies the bridge |
| BridgeIDVoid | `95, 40, 55` | Bridge identification marker |

- Replace one bridge tile with `BridgeStart` to control the direction of
  extension. The bridge retracts in reverse order.
- Replace another tile with `BridgeAnchor` to assign a bridge ID.
- Both special tiles function as ordinary moving bridge tiles.

Bridges can have arbitrary shapes and widths.

## 2. Connecting Switches to Bridges

Bridge IDs are determined by the diagonal neighbors surrounding a
`BridgeAnchor` or switch pixel.

| | | |
|---|---|---|
| **2** | | **1** |
| | **Switch** | |
| **8** | | **4** |

Add the values of the marked corners together to determine the ID.

| Marked corners | Bridge ID |
|---|---:|
| Top right | 1 |
| Top left | 2 |
| Both top corners | 3 |
| Bottom right | 4 |
| Top right + bottom right | 5 |
| All four corners | 15 |

Use different marker colors depending on placement.

| Marker | RGB | Placement |
|---|---|---|
| BridgeIDVoid | `95, 40, 55` | Around the bridge anchor |
| BridgeID | `190, 80, 110` | Around the switch |

**Matching IDs connect switches to bridges.** Up to 15 distinct bridge
IDs are available per level.

For example, to connect bridge 3, paint both upper corners around its anchor with `BridgeIDVoid` and both upper corners around its switch with `BridgeID`.

## 3. Pressure Plates and Switches

| Tile | RGB | Behavior |
|---|---|---|
| Switch | `178, 190, 181` | Standard pressure plate |
| SwitchFire | `255, 99, 71` | Fireball activation marker |
| SwitchInvis | `159, 226, 191` | Invisible trigger marker |
| CrystalSwitch | `138, 43, 226` | Lightning-activated crystal |

- **Pressure plate:** Remains active while occupied by the player or a box.
- **Fireball switch:** Place a `SwitchFire` marker directly above, below,
  left, or right of a standard switch.
- **Invisible trigger:** Place a `SwitchInvis` marker directly beside a
  standard switch.
- **Crystal switch:** Place the Blue Violet pixel directly and assign a
  bridge ID using diagonal markers. Each lightning strike toggles the bridge.

## 4. Elevated Platforms and Bridges

| Tile | RGB | Purpose |
|---|---|---|
| ElevatedFloor | `60, 160, 160` | Permanent elevated floor |
| ElevatedBridge | `0, 235, 210` | Retractable elevated bridge |

Paint elevated floors like ordinary floor tiles.

Elevated bridges follow the same rules as normal bridges, including
`BridgeStart`, `BridgeAnchor`, and identification markers. At least one
connected `ElevatedBridge` pixel is required for the entire bridge to
inherit the elevated height.

## 5. Elevators

| Tile | RGB |
|---|---|
| Elevator | `160, 255, 235` |

Place an elevator pixel between a ground-level platform and an elevated
platform.

- Elevators automatically cycle between ground and elevated height by default.
- Place a `CrystalSwitch` without any bridge or door identification markers
  to enable manual elevator control.
- Shooting the crystal with lightning raises or lowers **all elevators in
  the level**, following a 1.5-second activation delay.

---

See bridgeTest level in mods folder for an example on usage. 

**Remember** to use diagonal corners for bridge IDs. A bridge ID takes priority over door markers. For door switches, count `switch ID` pixels directly above, below, left or right. One selects silver, two select skeleton and three or four select event doors. With no markers, a standard switch controls gold doors and a crystal controls all elevators.
