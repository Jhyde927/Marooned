#pragma once

#include "raylib.h"     // Color, Vector3, BoundingBox
#include <cstdint>
#include <vector>
#include "player.h"
#include "box.h"



enum class LockType {None, Gold, Silver, Skeleton, Event};

enum class TriggerMode { OnEnter, WhileHeld };

//floor switch
enum Activator : uint32_t {
    Act_Player = 1 << 0,
    Act_Box    = 1 << 1,
    Act_Fireball  = 1 << 2,
    Act_Lightning = 1 << 3
};

enum class SwitchKind {
    FloorPlate,      // visible pressure pad, overlap/held
    InvisibleTrigger,// invisible overlap trigger (your old switches)
    FireballTarget,   // hit by fireball (impact), maybe wall-mounted rune
    CrystalSwitch     //hit by chainLightning, activate for a short period. 
};


struct SwitchTile {
    Vector3 position;
    BoundingBox box;

    LockType lockType = LockType::None;

    TriggerMode mode = TriggerMode::OnEnter;
    uint32_t activators = Act_Box | Act_Player; // default behavior matches your current invisible switch

    SwitchKind kind = SwitchKind::FloorPlate;

    bool triggered = false;      // for OnEnter
    bool isPressed = false;      // for WhileHeld

    float delay = 0.0f;

    int bridgeIndex = -1;
    int bridgeID = 0;

    //lightning switch
    float chargeTimer = 0.0f;
    float chargeDuration = 10.0f;
    bool controlsElevators = false;
};

extern std::vector<SwitchTile> switches;

BoundingBox MakeSwitchBox(const Vector3& pos, SwitchKind kind, float tileSize);
bool IsSwitchPressed(const SwitchTile& st, const Player& player, const std::vector<Box>& boxes);
void DeactivateSwitch(const SwitchTile& st);
void ActivateSwitch(const SwitchTile& st);
void GenerateSwitches(float baseY);

int GetBridgeID(const Color* pixels, int width, int height, int x, int y, Color markerColor);

bool HasOrthogonalNeighborWithColor(
    const Color* pixels,
    int w, int h,
    int x, int y,
    Color target);