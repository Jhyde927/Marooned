#include "player.h"
#include "raymath.h"
#include "world.h"
#include <iostream>
#include "resourceManager.h"
#include "input.h"
#include "boat.h"
#include "rlgl.h"
#include "sound_manager.h"
#include "inventory.h"
#include "input.h"
#include "weapon.h"
#include "camera_system.h"
#include "array"
#include "utilities.h"
#include "pathfinding.h"
#include "box.h"
#include "utilities.h"
#include "debug_console.h"
#include "shaderSetup.h"
#include <algorithm>

Weapon weapon;
MeleeWeapon meleeWeapon;
MagicStaff magicStaff;
Crossbow crossbow;


//Refactor this whole mess at some point. 
void InitPlayer(Player& player, Vector3 startPosition) {
    auto& levels = GetActiveLevels();

    player.position = startPosition;
    player.startPosition = startPosition;

    player.startRotationY = levels[levelIndex].startingRotationY; //save facing direction as well. 
    player.rotation.y = player.startRotationY;

    player.rotation.x = 0.0f;

    float yaw = player.rotation.y * DEG2RAD;
    float pitch = player.rotation.x * DEG2RAD;

    player.lookForward = Vector3Normalize({
        cosf(pitch) * sinf(yaw),
        sinf(pitch),
        cosf(pitch) * cosf(yaw)
    });

    player.forward = Vector3Normalize({
        sinf(yaw),
        0.0f,
        cosf(yaw)
    });

    player.velocity = {0, 0, 0};
    player.grounded = false;
    player.groundY = 0.0;

    InitBlunderbuss(weapon);
    InitSword(meleeWeapon);
    InitMagicStaff(magicStaff);
    InitCrossbow();
    

    player.inventory.SetupItemTextures();
    playerInit = true;

    if (first){
         // player first starting position uses first as well
        player.inventory.AddItem("HealthPotion");
    
    }

    
}

const char* WeaponTypeToString(WeaponType weapon) {
    switch (weapon) {
        case WeaponType::Blunderbuss: return "Blunderbuss";
        case WeaponType::Sword:       return "Sword";
        case WeaponType::MagicStaff:  return "Magic Staff";
        case WeaponType::Crossbow:    return "Crossbow";
        case WeaponType::None:        return "None";
        default:                      return "Unknown";
    }
}

static inline Vector3 FootSample(const Player& p, float offX, float offZ)
{
    Vector3 s = p.position;
    s.y = player.position.y - player.height / 2.0f; //feet position
    s.x += offX;
    s.z += offZ;
    // y not needed for tile lookup; keep it for completeness
    return s;
}

void RemoveCarriedBox(Player& player, std::vector<Box>& boxes)
{
    if (!player.carriedBox) return;

    for (size_t i = 0; i < boxes.size(); ++i)
    {
        if (&boxes[i] == player.carriedBox)
        {
            boxes.erase(boxes.begin() + i);
            player.carriedBox = nullptr;
            player.isCarrying = false;
            return;
        }
    }

    // fallback in case pointer was already bad somehow
    player.carriedBox = nullptr;
    player.isCarrying = false;
}

void Player::SpawnBoxInHand(Player& player, Vector3 pilePosition){

    if (IsFacingTarget2D(player.position, player.forward, pilePosition, 0.45)){
        Box box = {BoxType::CannonBall, pilePosition};
        box.state = BoxState::OnGround;
        boxes.push_back(box);
        //Player will automatically pick up the ball, because we spawn it in front of him when he's pressing E.
    }
}

void UpdateBoxInteraction(Player& player, float deltaTime)
{
    (void)deltaTime;
    player.showWeapon = player.isCarrying ? false : true;

    // 1) Read input ONCE
    const bool ePressed = IsKeyPressed(KEY_E);

    // Clear intents each frame (so they're edge-triggered)
    player.interactPressed = false;
    player.dropPressed     = false;

    // 2) If carrying: only update the carried box
    if (player.isCarrying && player.carriedBox)
    {
        //if the player falls into void carrying a box. The box teleports to it's saved starting position. 

        if (player.isFallingIntoVoid && player.position.y < floorHeight - 500.0f){
                player.carriedBox->DropToTileCenter(player.carriedBox->startPosition);
            }


        
        if (ePressed) player.dropPressed = true;
        if (player.dying && player.isCarrying) player.dropPressed = true;



        // Compute the tile center you want to drop onto (your grid math)
        Vector2 tilePos = WorldToImageCoords(player.carriedBox->position);
        Vector3 dropTileCenter = GetDungeonWorldPos(tilePos.x, tilePos.y, tileSize, floorHeight);

        player.carriedBox->Update(
            GetFrameTime(),
            player.position,
            player.forward,      // however you store it
            player.rotation,
            player.interactPressed,               // interactPressed (not needed if you use dropPressed)
            player.dropPressed,
            dropTileCenter
        );

        // If box dropped, clear carry state (you can also detect via box->state)
        if (player.carriedBox->state == BoxState::OnGround)
        {
            player.isCarrying = false;
            player.carriedBox = nullptr;
        }

        return; // important: don't also try to pick up another box this frame
    }

    // 3) Not carrying: find ONE target box (closest in pickup radius)
    Box* best = nullptr;
    float bestDistSq = 1e30f;

    for (Box& box : boxes)
    {
        if (!box.CanPickup(player.position)) continue;

        float dSq = Vector3DistanceSqr(player.position, box.position);
        if (dSq < bestDistSq)
        {
            bestDistSq  = dSq;
            best        = &box;
            player.boxHint = true; //tell hint manager to show hint text on first box interaction
        }
    }

    if (!best) return;

    // 4) Attempt pickup ONLY if E pressed
    if (ePressed)
    {
        player.interactPressed = true;

        // You can either call Pickup() directly...
        if (IsFacingTarget2D(player.position, player.forward, best->position, 0.45)){
            best->Pickup();
        }


        // ...or call best->Update(...) with interactPressed=true if you prefer.
        // (If you do that, don't also call Pickup() here.)

        player.isCarrying = true;
        player.carriedBox = best;
    }
}


void UpdatePlayerGrapple(Player& player, float dt)
{
    //try making player not grounded when grappling. shouldn't matter that code doesn't run. 
    if (player.state != PlayerState::Grappling) return;

    player.harpoonLifeTimer = (player.harpoonLifeTimer > 0.0f)
        ? (player.harpoonLifeTimer - dt)
        : 0.0f;

    if (player.harpoonLifeTimer <= 0.0f)
    {
        player.state = PlayerState::Normal;
        return;
    }

    // --- XZ-only chase ---
    // float keepY = player.position.y; // preserve current vertical

    Vector3 target = player.grappleTarget;
    // target.y = keepY;                // force same Y

    float dist = DistXZ(target, player.position);

    if (dist <= player.grappleStopDist)
    {
        player.state = PlayerState::Normal;
        player.velocity = {0,0,0};
        player.grappleBulletId = -1;
        return;
    }

    player.position.y -= (player.GRAVITY * 0.125) * dt; // a wee bit of gravity

    Vector3 toTarget = Vector3Subtract(target, player.position);
    toTarget.y = 0.0f; // extra safety

    // Normalize in XZ
    float invDist = 1.0f / dist;
    Vector3 dir = { toTarget.x * invDist, 0.0f, toTarget.z * invDist };

    float step = player.grappleSpeed * dt;
    if (step > dist) step = dist; // avoid overshoot

    player.position.x += dir.x * step;
    player.position.z += dir.z * step;
    //player.position.y = keepY;    // keep locked
    
    player.velocity = {0,0,0};
}

bool HasWeapon(WeaponType w)
{
    switch (w)
    {
        case WeaponType::None:        return false;
        case WeaponType::Sword:       return true;
        case WeaponType::Crossbow:    return hasCrossbow;
        case WeaponType::Blunderbuss: return hasBlunderbuss;
        case WeaponType::MagicStaff:  return hasStaff;
        default: return false;
    }
}

WeaponType NextOwnedWeapon(WeaponType current)
{
    const int count = (int)WeaponType::COUNT;
    int start = (int)current;

    for (int step = 1; step < count; ++step)
    {
        int idx = (start + step) % count;
        WeaponType w = (WeaponType)idx;
        if (HasWeapon(w)) return w;
    }

    return current; // only one owned (or none)
}

WeaponType PrevOwnedWeapon(WeaponType current)
{
    const int count = (int)WeaponType::COUNT;
    int start = (int)current;

    for (int step = 1; step < count; ++step)
    {
        int idx = (start - step + count) % count; // ✅ safe wrap
        WeaponType w = (WeaponType)idx;
        if (HasWeapon(w)) return w;
    }

    return current;
}

bool ShouldRun(const Vector2& wish, bool canRun)
{
    if (!canRun) return false;

    // Keyboard sprint always wins
    if (IsKeyDown(KEY_LEFT_SHIFT)){
        return true;
    }


    if (IsGamepadAvailable(0)){
        // Analog sprint: full stick push
        const float RUN_THRESHOLD = 0.85f;

        float wishLen = Vector2Length(wish);

        return wishLen > RUN_THRESHOLD;

    }

    return false;

}

void ApplyPlayerWeaponKickback(const Camera& camera, float kickSpeed)
{
    Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));

    // Keep the kickback flat. No blasting yourself into the ceiling.
    forward.y = 0.0f;

    if (Vector3LengthSqr(forward) < 0.001f)
    {
        return;
    }

    forward = Vector3Normalize(forward);

    Vector3 kick = Vector3Scale(forward, -kickSpeed);

    // Only affect horizontal movement.
    player.velocity.x += kick.x;
    player.velocity.z += kick.z;
}

static bool IsDangerousEdgeAhead()
{
    Vector3 horizontalVelocity = {
        player.velocity.x,
        0.0f,
        player.velocity.z
    };

    float speedSqr = Vector3LengthSqr(horizontalVelocity);

    if (speedSqr < 1.0f)
        return false;

    Vector3 moveDir = Vector3Normalize(horizontalVelocity);

    constexpr float LOOK_AHEAD = 50.0f;

    Vector3 probePos = Vector3Add(
        player.position,
        Vector3Scale(moveDir, LOOK_AHEAD)
    );

    Vector2 tile = WorldToImageCoords(probePos);

    // Replace these with your existing dungeon coordinate functions.
    int tileX = tile.x;//WorldToDungeonTileX(probePos.x);
    int tileY = tile.y;//WorldToDungeonTileY(probePos.z);

    if (!InBounds(tileX, tileY, dungeonWidth, dungeonHeight))
        return true;

    return IsLava(tileX, tileY) ||
           IsVoid(tileX, tileY);
}

static void ApplyAirAcceleration(
    Vector3& velocity,
    Vector3 wishDir,
    float maxSpeed,
    float airControl,
    float dt)
{
    wishDir.y = 0.0f;

    if (Vector3LengthSqr(wishDir) < 0.001f)
    {
        return;
    }

    wishDir = Vector3Normalize(wishDir);

    Vector3 horizontalVelocity = {
        velocity.x,
        0.0f,
        velocity.z
    };

    float horizontalSpeed = Vector3Length(horizontalVelocity);

    float alignment = 0.0f;

    if (horizontalSpeed > 0.001f)
    {
        Vector3 velocityDir =
            Vector3Scale(horizontalVelocity, 1.0f / horizontalSpeed);

        alignment = Vector3DotProduct(velocityDir, wishDir);
    }

    float currentSpeed =
        Vector3DotProduct(horizontalVelocity, wishDir);

    float control = airControl;

    // Normal sideways correction.
    float targetSpeed = maxSpeed * 0.15f;

    // Input is mostly aligned with current momentum:
    // allow a small forward speed increase.
    if (alignment > 0.5f)
    {
        targetSpeed = maxSpeed * 1.10f;
    }
    // Input opposes current momentum:
    // make midair braking much weaker.
    else if (alignment < -0.5f)
    {
        control *= 0.25f;
    }

    float addSpeed = targetSpeed - currentSpeed;

    if (addSpeed <= 0.0f)
    {
        return;
    }

    float accelSpeed = control * maxSpeed * dt;

    if (accelSpeed > addSpeed)
    {
        accelSpeed = addSpeed;
    }

    velocity.x += wishDir.x * accelSpeed;
    velocity.z += wishDir.z * accelSpeed;
}

void HandlePlayerMovement(float deltaTime){
    float dt = deltaTime;
    if (!player.canMove) return;
    if (DebugConsole::IsOpen()) return;

    // --- build desired direction in local space 
    Vector2 wish = {0,0};
    if (IsKeyDown(KEY_W)) wish.y += 1;
    if (IsKeyDown(KEY_S)) wish.y -= 1;
    if (IsKeyDown(KEY_A)) wish.x += 1;
    if (IsKeyDown(KEY_D)) wish.x -= 1;

    // --- gamepad ---
    if (IsGamepadAvailable(0))
    {
        float lx = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
        float ly = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);

        const float DEADZONE = 0.2f;

        if (fabsf(lx) > DEADZONE) wish.x -= lx;
        if (fabsf(ly) > DEADZONE) wish.y += -ly;
    }

    // normalize so diagonals aren’t faster
    if (Vector2Length(wish) > 1.0f)
        wish = Vector2Normalize(wish);

    if (CameraSystem::Get().GetMode() == CamMode::Free){
        wish = {0,0};
    }

    player.running = ShouldRun(wish, player.canRun);//IsKeyDown(KEY_LEFT_SHIFT) && player.canRun;
    const float maxSpeed = player.running ? player.runSpeed : player.walkSpeed;


    Vector3 desiredVel = { 0.0f, 0.0f, 0.0f };

    if (wish.x != 0.0f || wish.y != 0.0f)
    {
        float yaw = player.rotation.y * DEG2RAD;

        Vector3 f = {
            sinf(yaw),
            0.0f,
            cosf(yaw)
        };

        Vector3 r = {
            f.z,
            0.0f,
            -f.x
        };

        Vector3 moveDir = Vector3Normalize({
            r.x * wish.x + f.x * wish.y,
            0.0f,
            r.z * wish.x + f.z * wish.y
        });

        desiredVel = Vector3Scale(moveDir, maxSpeed);
        player.isMoving = true;
    }
    else
    {
        player.isMoving = false;
    }

    // --- accelerate toward desired velocity (ground vs air)
    auto approach = [](float current, float target, float rate, float dt){
        float delta = target - current;
        float step  = rate * dt;
        if      (delta >  step) return current + step;
        else if (delta < -step) return current - step;
        else                    return target;
    };

    if (player.grounded)
    {
        // const bool hasMoveInput =
        //     Vector3LengthSqr(desiredVel) > 0.001f;

        float groundDecel = player.DECEL_GROUND;

        // Extra braking when coasting toward an edge.
        if (IsDangerousEdgeAhead())
        {
            groundDecel *= 10.0f;
        }

        player.velocity.x = approach(
            player.velocity.x,
            desiredVel.x,
            (fabsf(desiredVel.x) > 0.001f)
                ? player.ACCEL_GROUND
                : groundDecel,
            dt
        );

        player.velocity.z = approach(
            player.velocity.z,
            desiredVel.z,
            (fabsf(desiredVel.z) > 0.001f)
                ? player.ACCEL_GROUND
                : groundDecel,
            dt
        );
    }
    else
    {
        Vector3 wishDir = {0.0f, 0.0f, 0.0f};
        const float quakeAirAccel = 5.0f;

        if (Vector3LengthSqr(desiredVel) > 0.001f)
        {
            wishDir = Vector3Normalize(desiredVel);
        }

        ApplyAirAcceleration(
            player.velocity,
            wishDir,
            maxSpeed,
            quakeAirAccel,
            dt
        );
    }


    

    //Ceiling Collision, Everywhere but bridgeTest.
    if (isDungeon && !CurrentLevelIs("bridgeTest"))
    {
        float halfHeight = player.height * 0.5f;
        float headY = player.position.y + halfHeight;
        float actualCeilingHeight = ceilingHeight + 100.0f;

        if (player.velocity.y > 0.0f && headY > actualCeilingHeight)
        {
            player.position.y = actualCeilingHeight - halfHeight;
            player.velocity.y = 0.0f;
        }
    }

    const bool falling = player.velocity.y <= 0.1f;

    // --- gravity
    if (player.state != PlayerState::Grappling){

        float g = falling ? player.GRAVITY * 2 : player.GRAVITY * 2;               // e.g. 2400 (your units)

        player.velocity.y -= g * dt;

    } 

    HandleJumpButton(GetTime());
    
    TryQueuedJump();

    player.previousFeetY = player.position.y - player.height * 0.5f;

    player.position = Vector3Add(player.position, Vector3Scale(player.velocity, dt)); //apply movement
    
}

void WeaponDip(){
    // dip based on weapon we switched TO
    switch (player.activeWeapon)
    {
        case WeaponType::Sword:
            meleeWeapon.equipDip = 50;
            break;

        case WeaponType::Blunderbuss:
            weapon.reloadDip = 40;
            break;

        case WeaponType::Crossbow:
            crossbow.reloadDip = 40;
            break;

        case WeaponType::MagicStaff:
            magicStaff.equipDip = 50;
            break;

        case WeaponType::None:
            break;

        case WeaponType::COUNT:
            break;
    }
}

void HandleKeyboardInput(Camera& camera) {

    if (GameSettings::showJournal) return;

    if (IsKeyPressed(KEY_P))
    {
        Vector3 testPosition = player.position;
        testPosition.y += 100.0f;

        particleSystem.EmitBurst(
            testPosition,
            100,
            ParticleType::Sparks);
    }

    player.runSpeed = player.haste ? 1400.0f : 850.0f;
    player.walkSpeed = player.haste ? 1000.0f : 500.0f;

    if (IsKeyPressed(KEY_ENTER) && !DebugConsole::IsOpen() && !journalUI.IsOpen()){
        if (player.currentPowerUp != PowerUpType::None){
            ActivatePowerUp();
        }
    }

    // Right mouse state //blocking
    const bool rmb = IsMouseButtonDown(MOUSE_RIGHT_BUTTON) || (IsGamepadAvailable(0) && GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_TRIGGER) > 0.1f);

    // Desired block state this frame
    const bool wantBlock = rmb && (player.activeWeapon == WeaponType::Sword);

    // Transition into block
    if (wantBlock && !player.blocking) {
        meleeWeapon.StartBlock();
    }

    // Transition out of block (includes: switching off the sword while still holding RMB)
    if (!wantBlock && player.blocking) {
        meleeWeapon.EndBlock();
    }

    // Commit state
    player.blocking = wantBlock;

    bool fireHeld = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    bool firePressed = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);

    if (magicStaff.magicType == MagicType::MagicMissile
            ? fireHeld
            : firePressed)
    {
        magicStaff.Fire(camera);
    }

    // Other RMB actions (only when not blocking with sword)
    // if (rmb && player.activeWeapon == WeaponType::MagicStaff) {
    //     magicStaff.Fire(camera);
    // }

    if (rmb && player.activeWeapon == WeaponType::Crossbow) {
        crossbow.FireHarpoon(camera);
    }

    if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)){
        player.activeWeapon = NextOwnedWeapon(player.activeWeapon);
        WeaponDip();
    }

    if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_TRIGGER_1)){
        player.activeWeapon = PrevOwnedWeapon(player.activeWeapon);
        WeaponDip();
    }

    if (IsKeyPressed(KEY_Q) && !DebugConsole::IsOpen() && !journalShopUI.IsOpen())
    {
        meleeWeapon.model.materials[3].maps[MATERIAL_MAP_DIFFUSE].texture = R.GetTexture("swordClean"); //wipe off the blood on sword
        // Swap weapons
        WeaponType newWeapon = player.previousWeapon;
        player.previousWeapon = player.activeWeapon;
        player.activeWeapon = newWeapon;
        WeaponDip();

    }

    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) || (IsGamepadAvailable(0) && GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.1f)) {
        if (player.state == PlayerState::Frozen) return; //dont attack while frozen.
        if (player.isCarrying) return; // dont attack when carrying box
      
        if (!player.isSwimming){ //dont fire gun in water
           if (player.activeWeapon == WeaponType::Blunderbuss){
                weapon.Fire(camera); 
           } 
        }else{
            if (player.activeWeapon == WeaponType::Blunderbuss) SoundManager::GetInstance().Play("reload"); //play "click" if in water with gun
        }

        if (player.activeWeapon == WeaponType::Sword){
            meleeWeapon.StartSwing(camera);
        }

        if (player.activeWeapon == WeaponType::MagicStaff){
                magicStaff.StartSwing(camera);
        }

        if (player.activeWeapon == WeaponType::Crossbow){
            crossbow.Fire(camera);
        }
    }

    // --- Boarding Check ---
    if (!player.onBoard) { //board the boat, lock player position to boat position, keep free look
        float distanceToBoat = Vector3Distance(player.position, player_boat.position);
        if (distanceToBoat < 300.0f && IsKeyPressed(KEY_E)) {
            player.onBoard = true;
            player_boat.playerOnBoard = true;
            player.position = Vector3Add(player_boat.position, {0, 200.0f, 0}); // sit up a bit
            return; // skip rest of update this frame
        }
    }

    // --- Exit Boat ---
    if (player.onBoard && IsKeyPressed(KEY_E)) {
        player.onBoard = false;
        player_boat.playerOnBoard = false;
        player.position = Vector3Add(player_boat.position, {2.0f, 200.0f, 0.0f}); // step off
    }

    // --- Sync Player to Boat ---
    if (player.onBoard) {
        player.position = Vector3Add(player_boat.position, {0, 200.0f, 0});
    }

    if (IsKeyPressed(KEY_ONE) && player.activeWeapon != WeaponType::Sword && !DebugConsole::IsOpen()){
        meleeWeapon.model.materials[3].maps[MATERIAL_MAP_DIFFUSE].texture = R.GetTexture("swordClean");
        player.previousWeapon = player.activeWeapon;
        player.activeWeapon = WeaponType::Sword;
        meleeWeapon.equipDip = 50.0f;   // start low
        CancelMeleeAttacksForWeaponSwitch(player.previousWeapon);
        
    }

    if (IsKeyPressed(KEY_TWO) && hasCrossbow && player.activeWeapon != WeaponType::Crossbow && !DebugConsole::IsOpen()){
        player.previousWeapon = player.activeWeapon;
        player.activeWeapon = WeaponType::Crossbow;
        crossbow.reloadDip = 40;
        CancelMeleeAttacksForWeaponSwitch(player.previousWeapon);
    }

    if (IsKeyPressed(KEY_THREE) && hasBlunderbuss && player.activeWeapon != WeaponType::Blunderbuss && !DebugConsole::IsOpen()){
        player.previousWeapon = player.activeWeapon;
        player.activeWeapon = WeaponType::Blunderbuss;
        weapon.reloadDip = 40;
        CancelMeleeAttacksForWeaponSwitch(player.previousWeapon);
    }

    if (IsKeyPressed(KEY_FOUR) && hasStaff && player.activeWeapon != WeaponType::MagicStaff && !DebugConsole::IsOpen()){
        player.previousWeapon = player.activeWeapon;
        player.activeWeapon = WeaponType::MagicStaff;
        magicStaff.equipDip = 50;
        CancelMeleeAttacksForWeaponSwitch(player.previousWeapon);
    }

    if (IsKeyPressed(KEY_F) || IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)){
        //use health potion
        if (player.inventory.HasItem("HealthPotion") && !player.dying){ //don't use pot when dying
            
            if (player.currentHealth < 100){ // < 100 instead of player.maxHealth, Prevents using health pot when over 100 health
                player.currentHealth = player.maxHealth;
                player.inventory.UseItem("HealthPotion");
                SoundManager::GetInstance().Play("gulp");
            }
        }
    }

    if (IsKeyPressed(KEY_G) || IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_UP)){
        if (player.inventory.HasItem("ManaPotion")){
            if (player.currentMana < player.maxMana){
                player.currentMana = player.maxMana;
                player.inventory.UseItem("ManaPotion");
                SoundManager::GetInstance().Play("gulp");
            }
        }
    }

        // T or Up on the D-pad to switch magic type
    if (IsKeyPressed(KEY_T) ||
        IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP))
    {
        std::vector<MagicType> availableMagic;

        // Only include spells the player has unlocked
        if (hasFireball)
            availableMagic.push_back(MagicType::Fireball);

        if (hasIce)
            availableMagic.push_back(MagicType::Iceball);

        if (hasMissile)
            availableMagic.push_back(MagicType::MagicMissile);

        if (hasLightning)
            availableMagic.push_back(MagicType::ChainLightning);

        if (!availableMagic.empty())
        {
            auto it = std::find(
                availableMagic.begin(),
                availableMagic.end(),
                magicStaff.magicType
            );

            int nextIndex = 0;

            if (it != availableMagic.end())
            {
                nextIndex = (std::distance(availableMagic.begin(), it) + 1)
                            % availableMagic.size();
            }

            magicStaff.magicType = availableMagic[nextIndex];
        }
    }


}


void UpdateBlockHitbox(Player& player, float blockDistance = 500.0f, float width = 300.0f, float height = 64.0f) {
    //BlockHitbox is a large rectange that covers an area in front of the player. It is active when blocking. If enemies are inside the rectangle
    //there attacks will be blocked. 
    if (!player.blocking) return;

    Vector3 forward = {
        sinf(DEG2RAD * player.rotation.y),
        0,
        cosf(DEG2RAD * player.rotation.y)
    };

    Vector3 center = Vector3Add(player.position, Vector3Scale(forward, blockDistance));
    center.y = player.position.y;

    player.blockHitbox.min = {
        center.x - width / 2.0f,
        center.y - height / 2.0f,
        center.z - width / 2.0f
    };
    player.blockHitbox.max = {
        center.x + width / 2.0f,
        center.y + height / 2.0f,
        center.z + width / 2.0f
    };
}

BoundingBox Player::GetBoundingBox() const {
    float halfWidth = (200* 0.5f * 0.4f) / 2.0f; 
    float halfHeight = (200 * 0.5f) / 2.0f;

    return {
        { player.position.x - halfWidth, player.position.y - halfHeight, player.position.z - halfWidth },
        { player.position.x + halfWidth, player.position.y + halfHeight, player.position.z + halfWidth }
    };
}


void PlaySwimOnce()
{
    if (isDungeon) return;
    static const std::array<const char*,4> KEYS = { "swim1","swim2","swim3","swim4" };
    static int lastIndex = -1;
    static Sound current = {};  // raylib Sound handle of the *last* played clip

    // If a previous swim sound is still playing, do nothing
    if (current.frameCount > 0 && IsSoundPlaying(current)){
         return;

    }

    int idx;
    do { idx = GetRandomValue(0, (int)KEYS.size() - 1); }
    while (idx == lastIndex && KEYS.size() > 1);
    lastIndex = idx;

    current = SoundManager::GetInstance().GetSound(KEYS[idx]);
    PlaySound(current);
}




void Player::PlayFootstepSound()
{
    if (CameraSystem::Get().GetMode() != CamMode::Player) return;
    if (isSwimming) return;

    static const std::vector<std::string> outdoorSteps = {
        "step1", "step2", "step3", "step4"
    };

    static const std::vector<std::string> dungeonSteps = { //sounds a bit too much like tap shoes. maybe we can lower the pitch. 
        "stoneStep1", "stoneStep2", "stoneStep3" //omit 4
    };

    const std::vector<std::string>& footstepKeys =
        isDungeon ? dungeonSteps : outdoorSteps;

    static int lastIndex = -1;

    int index;
    do
    {
        index = GetRandomValue(
            0,
            static_cast<int>(footstepKeys.size()) - 1
        );
    }
    while (index == lastIndex && footstepKeys.size() > 1); //dont repeat.

    lastIndex = index;

    SoundManager::GetInstance().Play(footstepKeys[index]);
}

void UpdateFootsteps(float deltaTime)
{
    if (player.isMoving && player.grounded && !player.onBoard)
    {
        player.footstepTimer += deltaTime;

        const float interval = player.running ? 0.35f : 0.55f;

        if (player.footstepTimer >= interval)
        {
            player.PlayFootstepSound();
            player.footstepTimer -= interval;
        }
    }
    else if (!player.isMoving || player.onBoard)
    {
        player.footstepTimer = 0.0f;
    }
}

void UpdateSwimSounds(float deltaTime){
    if (!player.isSwimming) return;
    if (player.isMoving && player.isSwimming && !player.onBoard) {
        player.swimTimer += deltaTime;
        float interval = 0.9f;

        if (player.swimTimer >= interval) {
            PlaySwimOnce();
            player.swimTimer = 0.0f;
        }
    } else {
        player.swimTimer = 0.0f;
    }

}

void ClearMeleeVolume()
{
    player.meleeVolume.active = false;
    player.meleeVolume.boxes.clear();
    player.meleeHitbox = { player.position, player.position };
}

void CancelSwordAttack()
{
    meleeWeapon.swinging = false;
    meleeWeapon.hitboxActive = false;
    meleeWeapon.hitboxTimer = 0.0f;
    meleeWeapon.hitboxTriggered = false;

    // Optional: only reset this if you want weapon swapping to break combos.
    // meleeWeapon.currentAttack = SwordAttackType::RightSlash;
}

void CancelMagicStaffSwing()
{
    magicStaff.swinging = false;
    magicStaff.hitboxActive = false;
    magicStaff.swingTimer = 0.0f;
    magicStaff.hitboxTriggered = false;
}

void CancelMeleeAttacksForWeaponSwitch(WeaponType newWeapon)
{
    if (newWeapon != WeaponType::Sword)
    {
        CancelSwordAttack();
    }

    if (newWeapon != WeaponType::MagicStaff)
    {
        CancelMagicStaffSwing();
    }

    ClearMeleeVolume();
}


void UpdateMeleeHitbox(Camera& camera)
{

    if (player.activeWeapon != WeaponType::Sword && player.activeWeapon != WeaponType::MagicStaff){
        player.meleeVolume.active = false;
        player.meleeHitbox = { player.position, player.position };
        player.meleeVolume.boxes.clear();
        return;
    }

    const bool active = meleeWeapon.hitboxActive || magicStaff.hitboxActive;

    player.meleeVolume.active = active;
    player.meleeVolume.boxes.clear();

    if (!active)
    {
        // Collapse old single hitbox for safety
        player.meleeHitbox = { player.position, player.position };
        return;
    }

    Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));

    // Flatten forward so the melee arc stays horizontal.
    forward.y = 0.0f;

    if (Vector3LengthSqr(forward) < 0.001f)
    {
        forward = player.forward;
    }

    forward = Vector3Normalize(forward);

    Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, { 0.0f, 1.0f, 0.0f }));

    const int boxCount = 5;
    const int activeWidth = 2;

    // const float range = 200.0f;
    // const float arcWidth = 220.0f;
    const float hitboxYOffset = -25.0f;

    const Vector3 boxSize = { 45.0f, 60.0f, 45.0f };

    float sweepT = 0.0f;

    if (meleeWeapon.hitboxActive)
    {
        sweepT = meleeWeapon.hitboxTimer / meleeWeapon.hitboxDuration;
    }
    else if (magicStaff.hitboxActive)
    {
        sweepT = magicStaff.swingTimer / magicStaff.swingDuration;
    }

    sweepT = Clamp(sweepT, 0.0f, 0.999f);

    auto PushBox = [&](Vector3 center)
    {
        BoundingBox box;

        center.y += hitboxYOffset;

        box.min = {
            center.x - boxSize.x * 0.5f,
            center.y - boxSize.y * 0.5f,
            center.z - boxSize.z * 0.5f
        };

        box.max = {
            center.x + boxSize.x * 0.5f,
            center.y + boxSize.y * 0.5f,
            center.z + boxSize.z * 0.5f
        };

        player.meleeVolume.boxes.push_back(box);
    };

    auto PushArcBox = [&](int i, float arcRange, float arcWidth)
    {
        float t = (float)i / (float)(boxCount - 1);
        float side = (t * 2.0f) - 1.0f;

        float forwardDist = arcRange - fabsf(side) * 35.0f;

        Vector3 center = player.position;
        center = Vector3Add(center, Vector3Scale(forward, forwardDist));
        center = Vector3Add(center, Vector3Scale(right, side * arcWidth * 0.5f));

        PushBox(center);
    };

    switch (meleeWeapon.currentAttack)
    {
        case SwordAttackType::RightSlash:
        {
            // Right side toward center: 4 -> 3 -> 2
            const int startIndex = boxCount - 1;
            const int endIndex = boxCount / 2;
            const float slashSweepSteps = 2.0f;
            int activeIndex = startIndex - (int)(sweepT * slashSweepSteps);
            activeIndex = (int)Clamp((float)activeIndex, (float)endIndex, (float)startIndex);

            for (int i = 0; i < boxCount; ++i)
            {
                if (abs(i - activeIndex) > activeWidth - 1)
                    continue;

                PushArcBox(i, 200.0f, 220.0f);
                PushArcBox(i, 105.0f, 150.0f);
            }
        } break;

        case SwordAttackType::LeftSlash:
        {
            // Left side toward center: 0 -> 1 -> 2
            const int startIndex = 0;
            const int endIndex = boxCount / 2;
            const float slashSweepSteps = 2.0f;
            int activeIndex = startIndex + (int)(sweepT * slashSweepSteps);
            activeIndex = (int)Clamp((float)activeIndex, (float)startIndex, (float)endIndex);

            for (int i = 0; i < boxCount; ++i)
            {
                if (abs(i - activeIndex) > activeWidth - 1)
                    continue;

                PushArcBox(i, 200.0f, 220.0f);
                PushArcBox(i, 105.0f, 150.0f);
            }
        } break;

        case SwordAttackType::Stab:
        {
            // Three boxes straight forward.
            const int stabBoxCount = 3;
            const float startDist = 115.0f;
            const float spacing = 65.0f;

            for (int i = 0; i < stabBoxCount; ++i)
            {
                float forwardDist = startDist + spacing * (float)i;

                Vector3 center = player.position;
                center = Vector3Add(center, Vector3Scale(forward, forwardDist));

                PushBox(center);
            }
        } break;
    }

}

void InitSword(MeleeWeapon& meleeWeapon){
    //init sword
    meleeWeapon.model = R.GetModel("swordModel");
    meleeWeapon.scale = {2, 2, 2};
    meleeWeapon.model.materials[3].maps[MATERIAL_MAP_DIFFUSE].texture = R.GetTexture("swordClean");
    meleeWeapon.Init();
    
}

void InitBlunderbuss(Weapon& weapon){
    //init blunderbuss
    weapon.model = R.GetModel("blunderbuss");
    weapon.scale = { 2.0f, 2.0f, 2.0f };
    weapon.muzzleFlashTexture = R.GetTexture("muzzleFlash");
    weapon.fireCooldown = 2.0f;
    weapon.flashDuration = 1.0;

}

void InitMagicStaff(MagicStaff& magicStaff) {
    magicStaff.model = R.GetModel("staffModel");
    magicStaff.scale = {1.0f, 1.0f, 1.0f};
    magicStaff.muzzleFlashTexture = R.GetTexture("muzzleFlash");
    magicStaff.fireCooldown = 1.0f;
    magicStaff.missileCooldown = 0.25f;

    //set starting offsets here
    magicStaff.forwardOffset = 75.0f;
    magicStaff.sideOffset = 28.0f;
    magicStaff.verticalOffset = -25.0f;

   
}

void InitCrossbow()
{
    Model& model = R.GetModel("crossbow");
    Model& model2 = R.GetModel("crossbowRest");
    
    crossbow.loadedModel = model;
    crossbow.restModel   = model2;
    crossbow.state = CrossbowState::Loaded;

    // Reset any weird import transform
    crossbow.loadedModel.transform = MatrixIdentity();
    crossbow.restModel.transform = MatrixIdentity();
    // Rotate the model 180 degrees around Y so its "forward" matches your gun rig
    Matrix flipY = MatrixRotateY(PI); // 180 degrees
    crossbow.loadedModel.transform = flipY;
    crossbow.restModel.transform = flipY;

    player.crossbowMuzzlePos = crossbow.muzzlePos; //hackish
    



}


bool IsOverPlatformXZ(Vector3 position, const BoundingBox& platform)
{
    return position.x >= platform.min.x &&
           position.x <= platform.max.x &&
           position.z >= platform.min.z &&
           position.z <= platform.max.z;
}


void OnGroundCheck(bool groundedNow, float timeNow) {
    if (groundedNow) player.lastGroundedTime = timeNow;
    player.grounded = groundedNow;
}

void HandleJumpButton(float timeNow){
    OnGroundCheck(player.grounded, timeNow);
    if (IsKeyPressed(KEY_SPACE) || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN))){
        player.lastJumpPressedTime = timeNow;
    } 
    
}

void TryQueuedJump(){
    float now = GetTime();
    bool canCoyote = (now - player.lastGroundedTime) <= player.COYOTE_TIME;
    bool buffered  = (now - player.lastJumpPressedTime) <= player.JUMP_BUFFER;

    if (buffered && canCoyote) {

        player.velocity.y = player.jumpStrength * 1.5;
        player.grounded = false;
        // consume buffer so we don’t multi-fire
        player.lastJumpPressedTime = -999.f;
    }
}

void TriggerMonsterDoors(){
    for (Door& door : doors){
        float distanceTo = Vector3Distance(player.position, door.position);
        if (distanceTo > 2000.0f) continue; //only check for close doors

        if (door.doorType == DoorType::Monster && !door.monsterTriggered){
            if (HasWorldLineOfSight(door.position, player.position, 0.1, LOSMode::Lighting)){
                door.monsterTriggered = true;
                door.monsterTimer = 1.5f; //just enough time to see it, before it bursts open. 
                break;
            }

        }

    }
}

void UpdateWeapons(float deltaTime){
    weapon.Update(deltaTime);
    meleeWeapon.Update(deltaTime);
    magicStaff.Update(deltaTime);
    crossbow.Update(deltaTime);
    //weapon.isMoving = player.isMoving;
    //meleeWeapon.isMoving = player.isMoving;
    //magicStaff.isMoving = player.isMoving;
    //crossbow.isMoving = player.isMoving;

}


//move this someplace
constexpr float LAVA_DROP      = 250.0f;
constexpr float VOID_DROP      = 12000.0f;  // how far you "fall"
constexpr float VOID_KILL_PAD  = 10000.0f;    // extra depth below that
constexpr float VOID_SNAP_REENABLE_Y = 200.0f;  // how close to a floor you must be before snapping is allowed again, 1 tileSize

constexpr float VOID_COMMIT_FALL = 200.0f;      // how far below the "expected floor" before we commit to void fall
constexpr float VOID_SNAP_MAX_UP = 200.0f;      // max upward snap allowed (prevents big teleports)

void HandleVignette(Player& player, float deltaTime)
{
    ShaderSetup::BloomShader& bloom = ShaderSetup::gBloom;

    if (player.state == PlayerState::Frozen)
    {
        bloom.vignetteMode = 1; // frozen blue

        // Keep/increase frozen effect
        bloom.vignetteIntensity = Lerp(
            bloom.vignetteIntensity,
            0.65f,
            1.0f - expf(-6.0f * deltaTime)
        );

    }
    else if (player.quadDamage)
    {
        bloom.vignetteMode = 2; // quad orange

        float pulseSpeed = 4.0f;
        float pulseAmount = 1.0f;
        float pulse = (sinf((float)GetTime() * pulseSpeed) + 1.0f) * 0.5f;

        bloom.vignetteIntensity = pulse * pulseAmount;
        bloom.fadeToBlack = 0.0f;
    }
    else if (player.haste)
    {
        bloom.vignetteMode = 3; // haste yellow

        bloom.vignetteIntensity = Lerp(
            bloom.vignetteIntensity,
            0.5f,
            1.0f - expf(-8.0f * deltaTime)
        );

        bloom.fadeToBlack = 0.0f;
    }
    else
    {
        // No active status effect.
        // Let damage flash / previous status vignette fade away.
        bloom.vignetteIntensity = Lerp(
            bloom.vignetteIntensity,
            0.0f,
            1.0f - expf(-2.0f * deltaTime)
        );

        if (bloom.vignetteIntensity < 0.001f)
        {
            bloom.vignetteIntensity = 0.0f;
        }


        if (bloom.fadeToBlack < 0.001f)
        {
            bloom.fadeToBlack = 0.0f;
        }
    }
}


void UpdatePlayer(Player& player, float deltaTime, Camera& camera) {
    HandleGamepadLook(deltaTime);
    HandleMouseLook();
    TriggerMonsterDoors();
    UpdateWeapons(deltaTime);
    UpdateBoxInteraction(player, deltaTime);
    UpdateMeleeHitbox(camera);
    UpdateFootsteps(deltaTime);

    if (player.currentHealth < 100.0f) player.maxHealth = 100.0f;

    UpdateBlockHitbox(player, 250, 300, 100);
    HandleVignette(player, deltaTime);

    //PowerUPs
    if (player.powerUpTimer > 0.0f){
        player.powerUpTimer -= deltaTime;
    }else{
        player.powerUpTimer = 0.0f;
        if (player.quadDamage){
            player.quadDamage = false;
        }

        if (player.haste){
            player.haste = false;
        }
    }
    
    //FOV punch on hit
    if (player.hitTimer > 0.0f){
        player.hitTimer -= deltaTime;
        //camera.fovy = Lerp(camera.fovy, player.targetFOV, deltaTime * 12.0f); // fast zoom
    }else{
        player.hitTimer = 0;
        //camera.fovy = Lerp(camera.fovy, 45, deltaTime * 4.0f); // smooth return
    }

    float goldLerpSpeed = 5.0f;
    player.displayedGold += (player.gold - player.displayedGold)
                        * goldLerpSpeed * deltaTime;

    if (player.running && player.isMoving && player.stamina > 0.0f) {
        if (!player.infiniteStam) player.stamina -= deltaTime * 15.0f; //20.0f drain rate
        if (player.stamina <= 0.0f) {
            player.stamina = 0.0f;
            player.canRun = false; // forced stop
        }
    }
    else {
        // Recover stamina
        player.stamina += deltaTime * 20.0f; // regen rate
        if (player.stamina > 50.0f) {
            player.canRun = true; // can run as soon as some stamina is back
        }
        if (player.stamina >= player.maxStamina) {
            player.stamina = player.maxStamina;
        }
    }


    // === Swimming Check ===
    if (player.position.y <= waterHeightY + player.height / 2.0f && !player.onBoard && !player.isFallingIntoVoid) { //player.height is the mid point not the feet. 
        player.isSwimming = true;
        player.canRun = false;
        UpdateSwimSounds(deltaTime);
    } else {
        player.isSwimming = false;
        if (player.stamina > 50.0) player.canRun = true;
    }

    //start the dying process. 
    if (player.dying) {
        player.godMode = true;
        player.deathTimer += deltaTime;
        //player.canMove = false;
        ShaderSetup::gBloom.vignetteIntensity = 1.0f; //should stay red becuase its set to 1 everyframe.

        //vignetteFade = 0.0f;
        ShaderSetup::gBloom.fadeToBlack = 0.0f;

        if (!player.overVoid && !player.overLava &&
            CameraSystem::Get().GetMode() != CamMode::Death)
        {
            CameraSystem::Get().SnapAllToPlayer();

            CameraSystem::Get().StartDeathCam(
                100.0f,
                GetHeightAtWorldPosition(player.position, heightmap, terrainScale)
            );
        }

        //fall to the ground dead first, then fade out.
        if (player.deathTimer > 2.0f){
            gFadePhase = FadePhase::FadingOut; //dont fadeout to level, just fade out. updateFade handles the rest.
            //fading out stops all updates 

        }

        if (player.deathTimer > 4.0f) { 
            
            player.dying = false;
            player.dead = true;
        }
    }

    if (player.dead) {
        // Reset position and state
        player.position = player.startPosition + Vector3 {0, 100, 0}; //high off ground 
        player.rotation.y = player.startRotationY;
        player.velocity = {}; 
        player.currentHealth = player.maxHealth;
        player.dead = false;
        player.canMove = true;
        player.godMode = false;

        player.isFallingIntoVoid = false;
        player.overVoid = false;
        player.overLava = false;
        player.isSwimming = false;

        CameraSystem::Get().SetMode(CamMode::Player);

        //Unlock boss arena door on death. Keep it closed to contain the spider. 
        if (CurrentLevelIs("Dungeon7"))
        {
            constexpr int bossDoorIndex = 5;

            if (bossDoorIndex < static_cast<int>(doors.size()))
            {
                Door& door = doors[bossDoorIndex];

                if (door.eventLocked)
                {
                    door.eventLocked = false;
                    door.isLocked = false;
                }
            }
        }

    }



    //PLAYER MOVEMENT KEYBOARD INPUT
    HandleKeyboardInput(camera);

    // === Player movement/state update ===
    if (player.state == PlayerState::Grappling)
    {
        UpdatePlayerGrapple(player, deltaTime);
    }
    else if (player.state == PlayerState::Frozen)
    {
        if (player.freezeTimer > 0.0f)
        {
            player.freezeTimer -= deltaTime;
        }
        else
        {
            player.state = PlayerState::Normal;
            player.freezeTimer = 0.0f;
            player.canFreeze = true;
        }
    }
    else
    {
        if (!player.onBoard)
        {
            HandlePlayerMovement(deltaTime);
        }
    }


    // ============================================================
    // Ground check
    // ============================================================

    const float feetY =
        player.position.y - player.height * 0.5f;

    // Feet can be slightly above the surface and still land.
    const float SNAP_EPS = 5.0f;

    // Prevent snapping a large distance upward.
    const float MAX_STEP_UP = 150.0f;


    // ============================================================
    // Island ground: use only the center heightmap sample
    // ============================================================

    if (!isDungeon)
    {
        constexpr float waterRadius = 16000.0f;

        const float distSqr =
            player.position.x * player.position.x +
            player.position.z * player.position.z;

        player.overVoid = distSqr > waterRadius * waterRadius;
        player.overLava = false;

        if (!player.overVoid)
        {
            player.centerGroundY =
                GetHeightAtWorldPosition(
                    player.position,
                    heightmap,
                    terrainScale);

            player.groundY = player.centerGroundY;

            if (raft.IsComplete() &&
                IsOverPlatformXZ(player.position, raft.boundingBox))
            {
                float raftDeckY = raft.boundingBox.max.y;

                bool playerIsAboveDeck =
                    player.position.y >= raftDeckY;

                if (playerIsAboveDeck)
                {
                    player.groundY = std::max(
                        player.groundY,
                        raftDeckY);
                }
            }
        }
        else
        {
            player.isSwimming = false;
        }
    }


    // ============================================================
    // Dungeon ground: use the nine foot samples
    // ============================================================

    else
    {
        const float footOff = 20.0f;

        Vector3 samples[9] = {
            FootSample(player,  0,        0),        // Center

            FootSample(player, +footOff,  0),        // East
            FootSample(player, -footOff,  0),        // West
            FootSample(player,  0,       +footOff),  // North
            FootSample(player,  0,       -footOff),  // South

            FootSample(player, +footOff, +footOff),  // Northeast
            FootSample(player, -footOff, +footOff),  // Northwest
            FootSample(player, +footOff, -footOff),  // Southeast
            FootSample(player, -footOff, -footOff),  // Southwest
        };

        float bestSupportingGroundY = -99999.0f;
        int supportCount = 0;

        bool anyOverVoid = false;
        bool anyOverLava = false;

        // --------------------------------------------------------
        // Center dungeon ground
        // --------------------------------------------------------

        float centerImageX =
            GetDungeonImageX(
                player.position.x,
                tileSize,
                dungeonWidth);

        float centerImageY =
            GetDungeonImageY(
                player.position.z,
                tileSize,
                dungeonHeight);

        player.centerGroundY =
            GetDungeonFloorHeight(centerImageX, centerImageY);

        if (IsLava(centerImageX, centerImageY))
        {
            player.centerGroundY -= LAVA_DROP;
        }

        if (IsVoid(centerImageX, centerImageY))
        {
            player.centerGroundY -= VOID_DROP;
        }


        // --------------------------------------------------------
        // Dungeon foot samples
        // --------------------------------------------------------

        for (Vector3 samplePosition : samples)
        {
            float imageX =
                GetDungeonImageX(
                    samplePosition.x,
                    tileSize,
                    dungeonWidth);

            float imageY =
                GetDungeonImageY(
                    samplePosition.z,
                    tileSize,
                    dungeonHeight);

            float groundY = GetDungeonFloorHeight(imageX, imageY);

            const bool overVoid =
                IsVoid(imageX, imageY);

            const bool overLava =
                IsLava(imageX, imageY);

            if (overLava)
            {
                groundY -= LAVA_DROP;
                anyOverLava = true;
            }

            if (overVoid)
            {
                groundY -= VOID_DROP;
                anyOverVoid = true;
            }


            // Allow normal steps while grounded, but don't let a
            // foot sample pull the player upward during a jump.
            const float MAX_STEP_UP_GROUNDED = 25.0f;
            const float MAX_STEP_UP_AIR = 0.0f;

            const float maxStepUp =
                player.grounded
                    ? MAX_STEP_UP_GROUNDED
                    : MAX_STEP_UP_AIR;

            const float stepUp =
                groundY - feetY;

            const bool supports =
                feetY <= groundY + SNAP_EPS &&
                stepUp <= maxStepUp;

            if (supports)
            {
                supportCount++;

                if (groundY > bestSupportingGroundY)
                {
                    bestSupportingGroundY = groundY;
                }
            }
        }


        // Require five of the nine probes to stand on a platform.
        if (supportCount >= 5)
        {
            player.groundY = bestSupportingGroundY;
        }
        else
        {
            player.groundY = player.centerGroundY;
        }

        player.overVoid = anyOverVoid;
        player.overLava = anyOverLava;
    }


    // ============================================================
    // Dungeon void-fall latch
    // ============================================================

    if (player.overVoid)
    {
        player.isFallingIntoVoid = true;
    }

    if (player.isFallingIntoVoid)
    {
        player.grounded = false;

        const float killY = -2500.0f;

        if (player.position.y <= killY)
        {
            if (CurrentLevelIs("bridgeTest"))
            {
                RestartCurrentLevel();
                return;
            }

            if (!player.dying)
            {
                player.dying = true;
                player.deathTimer = 2.0f;
                player.TakeDamage(9999);
            }
        }

        // Allow the player to reconnect with solid ground if they
        // have moved back over it and are close enough to its top.
        if (!player.overVoid)
        {
            const float targetY =
                player.groundY + player.height * 0.5f;

            const float snapDelta =
                targetY - player.position.y;

            if (snapDelta >= 0.0f &&
                snapDelta <= VOID_SNAP_REENABLE_Y)
            {
                player.isFallingIntoVoid = false;
            }
        }

        // Skip the normal ground snap while falling into the void.
    }
    // ============================================================
    // Normal ground snap
    // ============================================================

    else
    {
        // Keep this independent of player.grounded. Otherwise,
        // grounded can alternate between true and false each frame.
        const bool falling =
            player.velocity.y <= 0.1f;

        const float targetY =
            player.groundY + player.height * 0.5f;

        if (targetY > player.position.y + MAX_STEP_UP)
        {
            player.grounded = false;
        }
        else if (feetY <= player.groundY + SNAP_EPS &&
                falling)
        {
            player.grounded = true;
            player.velocity.y = 0.0f;
            player.position.y = targetY;
        }
        else
        {
            player.grounded = false;
        }
    }

    player.previousPosition = player.position;

    if (player.currentHealth < 20.0f){
        ShaderSetup::gBloom.vignetteIntensity = 1.0f; //permanent red vignette if health is low. 
    }

}

void Player::TakeDamage(int amount){
    if (godMode){
        std::cout << "damage averted\n";
        return;
    } 

    CameraSystem::Get().Shake(0.004f, 0.25f); // 0.004 barely perceptable

    if (!player.dying && !player.dead) {
        player.currentHealth -= amount;

        if (player.currentHealth <= 0) {
            player.dying = true;
            player.deathTimer = 0.0f;
           
        }
    }
    hitTimer = 0.15;
    if (player.state == PlayerState::Frozen) {
        //vignetteMode = 1;
        ShaderSetup::gBloom.vignetteMode = 1;
        ShaderSetup::gBloom.vignetteIntensity = 1.0f;
        ShaderSetup::gBloom.vignetteFade = 0.0f;
    }else{
        //vignetteMode = 0;
        ShaderSetup::gBloom.vignetteMode = 0;
        ShaderSetup::gBloom.vignetteIntensity = 1.0f;
        ShaderSetup::gBloom.vignetteFade = 0.0f;
    }

    if (rand() % 2 == 0){
        SoundManager::GetInstance().Play("phit1");
    }else{
        SoundManager::GetInstance().Play("phit2");
    }



}

void DrawWeapons(const Player& player, Camera& camera) {
    if (!player.showWeapon) return;
        //draw weapon
    if (CameraSystem::Get().IsPlayerControlled()) {
        switch (player.activeWeapon) {
            case WeaponType::Blunderbuss:
                weapon.Draw(camera);
                break;
            case WeaponType::Sword:
                meleeWeapon.Draw(camera);

                break;
            case WeaponType::MagicStaff:
                magicStaff.Draw(camera);

                break;

            case WeaponType::Crossbow:
                crossbow.Draw(camera);
                break;
            case WeaponType::None:
                // draw nothing
                break;

            case WeaponType::COUNT:
                break;
        }
    }

}

void DrawMeleeVolumeDebug(const MeleeHitVolume& volume)
{
    if (!volume.active)
        return;

    for (const BoundingBox& box : volume.boxes)
    {
        DrawBoundingBox(box, RED);
    }
}

void DrawPlayerDebug(const Player& player) {

    if (player.debugShowFootSamples)
    {
        float footOff = 10.0f; // try 10–40 depending on your tile size / player radius

        Vector3 samples[9] = {
            FootSample(player,  0,        0),        // center

            FootSample(player, +footOff,  0),        // E
            FootSample(player, -footOff,  0),        // W
            FootSample(player,  0,       +footOff),  // N
            FootSample(player,  0,       -footOff),  // S

            FootSample(player, +footOff, +footOff),  // NE
            FootSample(player, -footOff, +footOff),  // NW
            FootSample(player, +footOff, -footOff),  // SE
            FootSample(player, -footOff, -footOff),  // SW
        };

        for (int i = 0; i < 9; ++i)
        {
            Vector3 p = samples[i];

            float gy = isDungeon
                ? player.centerGroundY
                : GetHeightAtWorldPosition(p, heightmap, terrainScale);

            Vector3 top = { p.x, p.y + 60.0f, p.z };
            Vector3 hit = { p.x, gy,          p.z };

            DrawLine3D(top, hit, (i == 0) ? ORANGE : LIME);
            DrawSphere(hit, 3.0f, RED);        // ground hit point
            DrawSphere(p,   3.0f, SKYBLUE);    // sample origin
        }
    }

    Vector3 arrowStart = player.position;
    arrowStart.y += 40.0f;

    // Looking direction
    DrawLine3D(
        arrowStart,
        Vector3Add(arrowStart, Vector3Scale(player.lookForward, 200.0f)),
        RED
    );

    // Movement velocity direction
    Vector3 horizontalVelocity = {
        player.velocity.x,
        0.0f,
        player.velocity.z
    };

    if (Vector3LengthSqr(horizontalVelocity) > 0.001f)
    {
        horizontalVelocity = Vector3Normalize(horizontalVelocity);

        DrawLine3D(
            arrowStart,
            Vector3Add(arrowStart, Vector3Scale(horizontalVelocity, 200.0f)),
            BLUE
        );
    }

    DrawMeleeVolumeDebug(player.meleeVolume);
}

void DrawPlayer(const Player& player, Camera& camera) {
    (void)camera;
    if (CameraSystem::Get().GetMode() == CamMode::Free ||
        CameraSystem::Get().GetMode() == CamMode::ThirdPerson ||
        raft.raftDepartureActive)
    {
        DrawBoundingBox(player.GetBoundingBox(), RED);
    }

    
    //DrawPlayerDebug(player);

}


