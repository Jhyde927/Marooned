#pragma once

#include "raylib.h"
#include <vector>
#include "dungeonInstancing.h"
#include "world.h"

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

inline bool elevatorsRaised = false;
inline bool elevatorsControlledBySwitch = false;
inline float elevatorActivationTimer = 0.0f;
constexpr float elevatorActivationDelay = 1.5f;

inline void ToggleElevators()
{
    elevatorsRaised = !elevatorsRaised;
}

inline void UpdateElevators(float deltaTime)
{

    if (elevatorsControlledBySwitch &&
        elevatorActivationTimer > 0.0f)
    {
        elevatorActivationTimer -= deltaTime;
        return;
    }

    for (Elevator& elevator : elevators)
    {
        // Only automatic elevators use wait timers
        if (!elevatorsControlledBySwitch && elevator.waitTimer > 0.0f)
        {
            elevator.waitTimer -= deltaTime;
            continue;
        }

        // Determine movement direction
        bool goingUp = elevatorsControlledBySwitch
            ? elevatorsRaised
            : elevator.ascending;

        float targetY = goingUp
            ? elevator.topY
            : elevator.bottomY;

        // Switch-controlled elevators remain at their destination
        if (elevatorsControlledBySwitch &&
            elevator.position.y == targetY)
            continue;

        float previousY = elevator.position.y;

        // Check whether the player was standing on this elevator
        float feetY = player.position.y - player.height * 0.5f;

        bool riding =
            player.grounded &&
            player.velocity.y <= 0.1f &&
            fabsf(feetY - previousY) < 5.0f &&
            fabsf(player.position.x - elevator.position.x) < tileSize * 0.5f &&
            fabsf(player.position.z - elevator.position.z) < tileSize * 0.5f;

        float movement = elevator.speed * deltaTime;

        if (goingUp)
        {
            elevator.position.y += movement;

            if (elevator.position.y >= targetY)
            {
                elevator.position.y = targetY;

                if (!elevatorsControlledBySwitch)
                {
                    elevator.ascending = false;
                    elevator.waitTimer = 2.0f;
                }
            }
        }
        else
        {
            elevator.position.y -= movement;

            if (elevator.position.y <= targetY)
            {
                elevator.position.y = targetY;

                if (!elevatorsControlledBySwitch)
                {
                    elevator.ascending = true;
                    elevator.waitTimer = 2.0f;
                }
            }
        }

        // Carry the player with the elevator
        float deltaY = elevator.position.y - previousY;

        if (riding)
        {
            player.position.y += deltaY;
        }

        // Carry grounded boxes with the elevator
        for (Box& box : boxes)
        {
            if (box.state != BoxState::OnGround)
                continue;

            bool onElevator =
                fabsf(box.position.y - previousY) < 5.0f &&
                fabsf(box.position.x - elevator.position.x) < tileSize * 0.5f &&
                fabsf(box.position.z - elevator.position.z) < tileSize * 0.5f;

            if (onElevator)
            {
                box.position.y = elevator.position.y;
                box.UpdateBounds();
            }
        }

        // Update floor instance
        DungeonInstanceSource& src =
            gDungeonInstanceSources[elevator.instanceIndex];

        src.position = elevator.position;
        src.transform = MakeFloorTransform(elevator.position);
    }
}