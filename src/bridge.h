#pragma once

#include "raylib.h"
#include <vector>

std::vector<Vector2> FindConnectedBridgeTiles(
    int startX,
    int startY,
    const Color* pixels,
    int width,
    int height,
    Color bridgeColor,
    Color bridgeStartColor,
    Color elevatedBridgeColor,
    Color bridgeAnchorColor,
    std::vector<bool>& visited
);

struct BridgeTile
{
    Vector3 position;
    int tileX;
    int tileY;
    float delay = 0.0f;
    bool active = false;
    size_t instanceIndex = 0;
    float targetY = 0.0f;
};

struct Bridge
{
    std::vector<BridgeTile> tiles;

    bool activated = false;
    float timer = 0.0f;

    bool reverse = false;
    float tileDelay = 0.2f;

    int id = 0;

};

extern std::vector<Bridge> bridges;

void SetBridgeActivated(Bridge& bridge, bool activated);

void UpdateBridges(float dt);
void GenerateBridges();