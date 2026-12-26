#include "raylib.h"
#include "bullet.h"
#include "world.h"
#include "dungeonGeneration.h"
#include "sound_manager.h"
#include "resourceManager.h"
#include "raymath.h"
#include "pathfinding.h"
#include "spiderEgg.h"
#include "collisions.h"
#include "miniMap.h"
#include "lighting.h"
#include "utilities.h"
#include "switch_tile.h"
#include "magicMissile.h"
#include "bulletCollisionGeometry.h"
#include "dungeon_props.h"

using BulletCollisionGeometry::Hit;


bool CheckCircleInEntranceDoorColliderXZ(Vector3 p, float radius, const EntranceDoorCollider& c)
{
    if (p.y < c.center.y || p.y > c.center.y + c.height) return false;

    Vector3 forward = Vector3RotateByAxisAngle({0, 0, 1}, {0, 1, 0}, c.rotationY);
    Vector3 right   = Vector3CrossProduct({0, 1, 0}, forward);

    Vector3 rel = {
        p.x - c.center.x,
        0.0f,
        p.z - c.center.z
    };

    float localX = Vector3DotProduct(rel, right);
    float localZ = Vector3DotProduct(rel, forward);

    return fabsf(localX) <= c.halfWidth + radius &&
           fabsf(localZ) <= c.halfDepth + radius;
}

bool CheckCollisionPointBox(Vector3 point, BoundingBox box) {
    return (
        point.x >= box.min.x && point.x <= box.max.x &&
        point.y >= box.min.y && point.y <= box.max.y &&
        point.z >= box.min.z && point.z <= box.max.z
    );
}

// Returns true if we resolved a collision (i.e., boxes overlapped)
bool ResolveBoxBoxCollisionXZ(const BoundingBox& enemyBox, const BoundingBox& wallBox, Vector3& enemyPos)
{
    // Check overlap first
    if (!CheckCollisionBoxes(enemyBox, wallBox))
        return false;

    // Compute centers
    Vector3 eCenter = {
        (enemyBox.min.x + enemyBox.max.x) * 0.5f,
        (enemyBox.min.y + enemyBox.max.y) * 0.5f,
        (enemyBox.min.z + enemyBox.max.z) * 0.5f
    };
    Vector3 wCenter = {
        (wallBox.min.x + wallBox.max.x) * 0.5f,
        (wallBox.min.y + wallBox.max.y) * 0.5f,
        (wallBox.min.z + wallBox.max.z) * 0.5f
    };

    // Half-sizes
    float eHalfX = (enemyBox.max.x - enemyBox.min.x) * 0.5f;
    float eHalfZ = (enemyBox.max.z - enemyBox.min.z) * 0.5f;

    float wHalfX = (wallBox.max.x - wallBox.min.x) * 0.5f;
    float wHalfZ = (wallBox.max.z - wallBox.min.z) * 0.5f;

    // Delta between centers
    float dx = eCenter.x - wCenter.x;
    float dz = eCenter.z - wCenter.z;

    // Penetration depths on X and Z
    float penX = (eHalfX + wHalfX) - fabsf(dx);
    float penZ = (eHalfZ + wHalfZ) - fabsf(dz);

    // Push out along the smaller penetration axis
    if (penX < penZ)
    {
        float signX = (dx < 0) ? -1.0f : 1.0f;
        enemyPos.x += signX * penX;
    }
    else
    {
        float signZ = (dz < 0) ? -1.0f : 1.0f;
        enemyPos.z += signZ * penZ;
    }

    return true;
}

void ResolveCircleEntranceDoorCollision(Vector3& playerPos, float radius, const EntranceDoorCollider& c)
{
    if (playerPos.y < c.center.y || playerPos.y > c.center.y + c.height) return;

    Vector3 forward = Vector3RotateByAxisAngle({0, 0, 1}, {0, 1, 0}, c.rotationY);
    Vector3 right   = Vector3CrossProduct({0, 1, 0}, forward);

    Vector3 rel = {
        playerPos.x - c.center.x,
        0.0f,
        playerPos.z - c.center.z
    };

    float localX = Vector3DotProduct(rel, right);
    float localZ = Vector3DotProduct(rel, forward);

    float expandedHalfWidth = c.halfWidth + radius;
    float expandedHalfDepth = c.halfDepth + radius;

    if (fabsf(localX) > expandedHalfWidth ||
        fabsf(localZ) > expandedHalfDepth)
    {
        return;
    }

    float pushX = expandedHalfWidth - fabsf(localX);
    float pushZ = expandedHalfDepth - fabsf(localZ);

    Vector3 push = {0, 0, 0};

    if (pushX < pushZ)
    {
        float sign = (localX >= 0.0f) ? 1.0f : -1.0f;
        push = Vector3Scale(right, pushX * sign);
    }
    else
    {
        float sign = (localZ >= 0.0f) ? 1.0f : -1.0f;
        push = Vector3Scale(forward, pushZ * sign);
    }

    playerPos.x += push.x;
    playerPos.z += push.z;
}


void ResolveBoxSphereCollision(const BoundingBox& box, Vector3& position, float radius) {
    // Clamp player position to the inside of the box
    float closestX = Clamp(position.x, box.min.x, box.max.x);
    float closestY = Clamp(position.y, box.min.y, box.max.y);
    float closestZ = Clamp(position.z, box.min.z, box.max.z);

    Vector3 closestPoint = { closestX, closestY, closestZ };
    Vector3 pushDir = Vector3Subtract(position, closestPoint);
    float distance = Vector3Length(pushDir);

    if (distance == 0.0f) {
        // If player is exactly on the box surface, push arbitrarily
        pushDir = {1.0f, 0.0f, 0.0f};
        distance = 0.001f;
    }

    float overlap = radius - distance;
    if (overlap > 0.0f) {
        Vector3 correction = Vector3Scale(Vector3Normalize(pushDir), overlap);
        position = Vector3Add(position, correction);
    }
}

Vector3 ComputeOverlapVector(BoundingBox a, BoundingBox b) {
    float xOverlap = fmin(a.max.x, b.max.x) - fmax(a.min.x, b.min.x);
    float yOverlap = fmin(a.max.y, b.max.y) - fmax(a.min.y, b.min.y);
    float zOverlap = fmin(a.max.z, b.max.z) - fmax(a.min.z, b.min.z);

    if (xOverlap <= 0 || yOverlap <= 0 || zOverlap <= 0) {
        return {0, 0, 0}; // No collision
    }

    float minOverlap = xOverlap;
    Vector3 axis = {1, 0, 0};
    if (yOverlap < minOverlap) {
        minOverlap = yOverlap;
        axis = {0, 1, 0};
    }
    if (zOverlap < minOverlap) {
        minOverlap = zOverlap;
        axis = {0, 0, 1};
    }

    // Get direction from a to b to know which way to push
    Vector3 direction = Vector3Normalize(Vector3Subtract(b.min, a.min));
    float sign = (Vector3DotProduct(axis, direction) >= 0) ? 1.0f : -1.0f;

    return Vector3Scale(axis, minOverlap * sign);
}


void ResolvePlayerEnemyMutualCollision(Character* enemy, Player* player) {
    BoundingBox enemyBox = enemy->GetBoundingBox();
    BoundingBox playerBox = player->GetBoundingBox();

    Vector3 overlap = ComputeOverlapVector(enemyBox, playerBox);
    if (Vector3Length(overlap) > 0) {
        Vector3 correction = Vector3Scale(overlap, 0.5f);
        enemy->position = Vector3Subtract(enemy->position, correction);
        player->position = Vector3Add(player->position, correction);
    }
}

static void ResolveWalkableBoxCollision(const BoundingBox& bounds)
{
    float topY = bounds.max.y;
    float feetY = player.position.y - player.height * 0.5f;

    constexpr float tolerance = 2.0f;

    // Find closest point on box in XZ.
    float closestX = Clamp(player.position.x,
                           bounds.min.x, bounds.max.x);

    float closestZ = Clamp(player.position.z,
                           bounds.min.z, bounds.max.z);

    float dx = player.position.x - closestX;
    float dz = player.position.z - closestZ;

    bool overBox =
        dx * dx + dz * dz < player.radius * player.radius;

    if (!overBox) return;

    // Landing on or standing on the box.
    if (player.previousFeetY >= topY - tolerance &&
        feetY <= topY + tolerance &&
        player.velocity.y <= 0.0f)
    {
        player.position.y = topY + player.height * 0.5f;
        player.velocity.y = 0.0f;
        player.grounded = true;
        player.groundY = topY;
    }
    // Colliding with the side of the box.
    else if (feetY < topY - tolerance &&
             player.position.y + player.height * 0.5f > bounds.min.y)
    {
        Vector3 horizontalPos = player.position;
        horizontalPos.y = bounds.min.y;

        ResolveBoxSphereCollision(
            bounds,
            horizontalPos,
            player.radius
        );

        player.position.x = horizontalPos.x;
        player.position.z = horizontalPos.z;
    }
}




void SwitchCollision()
{
    for (SwitchTile& st : switches)
    {
        const bool pressedNow =
            IsSwitchPressed(st, player, boxes);

        // -------------------------
        // ON ENTER (one-shot)
        // -------------------------
        if (st.mode == TriggerMode::OnEnter)
        {
            if (!st.triggered && pressedNow)
            {
                st.triggered = true;
                ActivateSwitch(st);
            }
        }

        // -------------------------
        // WHILE HELD
        // -------------------------
        else if (st.mode == TriggerMode::WhileHeld)
        {
            // newly pressed
            if (!st.triggered && pressedNow)
            {
                
                st.triggered = true;
                ActivateSwitch(st);
            }
            // just released
            else if (st.triggered && !pressedNow)
            {
                
                st.triggered = false;
                DeactivateSwitch(st);
            }
        }
    }
}


void launcherCollision(){
    for (LauncherTrap& launcher : launchers){
        if (CheckCollisionBoxSphere(launcher.bounds, player.position, player.radius)){
            ResolveBoxSphereCollision(launcher.bounds, player.position, player.radius);
        }
    }
}

void DungeonBoxCollision()
{
    for (Box& box : boxes)
    {
        ResolveWalkableBoxCollision(box.bounds);
    }
}


void SpiderWebCollision(){
    for (SpiderWebInstance& web : spiderWebs){
        if (!web.destroyed && CheckCollisionBoxSphere(web.bounds, player.position, player.radius)){
            ResolveBoxSphereCollision(web.bounds, player.position, player.radius);
        }
    }
}

void SpiderEggCollision(){
    for (SpiderEgg& egg: eggs){
        if (egg.state != SpiderEggState::Destroyed && CheckCollisionBoxSphere(egg.collider, player.position, player.radius)){
            ResolveBoxSphereCollision(egg.collider, player.position, player.radius);
        }
    }
}

bool DoorBlocksPlayer(const Door& door, Vector3 playerPos, float playerRadius)
{
    if (door.isOpen) return false;

    if (door.useEntranceCollider)
    {
        return CheckCircleInEntranceDoorColliderXZ(
            playerPos,
            playerRadius,
            door.entranceCollider
        );
    }

    return CheckCollisionBoxSphere(
        door.collider,
        playerPos,
        playerRadius
    );
}


void DoorCollision(){
    for (Door& door : doors){//player collision
        if (door.isOpen) continue;

        if (door.useEntranceCollider)
        {
            ResolveCircleEntranceDoorCollision(
                player.position,
                player.radius,
                door.entranceCollider
            );
        }
        else
        {
            if (CheckCollisionBoxSphere(door.collider, player.position, player.radius))
            {
                ResolveBoxSphereCollision(
                    door.collider,
                    player.position,
                    player.radius
                );
            }
        }


        for (Character* enemy : enemyPtrs){ //enemy collilsion 
            if (!door.isOpen && CheckCollisionBoxSphere(door.collider, enemy->position, enemy->radius)){
                ResolveBoxSphereCollision(door.collider, enemy->position, enemy->radius);
            }
        }
        
        //door side colliders
        for (BoundingBox& side : door.sideColliders){
            if (door.isOpen && CheckCollisionBoxSphere(side, player.position, 100)){
                ResolveBoxSphereCollision(side, player.position, 100);
            }

            for (Character* enemy : enemyPtrs){
                if ((door.isOpen || door.window) && CheckCollisionBoxSphere(side, enemy->position, enemy->radius)){
                    ResolveBoxSphereCollision(side, enemy->position, enemy->radius);
                }
            }
        }

    }
}

void WallCollision(){

    for (int i = 0; i < (int)wallRunColliders.size(); ++i) {
        if (!wallRunColliders[i].enabled) continue;
        // draw wallInstances[i] and use wallRunColliders[i].bounds for collision
        WallRun& run = wallRunColliders[i];
        if (CheckCollisionBoxSphere(run.bounds, player.position, player.radius)) { //player wall collision
            ResolveBoxSphereCollision(run.bounds, player.position, player.radius);
        }


    }

    for (WindowCollider& wc : windowColliders) {
        if (CheckCollisionBoxSphere(wc.bounds, player.position, player.radius)) {
            ResolveBoxSphereCollision(wc.bounds, player.position, player.radius);
        }
    }

    for (InvisibleWall& iw : invisibleWalls){ //not fully implemented. 
        //if (!iw.enabled) continue;

        if (CheckCollisionBoxSphere(iw.tileBounds, player.position, player.radius)) { //player wall collision
            ResolveBoxSphereCollision(iw.tileBounds, player.position, player.radius);
        }

    }


    for (Character* enemy : enemyPtrs)
    {
        if (!enemy) continue;
        if (enemy->type != CharacterType::Bug) continue; //only bugs collide with walls. 

        for (const WallRun& run : wallRunColliders)
        {
            if (CheckCollisionBoxSphere(run.bounds, enemy->position, enemy->radius))
            {
                ResolveBoxSphereCollision(run.bounds, enemy->position, enemy->radius);
            }
        }
    }
}

void pillarCollision()
{
    for (const PillarInstance& pillar : pillars)
    {
        ResolveWalkableBoxCollision(pillar.bounds);

        for (Character* enemy : enemyPtrs)
        {
            ResolveBoxSphereCollision(
                pillar.bounds, enemy->position, enemy->radius
            );
        }
    }
}

void barrelCollision()
{
    for (const BarrelInstance& barrel : barrelInstances)
    {
        if (barrel.destroyed) continue;

        ResolveWalkableBoxCollision(barrel.bounds);

        for (Character* enemy : enemyPtrs)
        {
            ResolveBoxSphereCollision(
                barrel.bounds, enemy->position, enemy->radius
            );
        }
    }
}

void DungeonPropCollision()
{
    constexpr float halfSize = 60.0f;

    for (const DungeonProp& prop : gDungeonProps)
    {
        if (!prop.active || !prop.hasCollision) continue;

        const Vector3& pos = prop.position;

        BoundingBox bounds = {
            {
                pos.x - halfSize,
                pos.y,
                pos.z - halfSize
            },
            {
                pos.x + halfSize,
                pos.y + halfSize * 2.0f,
                pos.z + halfSize
            }
        };

        ResolveWalkableBoxCollision(bounds);
    }
}

void ChestCollision(){
    for (const ChestInstance& chest : chestInstances){
        ResolveBoxSphereCollision(chest.bounds, player.position, player.radius);
        for (Character* enemy : enemyPtrs){
            ResolveBoxSphereCollision(chest.bounds, enemy->position, enemy->radius);
        }
    }
}

void HandleEnemyPlayerCollision(Player* player) {
    for (Character* enemy : enemyPtrs) {
        if (enemy->isDead) continue;
        if (CheckCollisionBoxes(enemy->GetBoundingBox(), player->GetBoundingBox())) {
            ResolvePlayerEnemyMutualCollision(enemy, player);
        }
    }
}

void EnemyWallCollision(){

    //NO enemy/wall collision, just makes them get stuck sometimes. Enemy natually can't move through walls because of pathfinding. 
    // for (Character* enemy : enemyPtrs) {
    //     if (enemy->isDead) continue;
    //     for (auto& wall : wallRunColliders){
    //         if (CheckCollisionBoxes(enemy->GetBoundingBox(), wall.bounds)){
    //             ResolveBoxSphereCollision(wall.bounds, enemy->position, 30);
    //         }
    //     }
    // }
}

bool CheckMeleeVolumeCollision(const MeleeHitVolume& volume, const BoundingBox& targetBox)
{
    if (!volume.active)
        return false;

    for (const BoundingBox& box : volume.boxes)
    {
        if (CheckCollisionBoxes(box, targetBox))
            return true;
    }

    return false;
}


void HandleMeleeHitboxCollision(Camera& camera) {
    (void) camera;
    float qDamage = player.quadDamage ? 4.0f : 1.0f;
    bool swordActive = (player.activeWeapon == WeaponType::Sword && meleeWeapon.hitboxActive);
    bool staffActive = (player.activeWeapon == WeaponType::MagicStaff && magicStaff.hitboxActive);
    if (!swordActive && !staffActive) return;
    //we never check if meleeHitbox is active, this could result in telefragging anything on top of playerpos, enemy bounding boxes prevent this
    for (BarrelInstance& barrel : barrelInstances){
        if (barrel.destroyed) continue;
        int tileX = GetDungeonImageX(barrel.position.x, tileSize, dungeonWidth);
        int tileY = GetDungeonImageY(barrel.position.z, tileSize, dungeonHeight);

        if (CheckMeleeVolumeCollision(player.meleeVolume, barrel.bounds)){
            barrel.destroyed = true;
            walkable[tileX][tileY] = true; //tile is now walkable for enemies
            walkableBat[tileX][tileY] = true;
            SoundManager::GetInstance().Play("barrelBreak");
            if (barrel.containsPotion) {
                Vector3 pos = {barrel.position.x, barrel.position.y + 100, barrel.position.z};
                collectables.push_back(Collectable(CollectableType::HealthPotion, pos, R.GetTexture("healthPotTexture"), 40));

            }

            if (barrel.containsGold) {
                Vector3 pos = TileToWorld(tileX, tileY, tileSize, floorHeight + 100.0f);//{barrel.position.x, barrel.position.y + 100, barrel.position.z};
                DropGold(pos, 1, 0);
                // int gvalue = GetRandomValue(1, 100);
                // Collectable gold = Collectable(CollectableType::Gold, pos, R.GetTexture("coinTexture"), 15);
                // gold.value = gvalue;
                // collectables.push_back(gold);

            }

            if (barrel.containsMana) {
                Vector3 pos = {barrel.position.x, barrel.position.y + 100, barrel.position.z};
                Collectable manaPot = Collectable(CollectableType::ManaPotion, pos, R.GetTexture("manaPotion"), 40);
                collectables.push_back(manaPot);

            }

        }
    }

    for (Character* enemy : enemyPtrs){ //iterate all enemyPtrs
        if (enemy->isDead) continue;


        if (CheckMeleeVolumeCollision(player.meleeVolume, enemy->GetBoundingBox()) && enemy->lastAttackid != player.attackId){

            if (swordActive){
                meleeWeapon.hitboxActive = false;
                enemy->lastAttackid = player.attackId;
                enemy->TakeDamage(meleeWeapon.GetCurrentDamage() * qDamage);
                SoundManager::GetInstance().Play("swordHit");

                if (enemy->type != CharacterType::Skeleton && enemy->type != CharacterType::Ghost){ //skeles and ghosts dont bleed.  
                    if (enemy->currentHealth <= 0){
                        meleeWeapon.model.materials[3].maps[MATERIAL_MAP_DIFFUSE].texture = R.GetTexture("swordBloody");
                    } 
                }

            }else if (staffActive){
                magicStaff.hitboxActive = false;
                enemy->lastAttackid = player.attackId; //only apply damage once per swing. player.attackId is incremented every swing
                enemy->TakeDamage(50 * qDamage); //staff and sword both do 50. maybe staff should do less.
                SoundManager::GetInstance().Play("staffHit"); 
            }
        

        }
    }

    for (SpiderWebInstance& web : spiderWebs){
        if (!web.destroyed && CheckMeleeVolumeCollision(player.meleeVolume, web.bounds)){
            web.destroyed = true;

            //play a sound
        }
    }

    for (SpiderEgg& egg : eggs){
        if (CheckMeleeVolumeCollision(player.meleeVolume, egg.collider) && egg.state != SpiderEggState::Destroyed){
            if (egg.lastAttackId != player.attackId){ //each melee attack as a unique id incremented each swing. 
                egg.lastAttackId = player.attackId;// a more robust way a limiting damage once per swing. Consider using this for enemies
                DamageSpiderEgg(egg, 50.0f, player.position);
            } 
        }
    }


}

// Pick nearest face normal of an AABB at the impact point.
// Assumes p is inside or very near the box.
static inline Vector3 AABBHitNormal(const BoundingBox& box, const Vector3& p)
{
    float dxMin = fabsf(p.x - box.min.x);
    float dxMax = fabsf(box.max.x - p.x);
    float dyMin = fabsf(p.y - box.min.y);
    float dyMax = fabsf(box.max.y - p.y);
    float dzMin = fabsf(p.z - box.min.z);
    float dzMax = fabsf(box.max.z - p.z);

    // Start with +X face as best
    float best = dxMin;
    Vector3 n = { -1, 0, 0 };

    if (dxMax < best) { best = dxMax; n = {  1, 0, 0 }; }
    if (dyMin < best) { best = dyMin; n = {  0,-1, 0 }; }
    if (dyMax < best) { best = dyMax; n = {  0, 1, 0 }; }
    if (dzMin < best) { best = dzMin; n = {  0, 0,-1 }; }
    if (dzMax < best) { /*best = dzMax;*/ n = {  0, 0, 1 }; }

    return n; // already unit for axis-aligned faces
}

void BulletParticleBounce(Bullet& b, Color c){
    (void) c;

    //particleSystem.EmitBurst(b.position, 30, ParticleType::Smoke);
    particleSystem.EmitBlood(b.position, 30, DARKBROWN); //The ground bleeds brown...
    b.exploded = true;
    b.alive = false;
}

bool TryBulletRicochet(Bullet& b, Vector3 n, float damp, float minSpeed, float headOnCosThreshold)
{
    //returns true if ricochet was succesful and bullet survived. 

    // Normalize inputs
    n = Vector3Normalize(n);

    Vector3 v = b.velocity;
    float speed = Vector3Length(v);
    if (speed < minSpeed) return false; // too slow to matter

    Vector3 vNorm = Vector3Scale(v, 1.0f / speed);

    // If hit is too head-on, don't ricochet
    float cosAngle = fabsf(Vector3DotProduct(vNorm, n)); // 1=head-on, 0=grazing
    if (cosAngle > headOnCosThreshold){
        return false;
    } 

    // Apply probability: e.g. only 50% of eligible hits actually bounce.
    if (GetRandomValue(1, 100) > 50) {
        return false; // 50% just die
    }


    // Reflect velocity: v' = v - 2*dot(v,n)*n
    float d = Vector3DotProduct(v, n);
    Vector3 reflected = Vector3Subtract(v, Vector3Scale(n, 2.0f * d));

    // Damp energy
    reflected = Vector3Scale(reflected, damp);

    // Apply new velocity
    b.velocity = reflected;

    // Push bullet out of the wall a bit to avoid immediate re-collision
    b.position = Vector3Add(b.position, Vector3Scale(n, 2.0f));

    return true;
}

void DamageSpiderEggsAlongBolt(Vector3 start, Vector3 end, float damage)
{
    float distance = Vector3Distance(start, end);
    int steps = std::max(1, static_cast<int>(ceilf(distance / 10.0f)));
    const float radius = 10.0f;

    for (SpiderEgg& egg : eggs) {
        if (egg.state == SpiderEggState::Destroyed)
            continue;

        for (int i = 0; i <= steps; ++i) {
            float t = static_cast<float>(i) / steps;
            Vector3 position = Vector3Lerp(start, end, t);

            if (CheckCollisionBoxSphere(egg.collider, position, radius)) {
                DamageSpiderEgg(egg, damage, start);
                break;
            }
        }
    }
}

bool DamageSpiderEggAtCollision(Vector3 position, float radius, float damage, Vector3 damageSource)
{
    for (SpiderEgg& egg : eggs)
    {
        if (egg.state == SpiderEggState::Destroyed)
            continue;

        if (!CheckCollisionBoxSphere(
                egg.collider,
                position,
                radius))
        {
            continue;
        }

        DamageSpiderEgg(
            egg,
            damage,
            damageSource
        );

        return true;
    }

    return false;
}



bool DestroySpiderWebAtCollision(Vector3 position, float radius)
{
    for (SpiderWebInstance& web : spiderWebs)
    {
        if (web.destroyed)
            continue;

        if (!CheckCollisionBoxSphere(
                web.bounds,
                position,
                radius))
        {
            continue;
        }

        web.destroyed = true;
        return true;
    }

    return false;
}

bool DestroyBarrelAtCollision(Vector3 position, float radius)
{
    for (BarrelInstance& barrel : barrelInstances)
    {
        if (barrel.destroyed)
            continue;

        if (!CheckCollisionBoxSphere(barrel.bounds, position, radius))
            continue;

        barrel.destroyed = true;

        int tileX = GetDungeonImageX(
            barrel.position.x,
            tileSize,
            dungeonWidth
        );

        int tileY = GetDungeonImageY(
            barrel.position.z,
            tileSize,
            dungeonHeight
        );

        if (tileX >= 0 && tileX < dungeonWidth &&
            tileY >= 0 && tileY < dungeonHeight)
        {
            walkable[tileX][tileY] = true;
            walkableBat[tileX][tileY] = true;
        }

        SoundManager::GetInstance().Play("barrelBreak");

        Vector3 dropPos{
            barrel.position.x,
            barrel.position.y + 100.0f,
            barrel.position.z
        };

        if (barrel.containsPotion)
        {
            Collectable c = {
                CollectableType::HealthPotion,
                dropPos,
                R.GetTexture("healthPotTexture"),
                40
            };

            c.baseY = dropPos.y;
            collectables.emplace_back(c);
        }
        else if (barrel.containsMana)
        {
            Collectable c = {
                CollectableType::ManaPotion,
                dropPos,
                R.GetTexture("manaPotion"),
                40
            };

            c.baseY = dropPos.y;
            collectables.emplace_back(c);
        }
        else if (barrel.containsGold)
        {
            Vector3 dropOrigin = GetDungeonWorldPos(
                tileX, tileY, tileSize, barrel.position.y+100.0f);

            DropGold(dropOrigin, 1, 0);

        }

        return true;
    }

    return false;
}

Vector3 ClipLightningToWorld(Vector3 origin, Vector3 targetPoint)
{

    const float distance = Vector3Distance(origin, targetPoint);
    if (distance < 0.001f)
        return origin;

    float stopT = 1.0f;

    if (isDungeon)
    {
        for (const auto& wall : wallRunColliders)
        {
            Hit hit{};
            if (BulletCollisionGeometry::SweepBox(
                    origin, targetPoint, wall.bounds, 0.0f, hit) &&
                hit.t >= 0.0f && hit.t < stopT)
            {
                stopT = hit.t;
            }
        }
    }

    if (stopT <= 0.0f)
        return origin;

    const Vector3 clippedTarget = Vector3Lerp(origin, targetPoint, stopT);
    constexpr float stepSize = 10.0f;
    const int steps = static_cast<int>(ceilf(distance * stopT / stepSize));

    Vector3 previous = origin;

    for (int i = 1; i <= steps; ++i) {
        float t = static_cast<float>(i) / steps;
        Vector3 next = Vector3Lerp(origin, clippedTarget, t);
        

        if (isDungeon) {

            if (drawCeiling && next.y >= ceilingHeight)
                return previous;

            int tx = GetDungeonImageX(next.x, tileSize, dungeonWidth);
            int ty = GetDungeonImageY(next.z, tileSize, dungeonWidth);

            if (tx < 0 || ty < 0 || tx >= dungeonWidth || ty >= dungeonWidth)
                return previous;

            int index = Idx(tx, ty);

            if (index < 0 ||
                static_cast<size_t>(index) >= lavaMask.size() ||
                static_cast<size_t>(index) >= voidMask.size())
                return previous;

            float floorY = floorHeight + 20.0f;

            if (voidMask[index] == 1)
                floorY = -1000.0f;
            else if (lavaMask[index] == 1)
                floorY = floorHeight - lavaOffsetY;

            if (next.y <= floorY)
                return previous;
        }
        else {
            float terrainY = GetHeightAtWorldPosition(next, heightmap, terrainScale);

            if (next.y <= terrainY)
                return previous;
        }

        previous = next;
    }

    return clippedTarget;
}

bool HandleBarrelHitsForMagicMissile(MagicMissile& missile)
{
    if (DestroyBarrelAtCollision(
            missile.position,
            missile.collisionRadius))
    {
        missile.DestroyOnImpact(missile.position);
        return true;
    }

    return false;
}


bool HandleBarrelHitsForBullet(Bullet& b, Camera& camera)
{
    if (!DestroyBarrelAtCollision(b.GetPosition(), b.GetRadius()))
        return false;

    if (b.type == BulletType::Fireball ||
        b.type == BulletType::Iceball)
    {
        b.Explode(camera);
    }
    else if (b.type == BulletType::Bolt)
    {
        // Bolts penetrate barrels.
        b.exploded = true;
    }
    else
    {
        // Problem: we no longer have the barrel bounds here
        // if we want the ricochet normal.
    }

    return true;
}

bool CheckTreeCollision(const TreeInstance& tree, const Vector3& playerPos) {
    //Tree player collision
    Vector3 treeBase = {
        tree.position.x + tree.xOffset,
        tree.position.y + tree.yOffset,
        tree.position.z + tree.zOffset
    };

    float dx = playerPos.x - treeBase.x;
    float dz = playerPos.z - treeBase.z;
    float horizontalDistSq = dx * dx + dz * dz;

    if (horizontalDistSq < tree.colliderRadius * tree.colliderRadius &&
        playerPos.y >= treeBase.y &&
        playerPos.y <= treeBase.y + tree.colliderHeight) {
        return true;
    }

    return false;
}

void ResolveTreeCollision(const TreeInstance& tree, Vector3& playerPos) {
    Vector3 treeBase = {
        tree.position.x + tree.xOffset,
        tree.position.y + tree.yOffset,
        tree.position.z + tree.zOffset
    };

    float dx = playerPos.x - treeBase.x;
    float dz = playerPos.z - treeBase.z;
    float distSq = dx * dx + dz * dz;

    float radius = tree.colliderRadius;
    if (distSq < radius * radius) {
        float dist = sqrtf(distSq);
        float overlap = radius - dist;

        if (dist > 0.01f) {
            dx /= dist;
            dz /= dist;
            playerPos.x += dx * overlap;
            playerPos.z += dz * overlap;
        }
    }
}




void TreeCollision(){

    for (TreeInstance& tree : trees) {
        if (Vector3DistanceSqr(tree.position, player.position) < 500 * 500) { //check a smaller area not the whole map. 
            if (CheckTreeCollision(tree, player.position)) {
                ResolveTreeCollision(tree, player.position);
            }
        }
    }

    for (Character* enemy : enemyPtrs){
        for (TreeInstance& tree : trees) {
            if (Vector3DistanceSqr(tree.position, enemy->position) < 500*500) {
                if (CheckTreeCollision(tree, enemy->position)) {
                    ResolveTreeCollision(tree, enemy->position);
                    
                }
            }
        }

    }


}



void HandleDoorInteraction(Camera& camera)
{
    (void)camera;
    const bool interactPressed =
        IsKeyPressed(KEY_E) ||
        (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT));

    if (!interactPressed) return;
    if (player.isCarrying) return;

    for (int i = 0; i < (int)doors.size(); ++i)
    {
        float dist = Vector3Distance(doors[i].position, player.position);
        if (dist >= 250.0f) continue;

        bool facingDoor = IsFacingTarget2D(player.position, player.forward, doors[i].position, 0.45f);
        if (!facingDoor) continue;

        // Event locked
        if (doors[i].eventLocked) //not even skeleton key can open event lock
        {
            SoundManager::GetInstance().Play("lockedDoor");
            return;
        }

        // Locked + key check
        if (doors[i].isLocked)
        {
            bool hasKey = false;
            if (doors[i].requiredKey == KeyType::Gold)   hasKey = player.hasGoldKey;
            if (doors[i].requiredKey == KeyType::Silver) hasKey = player.hasSilverKey;
            if (player.hasSkeletonKey)                   hasKey = true;

            if (!hasKey)
            {
                SoundManager::GetInstance().Play("lockedDoor");
                return;
            }

            doors[i].isLocked = false;
            SoundManager::GetInstance().Play("unlock");
        }

        // Level transition doors should NOT use the delayed open; they fade/load immediately.
        DoorType type = doors[i].doorType;
        if (type == DoorType::GoToNext || type == DoorType::ExitToPrevious)
        {
            previousLevelIndex = levelIndex;
            pendingLevelIndex = doors[i].linkedLevelIndex;

            // Guarantee a complete raft upon finishing Dungeon16.
            if (CurrentLevelIs("Dungeon16") && pendingLevelIndex == 0)
            {
                raft.AddBody();
                raft.AddMast();
                raft.AddSail();
            }
            
            StartFadeOutToLevel(pendingLevelIndex);

            isLoadingLevel = true;
            currentGameState = GameState::LoadingLevel;

            return;
        }

        // Normal toggle door (delayed)
        const bool targetOpen = !doors[i].isOpen;
        ScheduleDoorAction(i, targetOpen);

        return; // only one door per press
    }
}


void UpdateCollisions(Camera& camera){
    //CheckBulletHits(camera); //bullet collision
    HandleBulletCollisions(camera);
    TreeCollision(); //player and raptor vs tree
    WallCollision();
    EnemyWallCollision();
    DoorCollision();
    SpiderWebCollision();
    barrelCollision();
    DungeonPropCollision();
    ChestCollision();
    HandleEnemyPlayerCollision(&player);
    pillarCollision();
    launcherCollision();
    HandleMeleeHitboxCollision(camera);
    SpiderEggCollision();
    SwitchCollision();
    DungeonBoxCollision();
}


