#include "character.h"
#include "raymath.h"
#include <iostream>
#include "rlgl.h"
#include "world.h"
#include "algorithm"
#include "sound_manager.h"
#include "player.h"
#include "dungeonGeneration.h"
#include "pathfinding.h"
#include "resourceManager.h"
#include "utilities.h"
#include "heightmapPathfinding.h"

//Character raptor(spawnPos, R.GetTexture("raptorTexture"), 200, 200, 1, 0.5f, 0.5f, 0, CharacterType::Raptor);

Character::Character(Vector3 pos, Texture2D& tex, int fw, int fh, int frames, float speed, float scl, int row, CharacterType t)
    : position(pos),
      texture(tex),
      frameWidth(fw),
      frameHeight(fh),
      currentFrame(0),
      maxFrames(frames),
      rowIndex(row),
      animationTimer(0),
      animationSpeed(speed),
      scale(scl),
      type(t) {}



BoundingBox Character::GetBoundingBox() const {
    if (type == CharacterType::Bug)
    {
        constexpr float halfExtent = 36.0f;
        return {
            { position.x - halfExtent, position.y - halfExtent, position.z - halfExtent },
            { position.x + halfExtent, position.y + halfExtent, position.z + halfExtent }
        };
    }

    float halfWidth  = (frameWidth  * scale * 0.4f) / 2.0f; //40 percent of the width centered

    float heightScale = 1.0f;

    // The spider billboard only occupies the bottom half of its frame.
    if (type == CharacterType::Spider) {
        heightScale = 0.5f;
    }

    float halfHeight = (frameHeight * scale * heightScale) / 2.0f;

    return {
        { position.x - halfWidth, position.y - halfHeight, position.z - halfWidth },
        { position.x + halfWidth, position.y + halfHeight, position.z + halfWidth }
    };
}



void Character::playRaptorSounds()
{
    if (raptorSoundCooldown > 0.0f) return;

    // 1.5–3 second cooldown randomization for variety
    raptorSoundCooldown = GetRandomValue(1500, 3000) / 1000.0f;

    int rn = GetRandomValue(1, 3);

    auto& sm = SoundManager::GetInstance();
    switch (rn){
        case 1: sm.PlaySoundAtPosition("dinoTweet", position, player.position, player.rotation.y, 4000); break;
        case 2: sm.PlaySoundAtPosition("dinoTweet2", position, player.position, player.rotation.y, 4000); break;
        case 3: sm.PlaySoundAtPosition("dinoTarget", position, player.position, player.rotation.y, 4000); break;
    }
}

Vector3 Character::GetFeetPos() const {
    return { position.x, position.y - spriteHeight * 0.5f, position.z };
}

void Character::SetFeetPos(const Vector3& feet) {
    position.x = feet.x;
    position.z = feet.z;
    position.y = feet.y + spriteHeight * 0.5f;
}

void Character::ApplyGroundSnap()
{
    // Get current feet pos
    Vector3 feet = GetFeetPos();

    // Sample the terrain height at this XZ
    float groundY = GetHeightAtWorldPosition(feet, heightmap, terrainScale);
    if (isDungeon) groundY = floorHeight;

    feet.y = groundY;
    SetFeetPos(feet);

}

void Character::ApplyAreaDamage()
{
    if (hasExploded) return;
    hasExploded = true;

    const float minDamage = 10.0f;
    const float maxDamage = 50.0f;
    const float explosionRadius = 400.0f;

    const float r  = explosionRadius;
    const float r2 = r * r;

    Camera& camera = CameraSystem::Get().Active();

    // ----------------------------
    // 1) ALWAYS show the explosion
    // ----------------------------
    {
        SoundManager::GetInstance().Play("explosion");

        // Put decal slightly toward the camera so it doesn’t Z-fight / clip weird
        Vector3 camDir = Vector3Normalize(Vector3Subtract(position, camera.position));
        Vector3 offsetPos = Vector3Add(position, Vector3Scale(camDir, 100.0f));

        decals.emplace_back(
            offsetPos,
            DecalType::Explosion,
            R.GetTexture("explosionSheet"),
            13,
            1.0f,
            0.1f,
            500.0f
        );
    }

    // ----------------------------
    // 2) PLAYER damage (radius + LOS)
    // ----------------------------
    {
        Vector3 d = Vector3Subtract(player.position, position);
        float dist2 = Vector3DotProduct(d, d);

        if (dist2 < r2)
        {
            // Optional: LOS gating for damage only
            if (HasWorldLineOfSight(position, player.position, 0.01f))
            {
                float dist = sqrtf(dist2);
                float dmg  = Lerp(maxDamage, minDamage, dist / r);

                if (player.hitTimer <= 0.0f)
                    player.TakeDamage(dmg);
            }
        }
    }

    // ----------------------------
    // 3) ENEMY damage (radius + LOS)
    // ----------------------------
    for (Character* e : enemyPtrs)
    {
        if (!e) continue;
        if (e->isDead) continue;
        if (e == this) continue;

        Vector3 d = Vector3Subtract(e->position, position);
        float dist2 = Vector3DotProduct(d, d);

        if (dist2 > r2) continue;

        // Optional LOS gating for damage
        if (!HasWorldLineOfSight(position, e->position, 0.1f))
            continue;

        float dist = sqrtf(dist2);
        float t    = dist / r; // 0..1

        // (Keep your enemy damage curve; just consistent naming)
        float dmg  = Lerp(300.0f, 50.0f, t);
        e->TakeDamage(dmg);
    }
}



void Character::PlayDeathSound() {
    switch (type)
    {

    case CharacterType::Raptor:
    case CharacterType::Pterodactyl:
    case CharacterType::GiantSpider:
        SoundManager::GetInstance().PlaySoundAtPosition("dinoDeath", position, player.position, 0.0f, 3000);
        break;

    case CharacterType::Skeleton:
        SoundManager::GetInstance().PlaySoundAtPosition("bones", position, player.position, 0.0f, 3000);
        SoundManager::GetInstance().PlaySoundAtPosition("dinoDeath", position, player.position, 0.0f, 3000);
        break;

    case CharacterType::Zombie:
        SoundManager::GetInstance().PlaySoundAtPosition("zombieDeath", position, player.position, 0.0f, 3000);
        break;

    case CharacterType::Bat:
        SoundManager::GetInstance().PlaySoundAtPosition("batDamage", position, player.position, 0.0f, 3000);
        break;

    case CharacterType::Spider:

        SoundManager::GetInstance().PlaySoundAtPosition("spiderDeath2", position, player.position, 0.0f, 3000);
        break;

    case CharacterType::Pirate:
    case CharacterType::Wizard:
        if (GetRandomValue(0,1) > 0){
            SoundManager::GetInstance().PlaySoundAtPosition("pirateDeath", position, player.position, 0.0f, 3000);
        }else{
            SoundManager::GetInstance().PlaySoundAtPosition("deathScream", position, player.position, 0.0f, 3000);
        }


    default:
        break;
    }

}

void Character::PlayDamageSounds(){
    switch (type)
        {
        case CharacterType::Pirate:
            SoundManager::GetInstance().PlaySoundAtPosition("phit1", position, player.position, 0.0f, 3000);
            break;

        case CharacterType::Spider:
            SoundManager::GetInstance().PlaySoundAtPosition("spiderDeath", position, player.position, 0.0f, 3000);
            break;

        case CharacterType::Skeleton:    
        case CharacterType::Raptor:
            SoundManager::GetInstance().PlaySoundAtPosition("dinoHit", position, player.position, 0.0f, 4000.0f); //raptor and skeletons
            break;

        case CharacterType::Trex:
            SoundManager::GetInstance().PlaySoundAtPosition(GetRandomValue(0, 1) == 0 ? "TrexHurt2" : "TrexHurt", position, player.position, 0.0f, 3000);
            break;

        case CharacterType::GiantSpider:
            SoundManager::GetInstance().PlaySoundAtPosition("spiderDeath", position, player.position, 0.0f, 3000);
            break;

        case CharacterType::Zombie:
            SoundManager::GetInstance().Play(rand() % 2 ? "zombieHit1" : "zombieHit2");
            break;
        
        default:
            break;
        }
}

void Character::SpawnFlyingGib(Vector3 spawnPos, DecalType type, const std::string& textureName, bool emitBlood)
{
    Decal decal = {spawnPos, type, R.GetTexture(textureName), 4, 2.0f, 0.25f, 32.0f};

    decal.canBounce = (GetRandomValue(0, 1) == 1);
    decal.hasBounced = false;

    decal.velocity = {
        (float)GetRandomValue(-180, 180),
        (float)GetRandomValue(250, 420),
        (float)GetRandomValue(-180, 180)
    };

    if (type == DecalType::Bone){
        decal.velocity = {
            (float)GetRandomValue(-250, 250),
            (float)GetRandomValue(400, 620),
            (float)GetRandomValue(-250, 250)
        };
    }

    if (emitBlood) {
        //decal.bloodEmitter.EmitBlood(decal.position, 20, RED);
    }

    decals.emplace_back(decal);
}

void Character::SpawnGibs(){
    //Emit decals when taking damage. called from TakeDamage(amount). 

    if (currentHealth <= 0) canGib = true; //enemies can gib on death. otherwise gib once. 

    if (type == CharacterType::Skeleton && canGib){ //skeletons emit bones when taking damage.
        canGib = false;
        int randomNumber = GetRandomValue(1,4);
        for (int i = 0; i < randomNumber; i++){
            SpawnFlyingGib(position, DecalType::Bone, "boneSpin", false);
        }
    }


    if (type == CharacterType::Zombie && canGib) {
        canGib = false;
        SpawnFlyingGib(position, DecalType::ZombieGib, "zombieGib", true);
    }

    if (type == CharacterType::Zombie &&
        accumulateDamage >= 100 &&
        canLoseLimb)
    {
        // Prevent this zombie from rolling again on every subsequent hit.
        canLoseLimb = false;

        if (GetRandomValue(0, 1) == 1) // One 50% roll
        {
            lostLimb = true;

            if (GetRandomValue(0, 1) == 1)
            {
                texture = R.GetTexture("zombieSheetArmless");
                SpawnFlyingGib(
                    position,
                    DecalType::ZombieArm,
                    "armSpin",
                    true
                );
            }
            else
            {
                texture = R.GetTexture("zombieSheetHeadless");

                Vector3 headPos = Vector3Add(
                    position,
                    Vector3{ 0.0f, 50.0f, 0.0f }
                );

                SpawnFlyingGib(
                    headPos,
                    DecalType::ZombieHead,
                    "headSpin",
                    true
                );
            }
        }
    }



}

void Character::HandleSpiderAgro(){
    if (accumulateDamage >= 200 && type == CharacterType::GiantSpider){
        //run away until you take 200 damage
        if (!spiderAgro){
            spiderAgro = true;
            accumulateDamage = 0.0f;

        }
    }
    
    if (accumulateDamage >= 400 && type == CharacterType::GiantSpider){
        if (spiderAgro){
            spiderAgro = false;
            accumulateDamage = 0.0f;

        }
    }
}

void Character::UnlockCreature(CharacterType type){
    switch (type)
    {
    case CharacterType::Raptor:
        JournalData::Progress::DiscoverCreature(JournalData::CreatureEntryID::Raptor);
        break;
    case CharacterType::Skeleton:
        JournalData::Progress::DiscoverCreature(JournalData::CreatureEntryID::Skeleton);
        break;
    case CharacterType::Pirate:
        JournalData::Progress::DiscoverCreature(JournalData::CreatureEntryID::Pirate);
        break;
    case CharacterType::Bat:
        JournalData::Progress::DiscoverCreature(JournalData::CreatureEntryID::Bat);
        break;
    case CharacterType::Spider:
        JournalData::Progress::DiscoverCreature(JournalData::CreatureEntryID::Spider);
        break;
    case CharacterType::GiantSpider:
        JournalData::Progress::DiscoverCreature(JournalData::CreatureEntryID::GiantSpider);
        break;
    case CharacterType::Wizard:
        JournalData::Progress::DiscoverCreature(JournalData::CreatureEntryID::Wizard);
        break;
    case CharacterType::Zombie:
        JournalData::Progress::DiscoverCreature(JournalData::CreatureEntryID::Zombie);
        break;
    case CharacterType::Trex:
        JournalData::Progress::DiscoverCreature(JournalData::CreatureEntryID::Trex);
        break;
    case CharacterType::Pterodactyl:
        JournalData::Progress::DiscoverCreature(JournalData::CreatureEntryID::Dactyl);
        break;
    case CharacterType::Bug:
        JournalData::Progress::DiscoverCreature(JournalData::CreatureEntryID::Bug);
        break;
    
    default:
        break;
    }

}


void Character::TakeDamage(int amount) {
    if (isDead) return;
    if (amount <= 0) return;
    
    currentHealth -= amount;

    accumulateDamage += amount;

    SpawnGibs();

    HandleSpiderAgro();

    if (currentHealth <= 0) { //die

        hitTimer = 1.0f; //stay red for 1 second on death. 
        currentHealth = 0;
        isDead = true;
        deathTimer = 0.0f;

        if (type == CharacterType::GiantSpider && levelIndex == 7){
            OpenEventLockedDoors(); //open boss door when spider dies. 
            JournalData::Progress::DiscoverJournalEntry(JournalData::JournalEntryID::RaftMast);
            raft.AddMast(); //automatically give the mast upon spider death. 
        } 

        if (type == CharacterType::Ghost) SetAnimation(1, 7, 0.2);

        // Toward the *camera/player* in world space
        Vector3 toPlayer = Vector3Normalize(Vector3Subtract(player.position, position));
        Vector3 newPos   = Vector3Add(position, Vector3Scale(toPlayer, 100.0f)); // 100 units in front of the enemy
        if (type == CharacterType::Skeleton || type == CharacterType::Ghost) {
            particleSystem.EmitBlood(newPos, 30, WHITE);

        }else if (type == CharacterType::Bug){
            particleSystem.EmitBlood(newPos, 30, SKYBLUE);
        }
         else {
            particleSystem.EmitBlood(newPos, 30, RED);

            //draw blood decal for normal enemy hits. 
            Vector3 camDir = Vector3Normalize(Vector3Subtract(position, player.position));
            Vector3 offsetPos = Vector3Add(position, Vector3Scale(camDir, 50.0f));
            offsetPos.y += 10; 
            decals.emplace_back(offsetPos, DecalType::Blood, R.GetTexture("bloodSheet"), 8, 0.7f, 0.07f,128.0f);
        }

        if (type == CharacterType::Bat && bloatBat)
        {
            ApplyAreaDamage();       

        }

        ChangeState(CharacterState::Death);

        UnlockCreature(type);

        PlayDeathSound();

        if (isElite){
            //trigger journal on first elite death.
            JournalData::Progress::DiscoverCreature(JournalData::CreatureEntryID::bossMob); 
        }

        
     
    } else {
        hitTimer = 0.5f; //tint red
        

        if (canBleed){
            canBleed = false;
            // Toward the *camera/player* in world space
            Vector3 toPlayer = Vector3Normalize(Vector3Subtract(player.position, position));
            Vector3 newPos   = Vector3Add(position, Vector3Scale(toPlayer, 25.0f)); // 25 units in front of the enemy
            if (type == CharacterType::Skeleton || type == CharacterType::Ghost) {

                particleSystem.EmitBlood(newPos, 30, WHITE);
            }else if (type == CharacterType::Bug){
                particleSystem.EmitBlood(newPos, 30, SKYBLUE);
            } else {

                particleSystem.EmitBlood(newPos, 30, RED);
            }
        }
        
        PlayDamageSounds();

        //dont stagger if your frozen. 
        if (state != CharacterState::Freeze){
            ChangeState(CharacterState::Stagger); //stagger last
        }

        
    }
}


void Character::UpdateAltitude(float dt, float groundY, float desiredAltitude)
{
    //pterodactyl Altitude
    // desiredAltitude is “meters above ground”
    const float MAX_CLIMB_SPEED = 800.0f;   // units/sec
    const float MAX_CLIMB_ACCEL = 2000.0f;  // units/sec^2
    const float MAX_DIVE_SPEED  = 2200.0f;  // going down (much faster)
    const float MAX_DIVE_ACCEL = 6000.0f;

    float targetY = groundY + desiredAltitude;

    float dy = targetY - position.y;

    // Desired vertical velocity (simple P controller, capped)
    // float desiredVY = Clamp(dy * 2.0f, -MAX_CLIMB_SPEED, MAX_CLIMB_SPEED);
    float desiredVY = dy * 2.0f;

    if (desiredVY > 0)
        desiredVY = Clamp(desiredVY, 0.0f, MAX_CLIMB_SPEED);
    else
        desiredVY = Clamp(desiredVY, -MAX_DIVE_SPEED, 0.0f);

    // Accelerate verticalVel toward desiredVY
    //float ay = Clamp(desiredVY - verticalVel, -MAX_CLIMB_ACCEL, MAX_CLIMB_ACCEL);
    float maxAccel = (desiredVY < verticalVel) ? MAX_DIVE_ACCEL : MAX_CLIMB_ACCEL;
    float ay = Clamp(desiredVY - verticalVel, -maxAccel, maxAccel);
    verticalVel += ay * dt;
    position.y  += verticalVel * dt;

    // optional: dead-zone stop
    if (fabsf(dy) < 5.0f && fabsf(verticalVel) < 5.0f)
    {
        position.y = targetY;
        verticalVel = 0.0f;
    }
}

void Character::RecoverFromUnwalkableTile(float deltaTime)
{
    constexpr float recoverySpeed = 400.0f;
    constexpr float recoveryTimeout = 3.0f;
    constexpr int searchRadius = 2;

    if (!isDungeon || isDead ||
        type == CharacterType::Bug ||
        type == CharacterType::Pterodactyl ||
        overLava || overVoid)
    {
        offPathTimer = 0.0f;
        return;
    }

    const auto& grid =
        (type == CharacterType::Bat) ? walkableBat : walkable;

    if (grid.empty() || grid[0].empty()) return;

    const int width = static_cast<int>(grid.size());
    const int height = static_cast<int>(grid[0].size());

    Vector2 tile = WorldToImageCoords(position);

    int tx = static_cast<int>(tile.x);
    int ty = static_cast<int>(tile.y);

    auto IsValidTile = [&](int x, int y)
    {
        return x >= 0 && x < width &&
               y >= 0 && y < height &&
               grid[x][y];
    };

    // Already on a walkable tile.
    if (IsValidTile(tx, ty))
    {
        offPathTimer = 0.0f;
        return;
    }

    offPathTimer += deltaTime;

    Vector3 closestPos = position;
    float closestDistSq = 1e30f;
    bool found = false;

    // WorldToImageCoords returns {-1, -1} outside the map.
    bool outsideMap = tx < 0 || ty < 0;

    int minX = outsideMap ? 0 : std::max(0, tx - searchRadius);
    int maxX = outsideMap ? width - 1 : std::min(width - 1, tx + searchRadius);
    int minY = outsideMap ? 0 : std::max(0, ty - searchRadius);
    int maxY = outsideMap ? height - 1 : std::min(height - 1, ty + searchRadius);

    // Search for the nearest walkable tile.
    for (int x = minX; x <= maxX; x++)
    {
        for (int y = minY; y <= maxY; y++)
        {
            if (!IsValidTile(x, y)) continue;

            Vector3 candidate =
                GetDungeonWorldPos(x, y, tileSize, dungeonEnemyHeight);

            // Horizontal recovery only.
            candidate.y = position.y;

            float distSq = Vector3DistanceSqr(position, candidate);

            if (distSq < closestDistSq)
            {
                closestDistSq = distSq;
                closestPos = candidate;
                found = true;
            }
        }
    }

    // Apply corrective movement.
    if (found)
    {
        position = Vector3MoveTowards(
            position,
            closestPos,
            recoverySpeed * deltaTime
        );

        // Check whether we successfully recovered.
        Vector2 newTile = WorldToImageCoords(position);

        if (IsValidTile(static_cast<int>(newTile.x),
                        static_cast<int>(newTile.y)))
        {
            offPathTimer = 0.0f;
            return;
        }
    }

    // Last resort.
    if (offPathTimer >= recoveryTimeout)
    {
        bool isBoss =
            type == CharacterType::GiantSpider ||
            type == CharacterType::Trex ||
            type == CharacterType::Captain;

        if (isBoss)
        {
            if (found)
            {
                position = closestPos;
                currentWorldPath.clear();
                pathCooldownTimer = 0.0f;
            }
        }
        else
        {
            // Don't let stuck zombies resurrect inside walls.
            if (type == CharacterType::Zombie)
                canRes = false;

            TakeDamage(currentHealth);
        }

        offPathTimer = 0.0f;
    }
}



void Character::Update(float deltaTime, Player& player ) {
    if (isLoadingLevel) return;
    //bloodEmitter.UpdateBlood(deltaTime);
    
    animationTimer += deltaTime;
    stateTimer += deltaTime;
    raptorSoundCooldown -= deltaTime;
    if (raptorSoundCooldown < 0) raptorSoundCooldown = 0;

    spriteHeight = frameHeight * scale;
    if (!isDungeon && type != CharacterType::Pterodactyl) ApplyGroundSnap();


    float groundY = GetHeightAtWorldPosition(position, heightmap, terrainScale); //get groundY from heightmap
    if (type == CharacterType::Pterodactyl){
        if (GetFeetPos().y < groundY) SetFeetPos(Vector3 {position.x, groundY, position.z}); //prevent dactyls from going underground
    }


    if (isDungeon)
    {
        // 2) If standing over lava, define the lava "sink floor"
        if (overLava || overVoid)
        {
            float lavaSinkDepth = overVoid ? 2000.0f : 200.0f;
            const float lavaFallSpeed = 600.0f;
            const int   lavaDamage    = 500;

            float lavaY = dungeonPlayerHeight - lavaSinkDepth;

            // 3) Move feet down toward lavaY (clamped, no overshoot)
            float feetY = GetFeetPos().y;

            if (feetY > lavaY)
            {
                float step = lavaFallSpeed * deltaTime;
                position.y -= step;

                // recompute after move
                feetY = GetFeetPos().y;

                if (overVoid && feetY <= dungeonPlayerHeight - 200.0f && !lavaDamageApplied){
                    TakeDamage(lavaDamage);
                    lavaDamageApplied = true;
                }

                // 4) Trigger damage once when we cross / reach lavaY
                if (!lavaDamageApplied && feetY <= lavaY)
                {
                    TakeDamage(lavaDamage);
                    lavaDamageApplied = true;
                }
            }

            // While over lava, we don't want normal floor snapping
            //floorY = lavaY;
        }
        else
        {
            // Reset when not over lava so it can happen again later
            lavaDamageApplied = false;
        }
    }

    
    //Run AI state machine depending on characterType
    UpdateAI(deltaTime,player);

    // Recover enemies pushed into unwalkable tiles
    RecoverFromUnwalkableTile(deltaTime);

    if (type == CharacterType::Bat && deathTimer <= 0.0f){
        // Advance phase
        bobPhase += bobSpeed * deltaTime;

        // Keep it bounded (optional but tidy)
        if (bobPhase > 2.0f * PI)
            bobPhase -= 2.0f * PI;

        // Compute bob offset
        float bobOffset = sinf(bobPhase) * bobAmplitude;

        // Final vertical position

        position.y = groundY + hoverHeight + bobOffset;

    }

    //Drop bat to the floor on death.
    if (type == CharacterType::Bat && deathTimer > 0.0f){
        position.y = Lerp(position.y, dungeonEnemyHeight, 5 * deltaTime);

    }

    // Advance animation frame
    if (animationTimer >= animationSpeed) {
        animationTimer = 0;


        if (state == CharacterState::Death) {
            if (currentFrame < maxFrames - 1) {
                currentFrame++;
            }
            // else do nothing — stay on last frame
        } else {
            currentFrame = (currentFrame + 1) % maxFrames; //loop
        }
    }

    if (hitTimer > 0.0f){
        hitTimer -= deltaTime;
    }else{
        hitTimer = 0.0f;
    }

    previousPosition = position;


}


// sprite sheet layout – adjust these to match your art
constexpr int ROW_RUN_FRONT  = 1;  // toward camera
constexpr int ROW_RUN_SIDE   = 5;  // side profile
constexpr int ROW_RUN_BACK   = 7;  // away/runaway
constexpr int ROW_DIAG_FRONT = 6; // 45 degree aproach

void Character::UpdateMovementAnim()
{
    switch (facingMode)
    {
        case FacingMode::Leaving:
        {
            if (rowIndex != ROW_RUN_BACK) {
                SetAnimation(ROW_RUN_BACK, 4, 0.15f, true);
            }
        } break;

        case FacingMode::LeavingDiagonal:
        {
            // Temporary until you make a rear 45-degree sprite.
            if (rowIndex != ROW_RUN_BACK) {
                SetAnimation(ROW_RUN_BACK, 2, 0.3f, true);
            }
        } break;

        case FacingMode::Approaching:
        {
            if (rowIndex != ROW_RUN_FRONT) {
                SetAnimation(ROW_RUN_FRONT, 5, 0.15f, true);
            }
        } break;

        case FacingMode::ApproachingDiagonal:
        {
            if (rowIndex != ROW_DIAG_FRONT) {
                SetAnimation(ROW_DIAG_FRONT, 5, 0.15f, true);
            }
        } break;

        case FacingMode::Strafing:
        {
            if (rowIndex != ROW_RUN_SIDE) {
                SetAnimation(ROW_RUN_SIDE, 4, 0.15f, true);
            }
        } break;
    }
}


// Show the character's back when moving away (robust vs player backpedal)
static inline Vector3 XZ(const Vector3& v){ return {v.x, 0.0f, v.z}; }
static inline float   DotXZ(const Vector3& a, const Vector3& b){ return a.x*b.x + a.z*b.z; }
static inline float   LenSqXZ(const Vector3& v){ return v.x*v.x + v.z*v.z; }

void Character::UpdateLeavingFlag(const Vector3& playerPos, const Vector3& playerPrevPos)
{
    // Tunables
    constexpr float MIN_REL_MOVE_EPS_SQ = 4.0f;
    constexpr int STREAK_TO_APPROACH = 3;
    constexpr int STREAK_TO_LEAVE = 30;
    constexpr int STREAK_TO_STRAFE = 1;
    constexpr float DIST_EPS = 1.0f;
    constexpr float NEAR_CONTACT = 300.0f;
    constexpr int STREAK_TO_APPROACH_DIAG = 2;
    constexpr int STREAK_TO_LEAVE_DIAG = 10;

    // Current vectors (XZ plane)
    Vector3 r = XZ(Vector3Subtract(playerPos, position));
    Vector3 enemyStep = XZ(Vector3Subtract(position, prevPos));

    // ---------------------------------------------------------
    // Giant spider only has front and rear walking animations.
    // Determine facing using the spider's own movement.
    // Ignore player movement so backpedaling doesn't turn him around.
    // ---------------------------------------------------------
    if (type == CharacterType::GiantSpider)
    {
        prevPos = position;

        // Preserve current facing when stationary.
        if (LenSqXZ(enemyStep) < 0.0001f ||
            LenSqXZ(r) < 0.0001f)
        {
            return;
        }

        Vector3 direction = NormalizeXZ(enemyStep);
        Vector3 toPlayer = NormalizeXZ(r);

        float d = DotXZ(direction, toPlayer);

        // Favor showing the front of the spider.
        // Only show his rear when clearly moving away.
        isLeaving = (d < -0.3f);

        facingMode = isLeaving
            ? FacingMode::Leaving
            : FacingMode::Approaching;

        return;
    }

    // ---------------------------------------------------------
    // Existing relative movement logic for all other enemies.
    // ---------------------------------------------------------
    Vector3 playerStep = XZ(Vector3Subtract(playerPos, playerPrevPos));
    Vector3 relStep = XZ(Vector3Subtract(enemyStep, playerStep));

    const float rLenSq = LenSqXZ(r);
    const float relLenSq = LenSqXZ(relStep);

    bool decided = false;

    // Relative-motion test
    if (relLenSq > MIN_REL_MOVE_EPS_SQ && rLenSq > 1e-6f)
    {
        Vector3 rN = NormalizeXZ(r);
        Vector3 relN = NormalizeXZ(relStep);

        float d = DotXZ(rN, relN);

        FacingMode candidate;

        if (type == CharacterType::Raptor)
        {
            // Eight-way directional classification.
            constexpr float COS_22_5 = 0.9238795f;
            constexpr float COS_67_5 = 0.3826834f;

            if (d >= COS_22_5) {
                candidate = FacingMode::Approaching;
            }
            else if (d >= COS_67_5) {
                candidate = FacingMode::ApproachingDiagonal;
            }
            else if (d > -COS_67_5) {
                candidate = FacingMode::Strafing;
            }
            else if (d > -COS_22_5) {
                candidate = FacingMode::LeavingDiagonal;
            }
            else {
                candidate = FacingMode::Leaving;
            }
        }
        else
        {
            // Original three-way classification.
            constexpr float COS = 0.8f;

            if (d > COS) {
                candidate = FacingMode::Approaching;
            }
            else if (d < -COS) {
                candidate = FacingMode::Leaving;
            }
            else {
                candidate = FacingMode::Strafing;
            }
        }

        // Determine which side of the enemy is visible.
        if (candidate == FacingMode::Strafing ||
            candidate == FacingMode::ApproachingDiagonal ||
            candidate == FacingMode::LeavingDiagonal)
        {
            float cross = rN.x * relN.z - rN.z * relN.x;

            strafeSideSign = (cross >= 0.0f) ? 1.0f : -1.0f;
        }

        // Avoid showing the rear at very close range.
        if (rLenSq < NEAR_CONTACT * NEAR_CONTACT &&
            candidate == FacingMode::Leaving)
        {
            candidate = FacingMode::Approaching;
        }

        switch (candidate)
        {
            case FacingMode::Approaching:
            {
                approachStreak++;
                approachDiagonalStreak = 0;
                strafeStreak = 0;
                leaveDiagonalStreak = 0;
                leaveStreak = 0;

                if (approachStreak >= STREAK_TO_APPROACH)
                {
                    facingMode = FacingMode::Approaching;
                    decided = true;
                }
            } break;

            case FacingMode::ApproachingDiagonal:
            {
                approachDiagonalStreak++;
                approachStreak = 0;
                strafeStreak = 0;
                leaveDiagonalStreak = 0;
                leaveStreak = 0;

                if (approachDiagonalStreak >= STREAK_TO_APPROACH_DIAG)
                {
                    facingMode = FacingMode::ApproachingDiagonal;
                    decided = true;
                }
            } break;

            case FacingMode::Strafing:
            {
                strafeStreak++;
                approachStreak = 0;
                approachDiagonalStreak = 0;
                leaveDiagonalStreak = 0;
                leaveStreak = 0;

                if (strafeStreak >= STREAK_TO_STRAFE)
                {
                    facingMode = FacingMode::Strafing;
                    decided = true;
                }
            } break;

            case FacingMode::LeavingDiagonal:
            {
                leaveDiagonalStreak++;
                approachStreak = 0;
                approachDiagonalStreak = 0;
                strafeStreak = 0;
                leaveStreak = 0;

                if (leaveDiagonalStreak >= STREAK_TO_LEAVE_DIAG)
                {
                    facingMode = FacingMode::LeavingDiagonal;
                    decided = true;
                }
            } break;

            case FacingMode::Leaving:
            {
                leaveStreak++;
                approachStreak = 0;
                approachDiagonalStreak = 0;
                strafeStreak = 0;
                leaveDiagonalStreak = 0;

                if (leaveStreak >= STREAK_TO_LEAVE)
                {
                    facingMode = FacingMode::Leaving;
                    decided = true;
                }
            } break;
        }

        // Fallback to distance trend.
        if (!decided)
        {
            float curDist = sqrtf(rLenSq);

            if (prevDistToPlayer >= 0.0f)
            {
                float delta = curDist - prevDistToPlayer;

                if (delta > DIST_EPS)
                {
                    leaveStreak++;
                    approachStreak = 0;
                    strafeStreak = 0;

                    if (leaveStreak >= STREAK_TO_LEAVE)
                        facingMode = FacingMode::Leaving;
                }
                else if (delta < -DIST_EPS)
                {
                    approachStreak++;
                    leaveStreak = 0;
                    strafeStreak = 0;

                    if (approachStreak >= STREAK_TO_APPROACH)
                        facingMode = FacingMode::Approaching;
                }
            }

            prevDistToPlayer = curDist;
        }

        // Bookkeeping
        prevPos = position;

        // Temporarily disable directional raptor animations.
        constexpr bool useRaptorStrafing = false;

        if (type == CharacterType::Raptor && !useRaptorStrafing)
        {
            if (facingMode == FacingMode::LeavingDiagonal)
            {
                facingMode = FacingMode::Leaving;
            }
            else if (facingMode == FacingMode::ApproachingDiagonal ||
                    facingMode == FacingMode::Strafing)
            {
                facingMode = FacingMode::Approaching;
            }
        }

        // Backwards compatibility.
        isLeaving = (facingMode == FacingMode::Leaving ||
                    facingMode == FacingMode::Strafing);
    }
}


void Character::BuildPathToPlayer()
{
    navPath.clear();
    navPathIndex   = -1;
    navHasPath     = false;

    if (!hasIslandNav) return;

    std::vector<Vector3> path;
    bool ok = HeightmapPathfinding::FindPathBFS(
        gIslandNav,
        position,
        player.position,
        terrainScale.y,
        path
    );


    if (!ok || path.empty())
    {
        return; // fall back to direct Arrive chase
    }

    navPath      = std::move(path);
    navPathIndex = 0;
    navHasPath   = true;
    navRepathTimer = 0.0f;
}

void Character::RefreshAnimation()
{
    const AnimDesc a = GetAnimFor(type, state);
    SetAnimation(a.row, a.frames, a.frameTime, a.loop);
}

AnimDesc Character::GetAnimFor(CharacterType type, CharacterState state) {
    switch (type) {
        case CharacterType::Bug:
            switch (state) {
                case CharacterState::Chase:
                case CharacterState::Patrol:
                case CharacterState::Reposition:
                case CharacterState::RunAway:
                case CharacterState::Attack:  
                    return {0, 5, 0.1f, true};
                case CharacterState::Freeze: return {0, 1, 1.0f, true};
                case CharacterState::Idle:   return {0, 1, 1.0f, true};
                case CharacterState::Stagger:
                    return {0, 1, 1.0f, false}; // Use first frame of death anim for 1 second. for all enemies
                case CharacterState::Death:  return {1, 0, 1.0f, false};
                
                default:                     return {0, 1, 1.0f, true};
            }
        case CharacterType::Trex:
            switch (state) {
                case CharacterState::Chase:
                case CharacterState::Patrol:
                case CharacterState::Reposition:
                    return AnimDesc {1, 4, 0.2, true}; //walk

                case CharacterState::RunAway: return {1, 4, 0.25f, true};
                case CharacterState::Freeze: return {0, 1, 1.0f, true};
                case CharacterState::Idle:   return {0, 1, 1.0f, true};
                case CharacterState::Attack: return {2, 3, 0.25f, false};  // 4 * 0.2 = 0.8s
                case CharacterState::Stagger: return {4, 1, 1.0f, false}; // Use first frame of death anim for 1 second. for all enemies
                case CharacterState::Death:  return {4, 5, 0.25f, false};
                
                default:                     return {0, 1, 1.0f, true};
            }
        case CharacterType::Raptor:
            switch (state) {

                case CharacterState::Chase:
                case CharacterState::Reposition:
                case CharacterState::RunAway:
                case CharacterState::Patrol:
                    return AnimDesc{1, 5, 0.15f, true}; // walk

                case CharacterState::Freeze: 
                case CharacterState::Stagger: 
                    return {4, 1, 1.0f, false}; // Use first frame of death anim for 1 second. for all enemies

                case CharacterState::Idle: return {0, 1, 1.0f, true};
                case CharacterState::Attack: return {2, 4, 0.2f, false};  
                case CharacterState::Death:  return {4, 5, 0.2f, false};
                
                default:                     return {0, 1, 1.0f, true};
            }


        case CharacterType::Pterodactyl:
            switch (state) {

                case CharacterState::Chase:
                case CharacterState::Reposition:
                case CharacterState::RunAway:
                case CharacterState::Patrol:
                    return AnimDesc{1, 5, 0.25, true}; // walk

                case CharacterState::Freeze: 
                case CharacterState::Stagger: 
                    return {4, 1, 1.0f, false}; // Use first frame of death anim for 1 second. for all enemies

                case CharacterState::Idle: return {0, 5, 0.2f, true};
                case CharacterState::Attack: return {2, 5, 0.2f, false};  
                case CharacterState::Death:  return {4, 5, 0.2f, false};
                
                default:                     return {0, 5, 0.2f, true};
            }

        case CharacterType::Skeleton:
            switch (state) {
                case CharacterState::Chase:
                case CharacterState::Patrol:
                case CharacterState::Reposition:
                    return AnimDesc{1, 4, 0.2f, true}; // walk

                case CharacterState::Freeze: return {0, 1, 1.0f, true};
                case CharacterState::Idle:   return {0, 1, 1.0f, true};
                case CharacterState::Attack: return {2, 4, 0.2f, false};  // 4 * 0.2 = 0.8s
                case CharacterState::Stagger: return {4, 1, 1.0f, false}; // Use first frame of death anim for 1 second. for all enemies
                case CharacterState::Death:  return {4, 4, 0.2f, false};
                
                default:                     return {0, 1, 1.0f, true};
            }

        case CharacterType::Zombie:
            switch (state) {
                case CharacterState::Chase:
                case CharacterState::Patrol:
                case CharacterState::Reposition:
                    //row, count, frameTime, loop
                    return AnimDesc{1, 5, 0.2f, true}; // walk

                case CharacterState::Freeze: return {0, 1, 1.0f, true};
                case CharacterState::Idle:   return {0, 1, 1.0f, true};
                case CharacterState::Attack: return {2, 4, 0.2f, false};  // 4 * 0.2 = 0.8s
                case CharacterState::Stagger: return {4, 1, 1.0f, false}; // Use first frame of death anim for 1 second. for all enemies
                case CharacterState::Death:  return {4, 5, 0.15f, false};
                
                default:                     return {0, 1, 1.0f, true};
            }

        case CharacterType::Spider:
            switch (state) {
                case CharacterState::Chase:
                case CharacterState::Patrol:
                case CharacterState::Reposition:
                    return AnimDesc{1, 4, 0.2f, true}; // walk

                case CharacterState::Freeze: return {0, 1, 1.0f, true};
                case CharacterState::Idle:   return {0, 1, 1.0f, true};
                case CharacterState::Attack: return {2, 4, 0.2f, false};  // 4 * 0.2 = 0.8s
                case CharacterState::Stagger: return {4, 1, 1.0f, false}; // Use first frame of death anim for 1 second. for all enemies
                case CharacterState::Death:  return {4, 3, 0.5f, false};
                
                default:                     return {0, 1, 1.0f, true};
            }


        case CharacterType::Bat:
            switch (state) {
                case CharacterState::Chase:
                case CharacterState::Patrol:
                case CharacterState::Reposition:
                    if (bloatBat){
                        return AnimDesc{6, 4, 0.2f, true}; // walk
                    }else{
                        return AnimDesc{1, 4, 0.2f, true}; // walk
                    }


                case CharacterState::Freeze: return {0, 1, 1.0f, true};
                case CharacterState::Idle:
                {
                   if (bloatBat){
                        return AnimDesc{6, 4, 0.2, true}; // idle
                   }else{
                        return AnimDesc{0, 5, 0.2f, true};

                   }

                }

                case CharacterState::Attack: return {2, 5, 0.2f, false};  // 4 * 0.2 = 0.8s
                case CharacterState::Stagger: 
                {
                    if (bloatBat){
                        return {5, 0, 1.0f, false};
                    }else{
                        return {4, 1, 1.0f, false}; // Use first frame of death anim for 1 second. for all enemies
                    }
                    
                }
                

                case CharacterState::Death:
                    if (bloatBat){
                        return AnimDesc{5, 5, 0.2, false};
                    }else{
                        return AnimDesc{4, 5, 0.15f, false};
                    }
    
                
                default:                     return {0, 1, 1.0f, true};
            }

            case CharacterType::GiantSpider:
                switch (state) {
                    case CharacterState::Chase:
                    case CharacterState::Patrol:
                    case CharacterState::Reposition:
                        return AnimDesc{1, 4, 0.15f, true};    // Walk

                    case CharacterState::RunAway:
                        return AnimDesc{3, 5, 0.1f, true};   // Run away

                    case CharacterState::Freeze:
                        return AnimDesc{0, 1, 1.0f, true};    // Frozen

                    case CharacterState::Idle:
                        return AnimDesc{0, 5, 0.2f, true};    // Breathing

                    case CharacterState::Attack:
                        return AnimDesc{2, 4, 0.2f, false};   // Wind-up and bite

                    case CharacterState::Stagger:
                        return AnimDesc{4, 1, 0.5f, false};   // First death frame

                    case CharacterState::Death:
                        return AnimDesc{4, 5, 0.2f, false};   // Collapse and curl

                    default:
                        return AnimDesc{0, 5, 0.2f, true};
                }

        case CharacterType::Ghost:
            // fill with whatever you want the ghost to show per state
            switch (state) {
                case CharacterState::Chase:
                case CharacterState::Patrol:
                case CharacterState::Reposition:
                    return AnimDesc{0, 7, 0.12f, true}; // walk
                case CharacterState::Freeze: return {0, 1, 1.0f, true};
                case CharacterState::Idle:   return {0, 7, 0.2f, true};
                case CharacterState::Attack: return {0, 7, 0.12f, false}; //faster
                case CharacterState::Stagger: return {0, 1, 1.0f, false};
                case CharacterState::Death:  return {1, 7, 0.2, false };
                default:                     return {0, 7, 0.2f, true};
            }

        case CharacterType::Captain:
        case CharacterType::Pirate:
          
            switch (state) {
                case CharacterState::Chase:
                case CharacterState::Reposition:
                case CharacterState::Patrol:
                    return AnimDesc{1, 4, 0.2f, true}; // walk

                case CharacterState::Freeze: return      {0, 1, 1.0f, true};
                case CharacterState::Idle:   return      {0, 1, 1.0f, true};
                case CharacterState::Attack: return      {2, 4, 0.2f, false}; // ranged attack = attack
                case CharacterState::MeleeAttack: return {6, 5, 0.12f, false};
                case CharacterState::Stagger: return     {4, 1, 1.0f, false};
                case CharacterState::Death:  return      {4, 3, 0.25f, false };
                default:                     return      {0, 7, 0.2f, false}; //changed to false
            }

        case CharacterType::Wizard:
          
            switch (state) {
                case CharacterState::Chase:
                case CharacterState::Reposition:
                case CharacterState::Patrol:
                    return AnimDesc{1, 4, 0.2f, true}; // walk

                case CharacterState::Freeze: return     {0, 1, 1.0f, true};
                case CharacterState::Idle:   return     {0, 1, 1.0f, true};
                case CharacterState::Attack: return     {2, 4, 0.2f, false}; // ranged attack = attack
                case CharacterState::MeleeAttack: return{6, 5, 0.12f, false};
                case CharacterState::Stagger: return    {4, 1, 1.0f, false};
                case CharacterState::Death:  return     {4, 3, 0.25f, false };
                default:                     return     {0, 7, 0.2f, true};
            }
        
        default:
            return {0, 1, 1.0f, true};
    }
}

// Which states actually use a nav path?
static inline bool StateUsesPath(CharacterState s) {
    switch (s) {
        case CharacterState::Chase:
        case CharacterState::Patrol:
        case CharacterState::Reposition:
            return true;
        default:
            return false;
    }
}

void Character::ChangeState(CharacterState next) {
    if (state == next) return;  // no spam
    state = next;
    stateTimer = 0.0f;

    missileCastRemaining = 0.0f;
    missileBurstTimer = 0.0f;

    if (type == CharacterType::Raptor && state == CharacterState::Chase){
        chaseDuration = GetRandomValue(10, 20);
        playRaptorSounds(); //play a random tweet when switching to chase. 
    }

    if (type == CharacterType::Trex && state == CharacterState::Chase){
        chaseDuration = GetRandomValue(10, 20);
    }

    if (state == CharacterState::Attack && type != CharacterType::Zombie) attackCooldown = 0.0f; //why?

    const AnimDesc a = GetAnimFor(type, state);
    SetAnimation(a.row, a.frames, a.frameTime, a.loop);

}



void Character::SetAnimation(int row, int frames, float speed, bool loop) {

    rowIndex = row;
    maxFrames = frames;
    animationSpeed = speed;
    currentFrame = 0;
    animationTimer = 0;
    animationLoop = loop;


}
