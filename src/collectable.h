#pragma once
#include "raylib.h"
#include "inventory.h"

enum class CollectableVisualType {
    Billboard,
    Model
};

enum class CollectableType {
    HealthPotion,
    GoldKey,
    SilverKey,
    SkeletonKey,
    Gold,
    ManaPotion,
    Harpoon,
    raftMast,
    raftSail,
    raftBody,

};

class Collectable {
public:
    CollectableType type;
    CollectableVisualType visualType = CollectableVisualType::Billboard;
    Vector3 position;
    BoundingBox collider;
    BoundingBox hitBox;     // NEW: bullet collision (harpoon hit test)
    float testing;
    Texture2D icon = {};
    Model model = {};
    float scale;

    float modelScale = 1.0f;    // model size
    float modelRotation = 0.0f;
    int value;
    float bobTimer = 0.0f;
    float baseY = 160.0f;

    //drop animation
    float spawnHeight = 0.0f;
    float spawnVelocityY = 0.0f;
    bool isSpawning = false;

    Vector3 dropStart = {};
    Vector3 dropTarget = {};

    float dropTimer = 0.0f;
    float dropDuration = 0.0f;

    bool hasBounced = false;

        // Harpoon pull the collectable
    bool  isHarpooned = false;
    float pullSpeed   = 3000.0f;   // tune this
    float stopDist    = 80.0f;     // when close enough, let pickup happen
    unsigned int   lastHarpoonBulletId = -1;
    bool fallingIntoVoid = false;

    float collectCooldown = 0.5f;
    float collectTimer = 0.0f;

    // Billboard collectable
    Collectable(
        CollectableType type,
        Vector3 position,
        Texture2D icon,
        float scale = 100.0f
    );

    // Model collectable
    Collectable(
        CollectableType type,
        Vector3 position,
        Model model,
        float modelScale,
        float modelRotation = 0.0f
    );

    void RebuildBoxes();
    void Update(float dt, const Vector3& playerPos);
    bool CheckPickup(const Vector3& playerPos, float pickupRadius) const;
    void StartDrop(const Vector3& landingPos);
};

