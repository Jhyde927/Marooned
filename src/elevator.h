#pragma once

#include "raylib.h"
#include <vector>
#include "dungeonInstancing.h"

struct Elevator
{
    Vector3 position{};

    int tileX = 0;
    int tileY = 0;
    int instanceIndex = -1;

    float bottomY = 0.0f;
    float topY = 0.0f;

    float speed = 800.0f;
    float waitTimer = 0.0f;

    bool ascending = true;
};

inline std::vector<Elevator> elevators;

inline void UpdateElevators(float deltaTime)
{
    for (Elevator& elevator : elevators)
    {
        if (elevator.waitTimer > 0.0f)
        {
            elevator.waitTimer -= deltaTime;
            continue;
        }

        // Remember previous elevator height
        float previousY = elevator.position.y;

        // Check whether the player was standing on this elevator
        float feetY = player.position.y - player.height * 0.5f;

        bool riding =
            player.grounded &&
            player.velocity.y <= 0.1f &&
            fabsf(feetY - previousY) < 5.0f &&
            fabsf(player.position.x - elevator.position.x) < tileSize * 0.5f &&
            fabsf(player.position.z - elevator.position.z) < tileSize * 0.5f;

        float targetY = elevator.ascending
            ? elevator.topY
            : elevator.bottomY;

        float movement = elevator.speed * deltaTime;

        if (elevator.ascending)
        {
            elevator.position.y += movement;

            if (elevator.position.y >= targetY)
            {
                elevator.position.y = targetY;
                elevator.ascending = false;
                elevator.waitTimer = 2.0f;
            }
        }
        else
        {
            elevator.position.y -= movement;

            if (elevator.position.y <= targetY)
            {
                elevator.position.y = targetY;
                elevator.ascending = true;
                elevator.waitTimer = 2.0f;
            }
        }

        // Carry the player with the elevator
        float deltaY = elevator.position.y - previousY;

        if (riding)
        {
            player.position.y += deltaY;
        }

        // Update floor instance
        DungeonInstanceSource& src =
            gDungeonInstanceSources[elevator.instanceIndex];

        src.position = elevator.position;
        src.transform = MakeFloorTransform(elevator.position);
    }
}