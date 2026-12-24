#include "spiderEgg.h"
#include "raymath.h"
#include "transparentDraw.h"
#include <algorithm>
#include "dungeonGeneration.h"
#include "sound_manager.h"
#include "pathfinding.h"
#include "world.h"

std::vector<SpiderEgg> eggs;

void ClearSpiderEggs() {
    eggs.clear();
}



static int GetRowForState(const SpiderEgg& egg)
{
    switch (egg.state)
    {
        case SpiderEggState::Dormant:
        case SpiderEggState::Awakening:
            return 0;

        case SpiderEggState::Hatching:
        case SpiderEggState::Husk:
            return 1;

        case SpiderEggState::Destroyed:
            return 2;
    }

    return 0;
}


SpiderEgg& SpawnSpiderEgg(Vector3 pos,
                          Texture2D texture,
                          int frameW,
                          int frameH,
                          int framesPerRow,
                          float scale)
{
    SpiderEgg egg{};
    
    egg.position      = pos;
    egg.texture       = texture;
    egg.frameWidth    = frameW;
    egg.frameHeight   = frameH;
    egg.framesPerRow  = framesPerRow;
    egg.scale         = scale;
    //egg.gooEmitter.SetPosition(egg.position);
    float eggHeight = 100.0f;
    egg.collider.min = { pos.x - 50, pos.y,          pos.z - 50 };
    egg.collider.max = { pos.x + 50, pos.y + eggHeight, pos.z + 50 };

    egg.maxHealth = 100;
    egg.health = egg.maxHealth;

    eggs.push_back(egg);
    return eggs.back();
}

void UpdateEggAnimation(SpiderEgg& egg, float dt, Vector3 playerPos)
{
    const int lastFrame = egg.framesPerRow - 1;

    switch (egg.state)
    {
        case SpiderEggState::Dormant:
        case SpiderEggState::Awakening:
        {
            egg.currentFrame = 0;
            return;
        }

        case SpiderEggState::Husk:
        {
            egg.currentFrame = lastFrame;
            return;
        }

        case SpiderEggState::Destroyed:
        {
            // Remain destroyed permanently
            if (egg.currentFrame >= lastFrame)
                return;

            constexpr float destructionFrameTime = 0.10f;

            egg.frameTimer += dt;

            if (egg.frameTimer >= destructionFrameTime)
            {
                egg.frameTimer -= destructionFrameTime;
                egg.currentFrame++;
            }

            return;
        }

        case SpiderEggState::Hatching:
        {
            egg.frameTimer += dt;

            if (egg.frameTimer < egg.frameTime)
                return;

            egg.frameTimer -= egg.frameTime;
            egg.currentFrame++;

            // Still hatching
            if (egg.currentFrame < lastFrame)
                return;

            // Finished hatching
            egg.currentFrame = lastFrame;
            egg.state = SpiderEggState::Husk;
            egg.frameTimer = 0.0f;

            if (!egg.spiderSpawned)
            {
                Vector3 spawnPos = egg.position;

                SoundManager::GetInstance().PlaySoundAtPosition(
                    "eggHatch", egg.position, playerPos,
                    0.0f, 3000.0f
                );

                // Push spider toward player
                Vector3 toPlayer = Vector3Subtract(
                    playerPos, egg.position
                );

                if (Vector3Length(toPlayer) > 0.001f)
                {
                    toPlayer = Vector3Normalize(toPlayer);

                    float forwardOffset = 60.0f;

                    spawnPos.x += toPlayer.x * forwardOffset;
                    spawnPos.z += toPlayer.z * forwardOffset;
                }

                spawnPos.y = egg.position.y+24.0f;

                SpawnSpiderFromEgg(spawnPos);

                egg.spiderSpawned = true;
                egg.hatchTimer = 0.0f;
            }

            return;
        }
    }
}

// ---------------------------------------------------------
void UpdateSpiderEggs(float dt, const Vector3& playerPos)
{
    
    for (SpiderEgg& egg : eggs) {
        //egg.gooEmitter.UpdateBlood(dt);
        //check for player LOS and distance
        float distanceTo = Vector3Distance(egg.position, playerPos);
        if (HasWorldLineOfSight(egg.position, playerPos, 0.1) && distanceTo < 3000.0f && !egg.triggered && egg.state != SpiderEggState::Destroyed){
            egg.triggered = true;
            egg.hatchTimer = egg.hatchDelay;
            egg.state = SpiderEggState::Awakening;
        }

        // Hit flash timer
        egg.hitFlashTimer = std::max(0.0f, egg.hitFlashTimer - dt);
        egg.flashCooldown  = std::max(0.0f, egg.flashCooldown - dt);

        // Trigger condition (simple distance for now)
        float dist = Vector3Distance(playerPos, egg.position);
        if (!egg.triggered && dist < 300.0f && egg.state != SpiderEggState::Destroyed) {
            egg.triggered = true;
            egg.hatchTimer = egg.hatchDelay;
            egg.state = SpiderEggState::Awakening;
        }



        // Hatching countdown
        if (egg.triggered && egg.state != SpiderEggState::Destroyed) {
            if (egg.hatchTimer > 0.0f) {
                egg.hatchTimer -= dt;
                if (egg.hatchTimer <= 0.0f && !egg.spiderSpawned) {
                    egg.state = SpiderEggState::Hatching;
                    egg.currentFrame = 0;    // start at beginning of hatching anim
                    egg.frameTimer   = 0.0f;

                    // Toward the *camera/player* in world space
                    //Vector3 toPlayer = Vector3Normalize(Vector3Subtract(playerPos, egg.position));
                    //Vector3 newPos   = Vector3Add(egg.position, Vector3Scale(toPlayer, 100.0f)); // 100 units in front of the enemy
                    //egg.gooEmitter.EmitBlood(newPos, 25, GREEN); //goo particles when hatching


                }
            }
        }

        // Awakening pulse logic
        if (egg.state == SpiderEggState::Awakening) {

            // If we are NOT red and cooldown is over → pulse again
            if (egg.hitFlashTimer <= 0.0f && egg.flashCooldown <= 0.0f) {
                egg.hitFlashTimer = 0.60f;   // time tinted red
                egg.flashCooldown = 0.80f;   // delay before next pulse starts
            }
        }


        UpdateEggAnimation(egg, dt, playerPos);

        egg.currentRow = GetRowForState(egg);
    }
}

void DamageSpiderEgg(SpiderEgg& egg, float amount, Vector3 playerPos)
{
    // Already dead? Ignore.
    if (egg.state == SpiderEggState::Destroyed)
        return;

    egg.health -= amount;
    if (egg.health < 0.0f) egg.health = 0.0f;

    // Immediate red flash on hit (overrides awakening pulse briefly)
    egg.hitFlashTimer = 0.12f;
    egg.flashCooldown = 0.15f; // small delay before any awakening pulse resumes

    // If the egg dies, kill it for good: no more hatching
    if (egg.health <= 0.0f)
    {
        egg.state = SpiderEggState::Destroyed;
        egg.triggered = false;
        egg.hatchTimer = 0.0f;

        // Start directly on the exploding frame
        egg.currentRow = GetRowForState(egg);
        egg.currentFrame = 1;
        egg.frameTimer = 0.0f;

        // Don't tint the explosion red
        egg.hitFlashTimer = 0.0f;

        SoundManager::GetInstance().PlaySoundAtPosition(
            "squish", egg.position, playerPos,
            0.0f, 3000.0f
        );

        particleSystem.EmitBurst(
            egg.position, 50, ParticleType::Egg
        );
    }
}
