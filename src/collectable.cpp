#include "collectable.h"
#include "raymath.h"
#include <iostream>
#include "player.h"


Collectable::Collectable(
    CollectableType type,
    Vector3 position,
    Texture2D icon,
    float scale
)
    : type(type),
      visualType(CollectableVisualType::Billboard),
      position(position),
      icon(icon),
      scale(scale)
{
    baseY = position.y;
    RebuildBoxes();
}

Collectable::Collectable(
    CollectableType type,
    Vector3 position,
    Model model,
    float modelScale,
    float modelRotation
)
    : type(type),
      visualType(CollectableVisualType::Model),
      position(position),
      model(model),
      modelScale(modelScale),
      modelRotation(modelRotation)
{
    baseY = position.y;
    RebuildBoxes();
}


inline static BoundingBox MakeBoxCentered(Vector3 p, Vector3 half)
{
    return BoundingBox{
        { p.x - half.x, p.y - half.y, p.z - half.z },
        { p.x + half.x, p.y + half.y, p.z + half.z }
    };
}

void Collectable::RebuildBoxes()
{
    // Harpoon hit box: small target, tweak as needed
    Vector3 halfHit = { 50.0f, 50.0f, 50.0f };

    // If collider is currently used as a physical box, keep it too
    // Otherwise you can make it the same as hitBox.
    Vector3 halfCol = { 60.0f, 60.0f, 60.0f };

    hitBox   = MakeBoxCentered(position, halfHit);
    collider = MakeBoxCentered(position, halfCol);
}

void Collectable::StartDrop(const Vector3& landingPos)
{
    dropStart = position;
    dropTarget = landingPos;

    baseY = landingPos.y;
    spawnHeight = 0.0f;
    spawnVelocityY = 400.0f;

    dropTimer = 0.0f;
    dropDuration = (2.0f * spawnVelocityY) / 600.0f;

    hasBounced = false;
    isSpawning = true;
    bobTimer = 0.0f;
}


void Collectable::Update(float dt, const Vector3& playerPos) {
    bobTimer += dt;
    collectTimer += dt;

    if (isSpawning)
    {
        spawnVelocityY -= 600.0f * dt;
        spawnHeight += spawnVelocityY * dt;

        if (!hasBounced)
        {
            dropTimer += dt;

            float t = Clamp(dropTimer / dropDuration, 0.0f, 1.0f);

            position.x = dropStart.x +
                        (dropTarget.x - dropStart.x) * t;

            position.z = dropStart.z +
                        (dropTarget.z - dropStart.z) * t;
        }

        if (spawnHeight <= 0.0f)
        {
            spawnHeight = 0.0f;

            if (!hasBounced)
            {
                position.x = dropTarget.x;
                position.z = dropTarget.z;

                spawnVelocityY = -spawnVelocityY * 0.4f;
                hasBounced = true;
            }
            else
            {
                spawnVelocityY = 0.0f;
                isSpawning = false;
                bobTimer = 0.0f;
            }
        }

        position.y = baseY + spawnHeight;
    }
    else
    {
        float bobAmount = sinf(bobTimer) * 10.0f;
        position.y = baseY + bobAmount;
    }

    if (isHarpooned)
    {
        Vector3 toPlayer = Vector3Subtract(playerPos, position);
        float dist = Vector3Length(toPlayer);

        if (dist > stopDist)
        {
            Vector3 dir = Vector3Scale(toPlayer, 1.0f / dist);
            float step = pullSpeed * dt;
            if (step > dist - stopDist) step = dist - stopDist;

            position = Vector3Add(position, Vector3Scale(dir, step));
        }
        // If dist <= stopDist, we just leave it there and pickup logic grabs it
    }

    RebuildBoxes();


}



bool Collectable::CheckPickup(const Vector3& playerPos, float pickupRadius) const {

    if (type == CollectableType::Gold){
        return (Vector3Distance(playerPos, position) < pickupRadius && collectTimer > collectCooldown);
    }else{
        return Vector3Distance(playerPos, position) < pickupRadius;
    }


}
