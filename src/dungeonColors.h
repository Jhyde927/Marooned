#pragma once
#include "raylib.h"
#include <string_view>
#include <optional>
#include "raymath.h"

namespace dungeonColors {

// All PNG-encoded legend entries.
// Note: FLOOR may not actually appear in the PNG (world is filled with floor),
// but we keep it here for completeness / clarity.
enum class Code {
    Void,               // Transparent
    Wall,               // Black (0,0,0)
    Floor,              // White (255,255,255) - informational
    LavaTile,           //(200, 0, 0)
    PlayerStart,        // Green (0,255,0)
    Barrel,             // Blue (0,0,255)
    Skeleton,           // Red (255,0,0)
    Light,              // Yellow (255,255,0)
    Doorway,            // Purple (128,0,128)
    DoorPortal,         // (200, 0, 200)  
    ExitTeal,           // Teal (0,128,128)
    NextLevelOrange,    // Orange (255,128,0)
    LockedDoorAqua,     // Aqua (0,255,255)
    PirateMagenta,      // Magenta (255,0,255)
    HealthPotPink,      // Pink (255,105,180)
    KeyGold,            // Gold (255,200,0)
    ChestSkyBlue,       // Sky Blue (0,128,255)
    SpiderDarkGray,     // Dark Gray (64,64,64)
    SpiderWebLightGray, // Light Gray (128,128,128)
    GiantSpider,        // Medium Gray (96, 96, 96)
    MagicStaffDarkRed,  // Dark Red (128,0,0)
    GhostVeryLightGray, // Very light grey (200,200,200)
    LauncherTrapVermillion, // Vermillion (255,66,52)
    IceLauncher,             // ice blue (173, 216, 230)
    DirectionYellowish,     // Yellowish (200,200,0)
    TimingMediumYellow4,    // (200, 175, 0)
    TimingMediumYellow1,    // (200,50,0)
    TimingMediumYellow2,    // (200,100,0)
    TimingMediumYellow3,     // (200,150,0)
    EventLocked,            // (0, 255, 128) spring green
    MonsterDoor,            //(96, 0, 0) Oxblood
    SlimeGreen,             // (128, 255, 0) //spider egg
    Blunderbuss,             // (204, 204, 255) Periwinkle
    SecretDoor,              // (64, 0, 64) very dark purple
    SilverDoor,             // (0, 64, 64) dark cyan
    SilverKey,               // (180, 190, 205) Cool Silver
    ManaPotion,               // (0, 0, 128) dark blue
    Harpoon,                  // (96, 128, 160) //gun metal blue
    GrapplePoint,             //  { 70, 100, 130 } steel blue
    InvisibleWall,            // (255, 203, 164) Peach
    WindowedWall,             // (83, 104, 120) Payne's Gray
    InvisibleLight,           // (255, 255, 100) lighter yellow
    LavaGlow,                 // (178, 34, 34) fire brick
    BlueLight,                // (100, 149, 237) cornflower blue
    YellowLight,              // ( 255, 216, 0) safety yellow
    GreenLight,               // (80, 200, 120) emerald green
    InvisibleVoidLight,       // (255, 245, 120) Pale Yellow
    Wizard,                   // (148, 0, 211) DarkViolet
    SkeletonKey,              // (192, 192, 192) Steel
    SkeletonDoor,             // (230, 225, 200) Aged Ivory
    Bat,                      // (75, 0, 130) Deep Purple
    bloatBat,                 // (110, 0, 110) Bruised Purple
    Hermit,                   // (110, 74, 45) Weathered Oak
    ShopKeeper,               // ((93, 47, 117) Grave violet
    SwitchInvis,               // (159, 226, 191) seafoam green
    SwitchFire,               // (255, 99, 71) tomato
    switchID,                // (0, 102, 85) Payne's Green
    Switch,                   // (178, 190, 181) Ash Gray
    PortalTile,                // (0, 180, 200) Deep Cyan
    PortalID,                  // (220, 140, 40) amber
    Box,                      // (139, 69, 19) Saddle Brown
    woodWall,                 // (78, 46, 26) Dark Brown
    woodWallHalf,             //(137, 77, 40)  Medium Brown
    shopWall,                 //(13, 1 ,1) shop wall
    woodFloor,                // (196, 155, 96) Tan
    shipMast,                 //(49,28,15) very dark brown. 
    Zombie,                   //(51, 130, 9) zombie green
    raftMast,                 // (49, 30, 20) dark brown 
    raftSail,                 // (225, 200, 180)
    quadDamage,               // (50, 100, 255) light blue
    haste,                    // (229, 229, 15) yellowish. 
    overHealth,               // (200, 17, 17) redish
    tentacle,                 // (100, 0, 100) purplish
    tentacleRight,            // (125, 0, 125) purplishish
    kraken,                   // (142, 69, 133) Plum
    cannon,                   // (80, 40, 20) //cannon brown
    cannonBalls,               // (77,77,77) // gray, single cannon ball. 
    captain,                  // (255, 100, 255) light magenta
    spawner,                  // (255, 64, 128) bright orange pink
    tableSet,                 // (127, 0, 0) //red 127
    iceWizard,                // (0, 211, 211) wizard blue
    arcaneWizard,             // (200, 0, 243)
    lightningWizard,          // (64, 160, 255) electric blue
    doubleShot,               // (60,80,100) 
    barTop,                   // (139, 90, 43) medium wood
    bug,                      // (126, 255, 37) electric lime
    BridgeTile,               // (255, 180, 0) Golden amber 
    BridgeID,                 // (190, 80, 110) Dusty Rose
    BridgeStart,              // (255, 195, 65) Honey Amber
    CrystalSwitch,            // (138, 43, 226) Blue Violet

    ElevatedFloor,            // (60, 160, 160) Dark Teal
    ElevatedBridge,           // (0, 235, 210) Bright turquoise
    Elevator,                 // ((160, 255, 235) Pale mint

    BridgeAnchor,   // (255, 120, 40) Orange
    BridgeIDVoid,   // (95, 40, 55) Dark Rose
};

// Exact RGB constructors (raylib Color channels are unsigned char)
constexpr Color Make(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255) {
    return Color{r, g, b, a};
}

// Exact color for each Code (constexpr friendly)
constexpr Color ColorOf(Code c) {
    switch (c) {
        case Code::Void:                   return Make(0, 0, 0, 0);          // transparent
        case Code::Wall:                   return Make(0, 0, 0);
        case Code::Floor:                  return Make(255, 255, 255);
        case Code::PlayerStart:            return Make(0, 255, 0);
        case Code::Barrel:                 return Make(0, 0, 255);
        case Code::Skeleton:               return Make(255, 0, 0);
        case Code::Light:                  return Make(255, 255, 0);
        case Code::InvisibleLight:         return Make(255, 255, 100);
        case Code::BlueLight:              return Make(100, 149, 237);
        case Code::YellowLight:            return Make(255, 216, 0);
        case Code::GreenLight:             return Make(80, 200, 120);
        case Code::InvisibleVoidLight:     return Make(255, 245, 120);
        case Code::Doorway:                return Make(128, 0, 128);
        case Code::DoorPortal:             return Make(200, 0, 200);
        case Code::ExitTeal:               return Make(0, 128, 128);
        case Code::NextLevelOrange:        return Make(255, 128, 0);
        case Code::LockedDoorAqua:         return Make(0, 255, 255);
        case Code::PirateMagenta:          return Make(255, 0, 255);
        case Code::HealthPotPink:          return Make(255, 105, 180);
        case Code::KeyGold:                return Make(255, 200, 0);
        case Code::ChestSkyBlue:           return Make(0, 128, 255);
        case Code::SpiderDarkGray:         return Make(64, 64, 64);
        case Code::GiantSpider:            return Make(96, 96, 96);
        case Code::SpiderWebLightGray:     return Make(128, 128, 128);
        case Code::MagicStaffDarkRed:      return Make(128, 0, 0);
        case Code::GhostVeryLightGray:     return Make(200, 200, 200);
        case Code::LauncherTrapVermillion: return Make(255, 66, 52);
        case Code::DirectionYellowish:     return Make(200, 200, 0);
   
        case Code::TimingMediumYellow1:    return Make(200, 50, 0);
        case Code::TimingMediumYellow2:    return Make(200, 100, 0);
        case Code::TimingMediumYellow3:    return Make(200, 150, 0);
        case Code::TimingMediumYellow4:    return Make(200, 175, 0);
        case Code::EventLocked:            return Make(0, 255, 128);
        case Code::SlimeGreen:             return Make(128, 255, 0); //spider egg
        case Code::Blunderbuss:            return Make(204, 204, 255);
        case Code::SecretDoor:             return Make(64, 0, 64); //secret wall
        case Code::SilverDoor:             return Make(0, 64, 64);
        case Code::SilverKey:              return Make(180, 190, 205);
        case Code::ManaPotion:             return Make(0, 0, 128);
        case Code::Harpoon:                return Make(96, 128, 160);
        case Code::LavaTile:               return Make(200, 0, 0);
        case Code::GrapplePoint:           return Make(70, 100, 130);
        case Code::InvisibleWall:          return Make(255, 203, 164); //not secret wall, invisible blocker. 
        case Code::WindowedWall:           return Make(83, 104, 120);
        case Code::IceLauncher:            return Make(173, 216, 230);
        case Code::LavaGlow:               return Make(178, 34, 34);
        case Code::Wizard:                 return Make(148, 0, 211);
        case Code::MonsterDoor:            return Make(96, 0, 0);
        case Code::SkeletonKey:            return Make(192, 192, 192);
        case Code::SkeletonDoor:           return Make(230, 225, 200);
        case Code::Bat:                    return Make(75, 0, 130);
        case Code::bloatBat:               return Make(110, 0, 110);
        case Code::SwitchInvis:            return Make(159, 226, 191);
        case Code::SwitchFire:             return Make(255, 99, 71);
        case Code::switchID:               return Make(0, 102, 85);
        case Code::Switch:                 return Make(178, 190, 181);
        case Code::Hermit:                 return Make(110, 74, 45);
        case Code::PortalTile:             return Make(0, 180, 200);
        case Code::PortalID:               return Make(220, 140, 40);
        case Code::Box:                    return Make(139, 69, 19);
        case Code::woodWall:               return Make(78, 46, 26);
        case Code::woodFloor:              return Make(196, 155, 96);
        case Code::shipMast:               return Make(49,28,15);
        case Code::woodWallHalf:           return Make(137, 77, 40);
        case Code::Zombie:                 return Make(51, 130, 9);
        case Code::raftMast:               return Make(49, 30, 20);
        case Code::raftSail:               return Make(225, 200, 180);
        case Code::quadDamage:             return Make(50, 100, 255);
        case Code::haste:                  return Make(229, 229, 15);
        case Code::overHealth:             return Make(200, 17, 17);
        case Code::tentacle:               return Make(100, 0, 100);
        case Code::tentacleRight:          return Make(125, 0, 125);
        case Code::kraken:                 return Make(142, 69, 133);
        case Code::cannon:                 return Make(80, 40, 20);
        case Code::cannonBalls:            return Make(77,77,77);
        case Code::captain:                return Make(255, 100, 255); 
        case Code::spawner:                return Make(255, 64, 128);
        case Code::tableSet:               return Make(127, 0 , 0);
        case Code::iceWizard:              return Make(0, 211, 211);
        case Code::arcaneWizard:           return Make(200, 0, 243);
        case Code::lightningWizard:        return Make(64, 160, 255);
        case Code::doubleShot:             return Make(60, 80, 100);
        case Code::shopWall:               return Make(13, 1, 1);
        case Code::ShopKeeper:             return Make(93, 47, 117);
        case Code::barTop:                 return Make(139, 90, 43);
        case Code::bug:                    return Make(126, 255, 37);

        case Code::BridgeTile:             return Make(255, 180, 0); //dynamic floor tiles
        case Code::BridgeID:               return Make(190, 80, 110);
        case Code::BridgeStart:            return Make(255, 195, 65);
        case Code::BridgeAnchor:           return Make(255, 120, 40);
        case Code::BridgeIDVoid:           return Make(95, 40, 55);
        case Code::CrystalSwitch:          return Make(138, 43, 226);
        case Code::ElevatedFloor:          return Make(60, 160, 160);
        case Code::ElevatedBridge:         return Make(0, 235, 210);
        case Code::Elevator:               return Make(160, 255, 235);






    }
    // Fallback (should not happen)
    return Make(255, 255, 255);
}

// Exact-equality checker (PNG legend uses exact RGB; alpha often 255 or 0)
inline bool Equals(const Color& a, const Color& b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
// Sometimes you may want to ignore alpha in comparisons:
inline bool EqualsRGB(const Color& a, const Color& b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

// Optional: small tolerance matcher (if you ever resave with compression/filters)
inline bool NearRGB(const Color& a, const Color& b, int tol = 0) {
    auto ad = [](unsigned char x, unsigned char y) { return (int)x - (int)y; };
    return std::abs(ad(a.r,b.r)) <= tol &&
           std::abs(ad(a.g,b.g)) <= tol &&
           std::abs(ad(a.b,b.b)) <= tol;
}

// Lightweight predicates for your most-frequent checks
inline bool IsWallColor(Color c) 
{
    // existing checks...
    if (EqualsRGB(c, ColorOf(Code::Wall))) return true;
    // etc...
    if (EqualsRGB(c, ColorOf(Code::woodWall))) return true;

    if (EqualsRGB(c, ColorOf(Code::woodWallHalf))) return true;
    // NEW:
    if (EqualsRGB(c, ColorOf(Code::SecretDoor))) return true;

    if (EqualsRGB(c, ColorOf(Code::shopWall))) return true;

    return false;
}
inline bool IsSecretDoorColor(Color c) {
    return EqualsRGB(c, ColorOf(Code::SecretDoor)); // e.g. (64, 0, 64)
}
inline bool IsBarrelColor(const Color& c)                 { return EqualsRGB(c, ColorOf(Code::Barrel)); }
inline bool IsDoorwayColor(const Color& c)                { return EqualsRGB(c, ColorOf(Code::Doorway)); }
inline bool IsExitTeal(const Color& c)                    { return EqualsRGB(c, ColorOf(Code::ExitTeal)); }
inline bool IsNextLevelOrange(const Color& c)             { return EqualsRGB(c, ColorOf(Code::NextLevelOrange)); }
inline bool IsLockedDoorAqua(const Color& c)              { return EqualsRGB(c, ColorOf(Code::LockedDoorAqua)); }
inline bool IsKeyGold(const Color& c)                     { return EqualsRGB(c, ColorOf(Code::KeyGold)); }
inline bool IsHealthPotPink(const Color& c)               { return EqualsRGB(c, ColorOf(Code::HealthPotPink)); }
inline bool IsLauncherTrapVermillion(const Color& c)      { return EqualsRGB(c, ColorOf(Code::LauncherTrapVermillion)); }
void foo();
// Name-based lookups (case-insensitive, spaces/underscores/hyphens tolerated)
std::optional<Code> CodeFromName(std::string_view name);
std::optional<Color> ColorFromName(std::string_view name);

} // namespace dungeon
