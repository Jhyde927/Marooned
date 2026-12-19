#include "weapon.h"
#include "raymath.h"
#include <iostream>
#include "rlgl.h"
#include "bullet.h"
#include "sound_manager.h"
#include "resourceManager.h"
#include "player.h"
#include "world.h"
#include "ui.h"
#include "shaderSetup.h"
#include "pathfinding.h"
#include "collisions.h"
#include "switch_tile.h"

void MeleeWeapon::Init()
{
    //scale = { 1.0f, 1.0f, 1.0f };

    swingTimer = 0.0f;
    swingDuration = 0.7f;
    swinging = false;

    hitboxActive = false;
    hitboxTimer = 0.0f;
    hitboxDuration = 0.25f;

    hitWindowStart = 0.1f;
    hitWindowEnd = 0.25f;
    hitboxTriggered = false;

    blocking = false;
    blockLerp = 0.0f;
    blockSpeed = 6.0f;

    // Block pose offsets
    blockForwardOffset = 50.0f;
    blockVerticalOffset = -50.0f;
    blockSideOffset = 0.0f;

    bobbingTime = 0.0f;
    isMoving = false;
    bobVertical = 0.0f;
    bobSide = 0.0f;

    swingAmount = 20.0f;
    swingOffset = 0.0f;

    verticalSwingOffset = -30.0f;
    verticalSwingAmount = 60.0f;

    horizontalSwingOffset = 0.0f;
    horizontalSwingAmount = 20.0f;

    equipDip = 0.0f;

    timeSinceLastSwing = 999.0f;

    forwardOffset = 60.0f;
    sideOffset = 15.0f;
    verticalOffset = -45.0f;

    currentAttack = SwordAttackType::RightSlash;

    comboIndex = 0;
    comboTimer = 0.0f;
    comboResetTime = 0.75f;

    normalCooldown = 0.75f;
    comboCooldown = 0.45f;

    attackForwardOffset = 0.0f;
    attackSideOffset = 20.0f;
    attackVerticalOffset = -45.0f;

    attackYawDeg = 0.0f;
    attackRollDeg = 0.0f;

    baseRollDeg = -10.0f; // idle sword tilt around Z
}

float MeleeWeapon::GetCurrentDamage() const
{
    switch (currentAttack)
    {
        case SwordAttackType::RightSlash:
            return 50.0f;

        case SwordAttackType::LeftSlash:
            return 50.0f;

        case SwordAttackType::Stab:
            return 100.0f;
    }

    return 25.0f;
}

static Vector3 GetPlayerViewForward(const Player& player)
{
    float yaw   = player.rotation.y * DEG2RAD;
    float pitch = player.rotation.x * DEG2RAD;

    return Vector3Normalize({
        cosf(pitch) * sinf(yaw),
        sinf(pitch),
        cosf(pitch) * cosf(yaw)
    });
}

static Vector3 GetPlayerMuzzlePosition(const Player& player)
{
    Vector3 viewForward = GetPlayerViewForward(player);

    // Flatten this only for positioning the muzzle around the player.
    Vector3 flatForward = {
        viewForward.x,
        0.0f,
        viewForward.z
    };

    if (Vector3LengthSqr(flatForward) < 0.001f)
    {
        flatForward = { 0.0f, 0.0f, 1.0f };
    }

    flatForward = Vector3Normalize(flatForward);

    Vector3 worldUp = { 0.0f, 1.0f, 0.0f };

    Vector3 right = Vector3Normalize(
        Vector3CrossProduct(flatForward, worldUp)
    );

    // Use the same position that your first-person camera considers
    // the player's eye position.
    Vector3 muzzle = player.position;

    // Only add this if player.position is located at the player's feet.
    // muzzle.y += player.height;

    muzzle = Vector3Add(muzzle, Vector3Scale(flatForward, 40.0f));
    muzzle = Vector3Add(muzzle, Vector3Scale(right, 15.0f));
    muzzle = Vector3Add(muzzle, Vector3Scale(worldUp, -20.0f));

    return muzzle;
}


SwordAttackType GetComboAttack(int comboIndex)
{
    switch (comboIndex)
    {
        case 0: return SwordAttackType::RightSlash;
        case 1: return SwordAttackType::LeftSlash;
        case 2: return SwordAttackType::Stab;
        default: return SwordAttackType::RightSlash;
    }
}

void Crossbow::FireHarpoon(Camera& camera) {
    (void)camera;
    if (!hasHarpoon) return;
    if (!harpoonReady) return;
    float now = GetTime();
    if (now - lastFired < fireCooldown) return;
    
    // Don't fire if we're reloading or not in loaded state
    if (isReloading || state != CrossbowState::Loaded) return;

    lastFired     = now;
    triggeredFire = true;

    // Show rest model visually (string forward)
    state = CrossbowState::Rest;

    // Start delay BEFORE dip
    reloadDelayTimer  = 0.0f;
    isReloading       = false;
    reloadPhase       = 0.0f;
    swappedModelMidDip = false;
    harpoonTimer = 0.0f;
    //Vector3 camForward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    FireCrossbowHarpoon(GetPlayerMuzzlePosition(player), player.lookForward, 2000.0f, 4.0f, false);
    SoundManager::GetInstance().Play("crossbowFire");
    SoundManager::GetInstance().Play("harpoon");

    recoil = recoilAmount;  // kick back
    
}


void Crossbow::Fire(Camera& camera)
{
    (void)camera;
    float now = GetTime();
    if (now - lastFired < fireCooldown) return;
    if (isReloading || state != CrossbowState::Loaded) return;

    lastFired     = now;
    triggeredFire = true;

    state = CrossbowState::Rest;

    reloadDelayTimer   = 0.0f;
    isReloading        = false;
    reloadPhase        = 0.0f;
    swappedModelMidDip = false;

    // Vector2 ret = { GetScreenWidth()*0.5f, GetScreenHeight()*0.5f + 50.0f };
    // Ray r = GetMouseRay(ret, camera);

    // Vector3 boltDir = Vector3Normalize(r.direction);
    Vector3 offset = {0.0, -40.0f, 0.0f};
    FireCrossbow(GetPlayerMuzzlePosition(player)+offset, player.lookForward, 4000.0f, 5.0f, false);

    SoundManager::GetInstance().Play("crossbowFire");

    recoil = recoilAmount;
}

void Crossbow::Reload()
{
    state = CrossbowState::Loaded;
    reloadDelayTimer = 0.0f;
    isReloading = false;
    reloadPhase = 0.0f;
    SoundManager::GetInstance().Play("crossbowReload");
}


void Weapon::Fire(Camera& camera) 
{
    float now = (float)GetTime();

    if (now - lastFired >= fireCooldown) 
    {
        const bool wasDoubleLoaded = doubleLoaded;

        recoil = recoilAmount;
        lastFired = now;

        const float muzzleFlashLifetime = wasDoubleLoaded ? 0.12f : 0.10f;
        const float muzzleFlashSize = wasDoubleLoaded ? flashSize * 1.4f : flashSize;

        activeMuzzleFlashes.push_back({
            muzzlePos,
            R.GetTexture("muzzleFlash"),
            muzzleFlashSize,
            muzzleFlashLifetime
        });

        // Schedule reload sound
        reloadScheduled = true;
        reloadTimer = 0.0f;

        Vector3 bulletOrigin = GetPlayerMuzzlePosition(player);
        Vector3 shotDirection = GetPlayerViewForward(player);

        int finalPelletCount = 7;

        if (wasDoubleLoaded)
        {
            doubleLoaded = false;

            SoundManager::GetInstance().Play("doubleShot");

            FireBlunderbuss(
                bulletOrigin,
                shotDirection,
                player.spreadDegrees,
                finalPelletCount,
                1700.0f,
                3.0f,
                false
            );

            FireBlunderbuss(
                bulletOrigin,
                shotDirection,
                player.spreadDegrees * 2.5f,
                finalPelletCount,
                2000.0f,
                3.0f,
                false
            );

            recoil += recoilAmount * 0.75f;

            ApplyPlayerWeaponKickback(camera, 850.0f);
        }
        else
        {
            SoundManager::GetInstance().Play("shotgun");

            FireBlunderbuss(
                bulletOrigin,
                shotDirection,
                player.spreadDegrees,
                finalPelletCount,
                2000.0f,
                3.0f,
                false
            );
        }
    }
}

void Crossbow::Update(float dt)
{
    crossbow.isMoving = player.isMoving;
    harpoonTimer += dt;

    bool readyNow = (harpoonTimer >= harpoonCooldown);
    if (!harpoonReady && readyNow)
    {
        SoundManager::GetInstance().Play("crossbowReload");
    }

    harpoonReady = readyNow;

    if (!player.onBoard){ // dont bob while on board boat
            // --- Bobbing ---
        if (isMoving) {
            bobbingTime += dt * 8.0f;
            bobVertical = sinf(bobbingTime) * 1.0f;
            bobSide     = sinf(bobbingTime * 0.25f) * 1.0f;
        } else {
            bobVertical = Lerp(bobVertical, 0.0f, dt * 5.0f);
            bobSide     = Lerp(bobSide,     0.0f, dt * 5.0f);
        }

    }



    // --- Recoil recovery ---
    recoil = Lerp(recoil, 0.0f, dt * recoilRecoverySpeed);

    // --- Reload delay BEFORE dip ---
    if (state == CrossbowState::Rest && !isReloading) {
        reloadDelayTimer += dt;
        if (reloadDelayTimer >= autoReloadDelay) {
            // Now start the dip
            isReloading        = true;
            reloadPhase        = 0.0f;
            swappedModelMidDip = false;
        }
    }

    // --- Reload dip animation ---
    if (isReloading) {
        reloadPhase += dt * reloadSpeed;

        if (reloadPhase >= 1.0f) {
            reloadPhase  = 1.0f;
            isReloading  = false;
            reloadDip    = 0.0f;
            
            // fully back up and ready to fire again
            state = CrossbowState::Loaded;
        } else {
            float t = reloadPhase;          // 0..1
            float dipCurve = sinf(t * PI);  // 0 → 1 → 0
            reloadDip = dipCurve * reloadDipAmount;

            // Mid-dip: switch to loaded model at the bottom
            if (!swappedModelMidDip && reloadPhase >= 0.8f) { //80 percent reloaded play the sound so it snaps right when it's ready. 
                swappedModelMidDip = true;
                state = CrossbowState::Loaded;  // string is now visually back
                SoundManager::GetInstance().Play("crossbowReload");
            }
        }
    } else {
        reloadDip = Lerp(reloadDip, 0.0f, dt * 10.0f);
    }
}

void MeleeWeapon::UpdateRightSlashMotion(float t)
{
    float speedFactor = 2.0f;  // higher = faster downstroke
    float tFast = Clamp(t * speedFactor, 0.0f, 1.0f);

    float arc = sinf(tFast * (PI * 0.6f));

    swingOffset = arc * swingAmount;

    // tweak vertical so the sword ends low and forward
    float halfArc = arc;

    verticalSwingOffset   = -halfArc * verticalSwingAmount * 2.0f;
    horizontalSwingOffset = -halfArc * horizontalSwingAmount * 3.0f;

    attackForwardOffset = 0.0f;
    attackSideOffset = 0.0f;
    attackVerticalOffset = 0.0f;

    attackYawDeg = 0.0f;
    attackRollDeg = 0.0f;

}

void MeleeWeapon::UpdateLeftSlashMotion(float t)
{
    float speedFactor = 1.0f; //2.0
    float tFast = Clamp(t * speedFactor, 0.0f, 1.0f);

    float arc = sinf(tFast * (PI * 0.6f));

    swingOffset = arc * swingAmount;

    verticalSwingOffset = -arc * verticalSwingAmount * 3.0f;

    // mirrored horizontal sweep
    horizontalSwingOffset = arc * horizontalSwingAmount * 2.0f;

    // left slash starts more to the left side of screen
    attackSideOffset = -8.0f;

    // maybe pull it slightly forward so it does not feel buried in the camera
    attackForwardOffset = 20.0f;

    // maybe raise/lower a touch depending on the model
    attackVerticalOffset = 0.0f;

    // Y axis was the useful one
    attackYawDeg = -20.0f;
    attackRollDeg = 30.0f;
    
}

void MeleeWeapon::UpdateStabMotion(float t)
{
    // t is 0.0 to 1.0 across swingDuration

    float extendEnd = 0.30f;
    float holdEnd   = 0.80f; // hold from 30% to 60% of the stab
    //float retractT  = 0.0f;

    float jab = 0.0f;

    if (t < extendEnd)
    {
        // 0 -> 1 quickly
        float p = t / extendEnd;
        jab = sinf(p * PI * 0.5f); // ease out
    }
    else if (t < holdEnd)
    {
        // stay fully extended
        jab = 1.0f;
    }
    else
    {
        // 1 -> 0
        float p = (t - holdEnd) / (1.0f - holdEnd);
        jab = 1.0f - p;
    }

    swingOffset = jab * 65.0f;

    horizontalSwingOffset = 0.0f;
    verticalSwingOffset = -10.0f;

    attackForwardOffset = 25.0f;
    attackSideOffset = 0.0f;
    attackVerticalOffset = -20.0f;

    attackYawDeg = 0.0f;
    attackRollDeg = 0.0f;
}


void MeleeWeapon::Update(float deltaTime) { //AKA sword
    if (player.activeWeapon != WeaponType::Sword) return;
    meleeWeapon.isMoving = player.isMoving;
    if (!player.onBoard){
        float amplitude = 1.0f;
        bobVertical = sinf(bobbingTime) * amplitude;
        bobSide = sinf(bobbingTime * 0.5f) * amplitude * 0.5f;

    }
    // Smooth transition into and out of block pose
    if (blocking) {
        blockLerp += deltaTime * blockSpeed;
    } else {
        blockLerp -= deltaTime * blockSpeed;
    }
    blockLerp = Clamp(blockLerp, 0.0f, 1.0f);

    attackRollDeg = 0.0f;
    attackYawDeg = 0.0f;
    if (swinging) {
        swingTimer += deltaTime;

        float t = swingTimer / swingDuration;
        t = Clamp(t, 0.0f, 1.0f);

        switch (currentAttack)
        {
            case SwordAttackType::RightSlash:
                UpdateRightSlashMotion(t);
                break;

            case SwordAttackType::LeftSlash:
                UpdateLeftSlashMotion(t);
                break;

            case SwordAttackType::Stab:
                UpdateStabMotion(t);
                break;
        }

        // Delay turning off swinging until next frame
        if (swingTimer >= swingDuration) {
            swinging = false;

        }

                // Hitbox activation window
        if (!hitboxTriggered && swingTimer >= hitWindowStart && swingTimer <= hitWindowEnd) {
            hitboxActive = true;
            hitboxTriggered = true;
            hitboxTimer = 0.0f;
        }
    } else {

        //const float returnSpeed = 25.0f;
        bool comboStillAlive = comboTimer <= comboResetTime && comboIndex > 0;
        float returnSpeed = comboStillAlive ? 8.0f : 25.0f;
  
        swingOffset = Lerp(swingOffset, 0.0f, deltaTime * returnSpeed);
        verticalSwingOffset = Lerp(verticalSwingOffset, 0.0f, deltaTime * returnSpeed);
        horizontalSwingOffset = Lerp(horizontalSwingOffset, 0.0f, deltaTime * returnSpeed);

        attackForwardOffset = Lerp(attackForwardOffset, 0.0f, deltaTime * returnSpeed);
        attackSideOffset = Lerp(attackSideOffset, 0.0f, deltaTime * returnSpeed);
        attackVerticalOffset = Lerp(attackVerticalOffset, 0.0f, deltaTime * returnSpeed);
        attackYawDeg = Lerp(attackYawDeg, 0.0f, deltaTime * returnSpeed);
    }

    timeSinceLastSwing += deltaTime;

    comboTimer += deltaTime;

    if (!swinging && comboTimer > comboResetTime) {
        comboIndex = 0;
    }

    //Hitbox timing
    if (hitboxActive) {
        hitboxTimer += deltaTime;
        if (hitboxTimer > hitboxDuration) {
            hitboxActive = false;
        }
    }else{
        hitboxTimer = 0.0f;
    }


    // 🔹 Smoothly raise weapon from dipped state
    const float equipReturnSpeed = 10.0f; // tweak to taste
    equipDip = Lerp(equipDip, 0.0f, deltaTime * equipReturnSpeed);

    if (isMoving) {
        bobbingTime += deltaTime * 12.0f; 
    } else {
        // Smoothly return to idle
        bobbingTime = 0.0f;
        bobVertical = Lerp(bobVertical, 0.0f, deltaTime * 5.0f);
        bobSide = Lerp(bobSide, 0.0f, deltaTime * 5.0f);
        return;
    }
}

static float Approach(float v, float target, float delta)
{
    if (v < target) return (v + delta > target) ? target : v + delta;
    else            return (v - delta < target) ? target : v - delta;
}

void StartBlunderbussDoubleLoad(Weapon& weapon)
{
    if (player.activeWeapon != WeaponType::Blunderbuss) return;

    // Already primed or currently priming.
    if (weapon.doubleLoaded || weapon.doubleLoadScheduled) return;

    // Optional: don't allow double-load during normal reload sound scheduling.
    // Remove this if you want the player to be able to prime any time.
    if (weapon.reloadScheduled) return;

    weapon.doubleLoadScheduled = true;
    weapon.doubleLoadTimer = 0.0f;

}




void Weapon::Update(float deltaTime) {
    isMoving = player.isMoving;
    float targetBloom = 0.0f;

    if (!isMoving)               targetBloom = 0.0f;   // stopped
    else if (!player.running)    targetBloom = 0.45f;  // walking
    else                         targetBloom = 1.0f;   // running

    float rate = (targetBloom > player.crosshairBloom) ? bloomExpandRate : bloomShrinkRate;

    player.crosshairBloom = Approach(player.crosshairBloom, targetBloom, rate * deltaTime);

    // Right-click primes the blunderbuss for a double shot.
    if (hasDoubleShot && player.activeWeapon == WeaponType::Blunderbuss &&
        IsMouseButtonPressed(MOUSE_RIGHT_BUTTON))
    {
        StartBlunderbussDoubleLoad(*this);
    }

    // Handle double-load animation/timer.
    if (doubleLoadScheduled)
    {
        doubleLoadTimer += deltaTime;

        // Keep the weapon dipping while loading.
        reloadDip = Lerp(reloadDip, doubleLoadDipAmount, deltaTime * 20.0f);

        if (doubleLoadTimer >= doubleLoadDelay)
        {
            doubleLoadScheduled = false;
            doubleLoaded = true;
            doubleLoadTimer = 0.0f;

            // Optional: a second little confirmation click/sound.
            SoundManager::GetInstance().Play("reload2"); //shotgun chk-chk
        }
    }


    // Handle delayed reload sound
    if (reloadScheduled) {
        reloadTimer += deltaTime; //you can still reload while weapon isn't equipped, this is by design
        if (reloadTimer >= reloadDelay) {

            SoundManager::GetInstance().Play("reload");
            reloadScheduled = false;
        }

        if (reloadTimer > 0.5f){
            reloadDip = Lerp(reloadDip, 20.0f, deltaTime * 20.0f); // dip fast
        }
    }

    if (player.activeWeapon != WeaponType::Blunderbuss) return; //dont update the rest if not equipped. 

    if (!player.onBoard){
        float amplitude = 0.5f;
        bobVertical = sinf(bobbingTime) * amplitude;
        bobSide = sinf(bobbingTime * 0.5f) * amplitude * 0.5f;

    }


    if (recoil > 0.0f) { 
        recoil -= recoilRecoverySpeed * deltaTime; 
        if (recoil < 0.0f) 
        recoil = 0.0f; 
    }

    if (flashTimer > 0.0f) {
        flashTimer -= deltaTime;
        if (flashTimer <= 0.0f) {
            flashTriggered = false;  // turn off after visible frame
        }
    }



    if (reloadDip > 0.0f) {
        reloadDip -= 100.0f * deltaTime; 
        if (reloadDip < 0.0f) reloadDip = 0.0f;
    }

    if (isMoving) {
        bobbingTime += deltaTime * 12.0f; 
    }  else {
        // Smoothly return to idle (but keep updating crosshairBloom/spread)
        bobbingTime = 0.0f;
        bobVertical = Lerp(bobVertical, 0.0f, deltaTime * 5.0f);
        bobSide     = Lerp(bobSide, 0.0f, deltaTime * 5.0f);
    }

}


void DrawModelOutlinePass(
    Model& model,
    Shader& outlineShader,
    int locOutlineWidth,
    int locOutlineColor,
    Vector3 position,
    Vector3 rotationAxis,
    float rotationAngle,
    Vector3 scale,
    float outlineWidth,
    Color outlineColor
)
{
    SetShaderValue(
        outlineShader,
        locOutlineWidth,
        &outlineWidth,
        SHADER_UNIFORM_FLOAT
    );

    Vector4 color = ColorNormalize(outlineColor);

    SetShaderValue(
        outlineShader,
        locOutlineColor,
        &color,
        SHADER_UNIFORM_VEC4
    );

    std::vector<Shader> oldShaders;
    oldShaders.resize((size_t)model.materialCount);

    for (int i = 0; i < model.materialCount; ++i)
    {
        oldShaders[(size_t)i] = model.materials[i].shader;
        model.materials[i].shader = outlineShader;
    }

    rlEnableBackfaceCulling();
    rlSetCullFace(RL_CULL_FACE_FRONT);

    DrawModelEx(
        model,
        position,
        rotationAxis,
        rotationAngle,
        scale,
        WHITE
    );

    rlSetCullFace(RL_CULL_FACE_BACK);

    for (int i = 0; i < model.materialCount; ++i)
    {
        model.materials[i].shader = oldShaders[(size_t)i];
    }
    rlDisableBackfaceCulling();
    rlSetCullFace(RL_CULL_FACE_BACK);
}

void Weapon::DrawThirdPerson()
{
    // Use yaw-only forward for where the weapon sits relative to the body.
    Vector3 bodyForward = player.forward;
    bodyForward.y = 0.0f;
    bodyForward = Vector3Normalize(bodyForward);

    Vector3 worldUp = { 0.0f, 1.0f, 0.0f };

    Vector3 bodyRight = Vector3Normalize(
        Vector3CrossProduct(bodyForward, worldUp)
    );

    // Use lookForward for the weapon's aiming rotation.
    Vector3 aimForward = Vector3Normalize(player.lookForward);

    // Separate third-person offsets. These will need tuning.
    const float thirdPersonForward = 10.0f;
    const float thirdPersonSide = 10.0f;
    const float thirdPersonHeight = 0.0f;

    Vector3 gunPos = player.position;
    gunPos = Vector3Add(
        gunPos,
        Vector3Scale(bodyForward, thirdPersonForward)
    );
    gunPos = Vector3Add(
        gunPos,
        Vector3Scale(bodyRight, thirdPersonSide)
    );
    gunPos.y += thirdPersonHeight;

    // Rotate the weapon toward the player's aim direction,
    // rather than toward the camera.
    Matrix lookAt = MatrixLookAt(
        gunPos,
        Vector3Add(gunPos, aimForward),
        worldUp
    );

    Matrix gunRotation = MatrixInvert(lookAt);
    Quaternion q = QuaternionFromMatrix(gunRotation);

    float clampedW = Clamp(q.w, -1.0f, 1.0f);
    float angle = 2.0f * acosf(clampedW);
    float angleDeg = angle * RAD2DEG;

    float sinTheta = sqrtf(fmaxf(0.0f, 1.0f - clampedW * clampedW));

    Vector3 axis = {
        1.0f,
        0.0f,
        0.0f
    };

    if (sinTheta >= 0.001f)
    {
        axis = {
            q.x / sinTheta,
            q.y / sinTheta,
            q.z / sinTheta
        };
    }

    muzzlePos = Vector3Add(
        gunPos,
        Vector3Scale(aimForward, 40.0f)
    );

    Color tint = TintFromDarkness(weaponDarkness);

    // Third-person scale will probably need to differ considerably
    // from the first-person viewmodel scale.
    const Vector3 thirdPersonScale = Vector3Scale(scale, 0.6f);

    if (doubleLoaded)
    {
        DrawModelOutlinePass(
            model,
            ShaderSetup::gOutline.shader,
            ShaderSetup::gOutline.locOutlineWidth,
            ShaderSetup::gOutline.locOutlineColor,
            gunPos,
            axis,
            angleDeg,
            thirdPersonScale,
            0.05f,
            Color{ 255, 40, 30, 255 }
        );
    }

    DrawModelEx(
        model,
        gunPos,
        axis,
        angleDeg,
        thirdPersonScale,
        tint
    );
}





void Weapon::DrawFirstPerson(const Camera& camera) {
    // === Camera rotation math ===
    Matrix lookAt = MatrixLookAt(camera.position, camera.target, { 0, 1, 0 });
    Matrix gunRotation = MatrixInvert(lookAt);
    Quaternion q = QuaternionFromMatrix(gunRotation);

    float angle = 2.0f * acosf(q.w);
    float angleDeg = angle * RAD2DEG;
    float sinTheta = sqrtf(1.0f - q.w * q.w);
    Vector3 axis = (sinTheta < 0.001f) ? Vector3{1, 0, 0} : Vector3{ q.x / sinTheta, q.y / sinTheta, q.z / sinTheta };

    // === Camera basis vectors ===
    Vector3 camForward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camForward, { 0, 1, 0 }));
    Vector3 camUp = { 0, 1, 0 };

    // === Aspect ratio correction ===
    float screenAspect = (float)GetScreenWidth() / (float)GetScreenHeight();
    float baseAspect = 16.0f / 9.0f;

    float aspectCorrection = (baseAspect - screenAspect) * 10.0f;  // Tune this multiplier
    float correctedSideOffset = sideOffset - aspectCorrection;

    // === Gun positioning ===
    float dynamicForward = forwardOffset - recoil;
    float dynamicVertical = verticalOffset - reloadDip + bobVertical;

    Vector3 gunPos = camera.position;
    gunPos = Vector3Add(gunPos, Vector3Scale(camForward, dynamicForward));
    gunPos = Vector3Add(gunPos, Vector3Scale(camRight, correctedSideOffset + bobSide));
    gunPos = Vector3Add(gunPos, Vector3Scale(camUp, dynamicVertical));

    // === Muzzle position and drawing ===
    muzzlePos = Vector3Add(gunPos, Vector3Scale(camForward, 40.0f));

    Color tint = WHITE;

    if (!isDungeon){ //when outdoors, tint weapon darker at night. 
        tint = TintFromDarkness(ShaderSetup::gSky.skyTransition, WHITE);
    }

    if (doubleLoaded){
        DrawModelOutlinePass(
            model,
            ShaderSetup::gOutline.shader,
            ShaderSetup::gOutline.locOutlineWidth,
            ShaderSetup::gOutline.locOutlineColor,
            gunPos,
            axis,
            angleDeg,
            scale,
            0.05f, //THICKNESS
            Color{ 255, 40, 30, 255 }
        );

    }

    DrawModelEx(model, gunPos, axis, angleDeg, scale, tint);

}

void MeleeWeapon::DrawThirdPerson()
{
    Vector3 worldUp = { 0.0f, 1.0f, 0.0f };

    // Yaw-only direction keeps the sword attached to the player's body.
    Vector3 bodyForward = player.forward;
    bodyForward.y = 0.0f;

    if (Vector3LengthSqr(bodyForward) < 0.001f)
    {
        bodyForward = { 0.0f, 0.0f, 1.0f };
    }

    bodyForward = Vector3Normalize(bodyForward);

    Vector3 bodyRight = Vector3Normalize(
        Vector3CrossProduct(bodyForward, worldUp)
    );

    // These are separate from the first-person offsets.
    // Tune these based on the size of the eventual player model.
    const float thirdPersonForwardOffset = 50.0f;
    const float thirdPersonSideOffset = 20.0f;
    const float thirdPersonVerticalOffset = 0.0f;

    // Keep your existing pose blending.
    float blendedForward = Lerp(
        thirdPersonForwardOffset,
        thirdPersonForwardOffset + blockForwardOffset,
        blockLerp
    );

    float blendedSide = Lerp(
        thirdPersonSideOffset,
        thirdPersonSideOffset + blockSideOffset,
        blockLerp
    );

    float blendedVertical = Lerp(
        thirdPersonVerticalOffset,
        thirdPersonVerticalOffset + blockVerticalOffset,
        blockLerp
    );

    // Reuse the existing animation offsets.
    blendedForward += swingOffset;
    blendedSide += horizontalSwingOffset;
    blendedVertical += verticalSwingOffset;

    blendedForward += attackForwardOffset;
    blendedSide += attackSideOffset;
    blendedVertical += attackVerticalOffset;

    // Bob will probably need to be reduced or removed in third person.
    blendedVertical += bobVertical * 0.25f;
    blendedSide += bobSide * 0.25f;

    blendedVertical -= equipDip;

    Vector3 swordPos = player.position;

    swordPos = Vector3Add(
        swordPos,
        Vector3Scale(bodyForward, blendedForward)
    );

    swordPos = Vector3Add(
        swordPos,
        Vector3Scale(bodyRight, blendedSide)
    );

    swordPos = Vector3Add(
        swordPos,
        Vector3Scale(worldUp, blendedVertical)
    );

    // Build the basic sword rotation from the player's facing direction.
    Matrix lookAt = MatrixLookAt(
        swordPos,
        Vector3Add(swordPos, bodyForward),
        worldUp
    );

    Matrix playerRotation = MatrixInvert(lookAt);

    // Keep your current permanent and attack-specific rotations.
    Matrix baseRoll = MatrixRotateZ(baseRollDeg * DEG2RAD);
    Matrix attackYaw = MatrixRotateY(attackYawDeg * DEG2RAD);
    Matrix attackRoll = MatrixRotateZ(attackRollDeg * DEG2RAD);

    Matrix extraRot = MatrixMultiply(baseRoll, attackYaw);
    extraRot = MatrixMultiply(attackRoll, extraRot);

    Matrix finalRot = MatrixMultiply(extraRot, playerRotation);
    Quaternion finalQ = QuaternionFromMatrix(finalRot);

    float clampedW = Clamp(finalQ.w, -1.0f, 1.0f);
    float finalAngle = 2.0f * acosf(clampedW);
    float finalAngleDeg = finalAngle * RAD2DEG;

    float finalSinTheta = sqrtf(
        fmaxf(0.0f, 1.0f - clampedW * clampedW)
    );

    Vector3 finalAxis = { 1.0f, 0.0f, 0.0f };

    if (finalSinTheta >= 0.001f)
    {
        finalAxis = {
            finalQ.x / finalSinTheta,
            finalQ.y / finalSinTheta,
            finalQ.z / finalSinTheta
        };
    }

    Color tint = TintFromDarkness(weaponDarkness);

    // The first-person sword may be intentionally oversized.
    Vector3 thirdPersonScale = Vector3Scale(scale, 0.6f);

    DrawModelEx(
        model,
        swordPos,
        finalAxis,
        finalAngleDeg,
        thirdPersonScale,
        tint
    );
}

void MeleeWeapon::Draw(const Camera& camera) {

    if (CameraSystem::Get().GetMode() == CamMode::ThirdPerson)
    {
        DrawThirdPerson();
        return;
    }
    Matrix lookAt = MatrixLookAt(camera.position, camera.target, { 0, 1, 0 });
    Matrix swordRotation = MatrixInvert(lookAt);
    Quaternion q = QuaternionFromMatrix(swordRotation);

    Vector3 camForward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camForward, { 0, 1, 0 }));
    Vector3 camUp = { 0, 1, 0 };

    // === Blend offsets between normal and block pose ===
    float blendedForward = Lerp(forwardOffset, blockForwardOffset, blockLerp);
    float blendedSide = Lerp(sideOffset, blockSideOffset, blockLerp);
    float blendedVertical = Lerp(verticalOffset, blockVerticalOffset, blockLerp);

    // === Apply swing arc if not blocking ===
    blendedForward += swingOffset;
    blendedSide += horizontalSwingOffset;
    blendedVertical += verticalSwingOffset + bobVertical;

    blendedForward += attackForwardOffset;
    blendedSide += attackSideOffset;
    blendedVertical += attackVerticalOffset;

    // 🔹 Apply equip dip (positive = push sword *down*)
    blendedVertical -= equipDip;

    // === Final sword position ===
    //Vector3 swordPos = camera.position;
    Vector3 swordPos = {camera.position.x, camera.position.y-5, camera.position.z};
    swordPos = Vector3Add(swordPos, Vector3Scale(camForward, blendedForward));
    swordPos = Vector3Add(swordPos, Vector3Scale(camRight, blendedSide + bobSide));
    swordPos = Vector3Add(swordPos, Vector3Scale(camUp, blendedVertical));

    Color tint = WHITE;

    if (!isDungeon){ //when outdoors, tint weapon darker at night. 
        tint = TintFromDarkness(ShaderSetup::gSky.skyTransition, WHITE);
    }

    Matrix cameraRot = QuaternionToMatrix(q);

    // Permanent idle/model correction
    Matrix baseRoll = MatrixRotateZ(baseRollDeg * DEG2RAD);

    // Attack-specific rotations
    Matrix attackYaw = MatrixRotateY(attackYawDeg * DEG2RAD);
    Matrix attackRoll = MatrixRotateZ(attackRollDeg * DEG2RAD);

    // Combined weapon-local rotation
    Matrix extraRot = MatrixMultiply(baseRoll, attackYaw);
    extraRot = MatrixMultiply(attackRoll, extraRot);

    Matrix finalRot = MatrixMultiply(extraRot, cameraRot);

    Quaternion finalQ = QuaternionFromMatrix(finalRot);

    float finalAngle = 2.0f * acosf(finalQ.w);
    float finalAngleDeg = finalAngle * RAD2DEG;
    float finalSinTheta = sqrtf(1.0f - finalQ.w * finalQ.w);

    Vector3 finalAxis = (finalSinTheta < 0.001f)
        ? Vector3{1, 0, 0}
        : Vector3{
            finalQ.x / finalSinTheta,
            finalQ.y / finalSinTheta,
            finalQ.z / finalSinTheta
        };

    DrawModelEx(model, swordPos, finalAxis, finalAngleDeg, scale, tint);

}

void Weapon::Draw(const Camera& camera)
{
    if (CameraSystem::Get().GetMode() == CamMode::ThirdPerson)
    {
        DrawThirdPerson();
        return;
    }

    DrawFirstPerson(camera);
}

void MeleeWeapon::StartBlock() {
    blocking = true;
    swinging = false; // cancel any swings
}

void MeleeWeapon::EndBlock() {
    blocking = false;
}

void MeleeWeapon::StartSwing(Camera& camera) {
    (void)camera;
    bool comboStillAlive = comboTimer <= comboResetTime && comboIndex > 0;
    float requiredCooldown = comboStillAlive ? comboCooldown : normalCooldown;

    if (timeSinceLastSwing >= requiredCooldown && !blocking)  {
        PlaySwipe();

             // Choose which attack this swing is
        currentAttack = GetComboAttack(comboIndex);

        //player swipe with code triggers here. 
        SpawnSwordSlashForAttack(currentAttack);
        // Reset combo timer because we successfully continued/started the chain
        comboTimer = 0.0f;
        
        player.attackId++; //for unique id each attack
        swinging = true;
        swingTimer = 0.0f;
        timeSinceLastSwing = 0.0f;
        player.meleeVolume.attackId = player.attackId;
        hitboxActive = false;
        hitboxTimer = 0.0f;
        hitboxTriggered = false;

        // Advance combo for next click
        comboIndex++;

        if (comboIndex > 2) {
            comboIndex = 0;
        }

    }
}

void MeleeWeapon::PlaySwipe(){

    static std::vector<std::string> swipes = {"swipe1", "swipe2", "swipe3"};
    static int lastIndex = -1;

    int index;
    do {
        index = GetRandomValue(0, swipes.size() - 1);
    } while (index == lastIndex && swipes.size() > 1);  // avoid repeat if more than 1

    lastIndex = index;
    std::string stepKey = swipes[index];

    SoundManager::GetInstance().Play(stepKey);

}



static void DestroyDestructiblesAlongBolt(Vector3 start, Vector3 end)
{
    float distance = Vector3Distance(start, end);
    int steps = std::max(1, static_cast<int>(ceilf(distance / 10.0f)));
    const float radius = 25.0f;

    for (int i = 0; i <= steps; ++i) {
        float t = static_cast<float>(i) / steps;
        Vector3 position = Vector3Lerp(start, end, t);

        while (DestroySpiderWebAtCollision(position, radius)) {}
        while (DestroyBarrelAtCollision(position, radius)) {}
    }
}


void MagicStaff::FireChainLightning()
{
    Vector3 origin = GetPlayerMuzzlePosition(player);
    Vector3 forward = Vector3Normalize(player.lookForward);
    Vector3 targetPoint = Vector3Add(origin, Vector3Scale(forward, 3000.0f));

    const float range = 4000.0f;
    const float crystalRange = 6000.0f;
    const float coneThreshold = cosf(25.0f * DEG2RAD);

    float bestAlignment = coneThreshold;
    Character* target = nullptr;
    bool targetingCrystal = false;

    // Search for enemy targets
    for (Character* enemy : enemyPtrs)
    {
        if (!enemy) continue;
        if (enemy->isDead) continue;

        Vector3 enemyPosition = enemy->position;

        Vector3 toEnemy = Vector3Subtract(
            enemyPosition, player.position
        );

        float distance = Vector3Length(toEnemy);

        if (distance > range || distance < 0.001f)
            continue;

        Vector3 direction = Vector3Scale(toEnemy, 1.0f / distance);
        float alignment = Vector3DotProduct(forward, direction);

        if (alignment <= bestAlignment) continue;

        if (isDungeon && !DDAHasLineOfSightWorld(origin, enemyPosition))
            continue;

        bestAlignment = alignment;
        targetPoint = enemyPosition;
        target = enemy;
    }

    // Only search for crystals if no enemy was targeted
    if (!target)
    {
        for (const SwitchTile& st : switches)
        {
            if (st.kind != SwitchKind::CrystalSwitch)
                continue;

            Vector3 crystalCenter = Vector3Scale(
                Vector3Add(st.box.min, st.box.max), 0.5f
            );

            Vector3 toCrystal = Vector3Subtract(
                crystalCenter, player.position
            );

            float distance = Vector3Length(toCrystal);

            if (distance > crystalRange || distance < 0.001f)
                continue;

            Vector3 direction = Vector3Scale(toCrystal, 1.0f / distance);
            float alignment = Vector3DotProduct(forward, direction);

            if (alignment <= bestAlignment) continue;

            if (isDungeon && !DDAHasLineOfSightWorld(origin, crystalCenter))
                continue;

            bestAlignment = alignment;
            targetPoint = crystalCenter;
            targetingCrystal = true;
        }
    }

    // No target found, clip against world geometry
    if (!target && !targetingCrystal)
    {
        targetPoint = ClipLightningToWorld(origin, targetPoint);
    }

    DestroyDestructiblesAlongBolt(origin, targetPoint);
    DamageSpiderEggsAlongBolt(origin, targetPoint, 150.0f);

    float damage = 150.0f;

    activeChainLightnings.emplace_back(
        origin, targetPoint, target, damage
    );
}


//void MagicStaff::FireChainLightning()
// {
//     Vector3 origin = GetPlayerMuzzlePosition(player);
//     Vector3 forward = Vector3Normalize(player.lookForward);
//     Vector3 targetPoint = Vector3Add(origin, Vector3Scale(forward, 3000.0f));

//     const float range = 4000.0f;
//     const float coneThreshold = cosf(25.0f * DEG2RAD);

//     float bestAlignment = coneThreshold;
//     Character* target = nullptr;

//     for (Character* enemy : enemyPtrs) {
//         if (!enemy) continue;
//         if (enemy->isDead) continue;

//         Vector3 enemyPosition = enemy->position; // Use your enemy's aim point.
//         Vector3 toEnemy = Vector3Subtract(enemyPosition, player.position);
//         float distance = Vector3Length(toEnemy);

//         if (distance > range || distance < 0.001f) continue;

//         Vector3 direction = Vector3Scale(toEnemy, 1.0f / distance);
//         float alignment = Vector3DotProduct(forward, direction);

//         if (alignment <= bestAlignment) continue;

//         //if (!DDAHasLineOfSightWorld(origin, enemyPosition)) continue;

//         if (isDungeon && !DDAHasLineOfSightWorld(origin, enemyPosition)) continue;

//         bestAlignment = alignment;
//         targetPoint = enemyPosition;
//         target = enemy;
//     }

//     if (!target) {
//         targetPoint = ClipLightningToWorld(origin, targetPoint); //lightning world collision
 
//     }

//     DestroyDestructiblesAlongBolt(origin, targetPoint);
//     DamageSpiderEggsAlongBolt(origin, targetPoint, 150.0f);

//     float damage = 150.0f;
//     activeChainLightnings.emplace_back(origin, targetPoint, target, damage);
// }


void MagicStaff::Fire(const Camera& camera) {
    if (player.activeWeapon != WeaponType::MagicStaff) return;

    (void)camera;

    const float cooldown = (magicType == MagicType::MagicMissile)
        ? missileCooldown
        : fireCooldown;

    if (GetTime() - lastFired < cooldown) return;

    if (magicType == MagicType::MagicMissile){
        if (player.currentMana >= 3){
            player.currentMana -= 3;
        }else{
            return;
        }
    }else{
        if (player.currentMana >= 10){
            player.currentMana -= 10;
        }else{
            return;
        }
    }

    lastFired = GetTime();
    recoil = Clamp(recoil + recoilAmount, 0.0f, maxRecoil);

    //only show muzzle flash for fire and ice. 
    bool flash = (magicType == MagicType::Fireball || magicType == MagicType::Iceball);

    if (flash){
        muzzlePos = GetPlayerMuzzlePosition(player); //no muzzle flash for missiles.

        activeMuzzleFlashes.push_back({
                muzzlePos,
                R.GetTexture("muzzleFlash"),
                flashSize,
                0.1f  // lifetime in seconds
        });
        
    }


    Vector3 targetPoint = Vector3Add(player.position, Vector3Scale(player.lookForward, 1000.0f));
    Vector3 missileTargetPoint = Vector3Add(player.position, Vector3Scale(player.lookForward, 4000.0f));

    if (magicType == MagicType::Fireball){
        FireFireball(muzzlePos, targetPoint, 2000, 10.0f, false, false, false);
    } else if (magicType == MagicType::Iceball){
        FireIceball(muzzlePos, targetPoint, 2000, 10.0f, false, false);
    }else if (magicType == MagicType::MagicMissile){
        FireMagicMissiles(muzzlePos, player.lookForward, missileTargetPoint, false);
    }else if (magicType == MagicType::ChainLightning){
        FireChainLightning();
    }
    
}

void MagicStaff::PlaySwipe(){

    static std::vector<std::string> swipes = {"swipe1", "swipe2", "swipe3"};
    static int lastIndex = -1;

    int index;
    do {
        index = GetRandomValue(0, swipes.size() - 1);
    } while (index == lastIndex && swipes.size() > 1);  // avoid repeat if more than 1

    lastIndex = index;
    std::string stepKey = swipes[index];
    SoundManager::GetInstance().Play(stepKey);

}

void MagicStaff::StartSwing(Camera& camera) {
    (void)camera;
    if (swinging || timeSinceLastSwing < cooldown) return;
    PlaySwipe();
    player.attackId++;
    swinging = true;
    swingDuration = 0.15;
    swingTimer = 0.0f;
    hitboxActive = false;
    hitboxTriggered = false;
    timeSinceLastSwing = 0.0f;
    //spawn slash effect
    Vector2 basePos = { GetScreenWidth() * 0.70f, GetScreenHeight() * 0.50f };
    SpawnSwordSlash(basePos);


    // Apply initial swing offsets
    swingOffset = -swingAmount;
    verticalSwingOffset = -verticalSwingAmount;
    horizontalSwingOffset = -horizontalSwingAmount;

}


void MagicStaff::Update(float deltaTime) {
    hitboxActive = false;
    if (player.activeWeapon != WeaponType::MagicStaff) return;
    magicStaff.isMoving = player.isMoving;
    if (!player.onBoard){
        float amplitude = 2.0f;
        bobVertical = sinf(bobbingTime) * amplitude;
        bobSide = sinf(bobbingTime * 0.5f) * amplitude * 0.5f;

    }


    // Melee swing timer
    if (swinging)
    {
        swingTimer += deltaTime;
        hitboxActive = true;

        if (swingTimer >= swingDuration)
        {
            swinging = false;
            hitboxActive = false;
            hitboxTriggered = false;
            swingTimer = 0.0f;
        }
    }


    timeSinceLastSwing += deltaTime;

    // Recoil recovery
    recoil -= recoilRecoverySpeed * deltaTime;
    if (recoil < 0.0f) recoil = 0.0f;

    // Muzzle flash
    flashTimer -= deltaTime;
    if (flashTimer < 0.0f) flashTimer = 0.0f;

    swingOffset = Lerp(swingOffset, 0.0f, deltaTime * 10.0f);
    verticalSwingOffset = Lerp(verticalSwingOffset, 0.0f, deltaTime * 10.0f);
    horizontalSwingOffset = Lerp(horizontalSwingOffset, 0.0f, deltaTime * 10.0f);

    // 🔹 Smoothly raise weapon from dipped state
    const float equipReturnSpeed = 10.0f; // tweak to taste
    equipDip = Lerp(equipDip, 0.0f, deltaTime * equipReturnSpeed);

    if (isMoving) {
        bobbingTime += deltaTime * 12.0f; 
    } else {
        // Smoothly return to idle
        bobbingTime = 0.0f;
        bobVertical = Lerp(bobVertical, 0.0f, deltaTime * 5.0f);
        bobSide = Lerp(bobSide, 0.0f, deltaTime * 5.0f);
        return;
    }


}

void MagicStaff::DrawThirdPerson()
{
    const Vector3 worldUp = { 0.0f, 1.0f, 0.0f };

    // Yaw-only body direction for positioning the staff.
    Vector3 bodyForward = player.forward;
    bodyForward.y = 0.0f;

    if (Vector3LengthSqr(bodyForward) < 0.001f)
    {
        bodyForward = { 0.0f, 0.0f, 1.0f };
    }

    bodyForward = Vector3Normalize(bodyForward);

    Vector3 bodyRight = Vector3Normalize(
        Vector3CrossProduct(bodyForward, worldUp)
    );

    // Full pitch/yaw direction for aiming the staff.
    Vector3 aimForward = player.lookForward;

    if (Vector3LengthSqr(aimForward) < 0.001f)
    {
        aimForward = bodyForward;
    }

    aimForward = Vector3Normalize(aimForward);

    // Third-person base position.
    // Tune these until the staff appears near the player's hand.
    const float thirdPersonForwardOffset = 25.0f;
    const float thirdPersonSideOffset = 32.0f;
    const float thirdPersonVerticalOffset = 0.0f;

    const float animationScale = 0.5f;
    const float bobScale = 0.25f;

    float finalForward =
        thirdPersonForwardOffset +
        swingOffset * animationScale -
        recoil * animationScale;

    float finalSide =
        thirdPersonSideOffset +
        horizontalSwingOffset * animationScale +
        bobSide * bobScale;

    float finalVertical =
        thirdPersonVerticalOffset +
        verticalSwingOffset * animationScale -
        reloadDip * animationScale +
        bobVertical * bobScale -
        equipDip * animationScale;

    Vector3 staffPos = player.position;

    staffPos = Vector3Add(
        staffPos,
        Vector3Scale(bodyForward, finalForward)
    );

    staffPos = Vector3Add(
        staffPos,
        Vector3Scale(bodyRight, finalSide)
    );

    staffPos = Vector3Add(
        staffPos,
        Vector3Scale(worldUp, finalVertical)
    );

    // Point the staff toward the player's aim.
    Matrix lookAt = MatrixLookAt(
        staffPos,
        Vector3Add(staffPos, aimForward),
        worldUp
    );

    Matrix staffRotation = MatrixInvert(lookAt);
    Quaternion q = QuaternionFromMatrix(staffRotation);

    float clampedW = Clamp(q.w, -1.0f, 1.0f);

    float angle = 2.0f * acosf(clampedW);
    float angleDeg = angle * RAD2DEG;

    float sinTheta = sqrtf(
        fmaxf(0.0f, 1.0f - clampedW * clampedW)
    );

    Vector3 axis = { 1.0f, 0.0f, 0.0f };

    if (sinTheta >= 0.001f)
    {
        axis = {
            q.x / sinTheta,
            q.y / sinTheta,
            q.z / sinTheta
        };
    }

    // Spawn magic slightly ahead of the staff.
    muzzlePos = Vector3Add(
        staffPos,
        Vector3Scale(aimForward, 40.0f)
    );

    Color tint = TintFromDarkness(weaponDarkness);

    // First-person models are often oversized.
    Vector3 thirdPersonScale = Vector3Scale(scale, 0.6f);

    DrawModelEx(
        model,
        staffPos,
        axis,
        angleDeg,
        thirdPersonScale,
        tint
    );
}

void MagicStaff::Draw(const Camera& camera) {

    if (CameraSystem::Get().GetMode() == CamMode::ThirdPerson)
    {
        DrawThirdPerson();
        return;
    }
    // Camera orientation basis
    Matrix lookAt = MatrixLookAt(camera.position, camera.target, { 0, 1, 0 });
    Matrix staffRotation = MatrixInvert(lookAt);
    Quaternion q = QuaternionFromMatrix(staffRotation);

    float angle = 2.0f * acosf(q.w);
    float angleDeg = angle * RAD2DEG;
    float sinTheta = sqrtf(1.0f - q.w * q.w);
    Vector3 axis = (sinTheta < 0.001f) ? Vector3{1, 0, 0} : Vector3{ q.x / sinTheta, q.y / sinTheta, q.z / sinTheta };

    Vector3 camForward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camForward, { 0, 1, 0 }));
    Vector3 camUp = { 0, 1, 0 };

    // === Apply swing arc offsets ===
    float finalForward = forwardOffset + swingOffset - recoil;
    float finalSide = sideOffset + horizontalSwingOffset;
    float finalVertical = verticalOffset + verticalSwingOffset - reloadDip + bobVertical;

        // 🔹 Apply equip dip (positive = push sword *down*)
    finalVertical -= equipDip;

    // === Final staff position ===
    Vector3 staffPos = camera.position;
    staffPos = Vector3Add(staffPos, Vector3Scale(camForward, finalForward));
    staffPos = Vector3Add(staffPos, Vector3Scale(camRight, finalSide + bobSide));
    staffPos = Vector3Add(staffPos, Vector3Scale(camUp, finalVertical));

    muzzlePos = Vector3Add(staffPos, Vector3Scale(camForward, 40.0f));
    Color tint = WHITE;

    if (!isDungeon){ //when outdoors, tint weapon darker at night. 
        tint = TintFromDarkness(ShaderSetup::gSky.skyTransition, WHITE);
    }
    
    DrawModelEx(model, staffPos, axis, angleDeg, scale, tint);


}

void Crossbow::DrawThirdPerson()
{
    Vector3 worldUp = { 0.0f, 1.0f, 0.0f };

    // Body-facing direction for where the weapon sits on the player.
    Vector3 bodyForward = player.forward;
    bodyForward.y = 0.0f;

    if (Vector3LengthSqr(bodyForward) < 0.001f)
    {
        bodyForward = { 0.0f, 0.0f, 1.0f };
    }

    bodyForward = Vector3Normalize(bodyForward);

    Vector3 bodyRight = Vector3Normalize(
        Vector3CrossProduct(bodyForward, worldUp)
    );

    // Aim direction for where the crossbow points.
    Vector3 aimForward = player.lookForward;

    if (Vector3LengthSqr(aimForward) < 0.001f)
    {
        aimForward = bodyForward;
    }

    aimForward = Vector3Normalize(aimForward);

    // These are new third-person attachment offsets.
    // Tune until it looks like it sits near the player's hands/chest.
    const float thirdPersonForwardOffset = 10.0f;
    const float thirdPersonSideOffset = 24.0f;
    const float thirdPersonVerticalOffset = 0.0f;

    // Tone down first-person animation a bit for third person.
    float dynamicForward = thirdPersonForwardOffset - (recoil * 0.5f);
    float dynamicSide = thirdPersonSideOffset + (bobSide * 0.25f);
    float dynamicVertical = thirdPersonVerticalOffset + (bobVertical * 0.25f) - (reloadDip * 0.5f);

    Vector3 weaponPos = player.position;
    weaponPos = Vector3Add(weaponPos, Vector3Scale(bodyForward, dynamicForward));
    weaponPos = Vector3Add(weaponPos, Vector3Scale(bodyRight, dynamicSide));
    weaponPos = Vector3Add(weaponPos, Vector3Scale(worldUp, dynamicVertical));

    // Rotate the model toward where the player is aiming.
    Matrix lookAt = MatrixLookAt(
        weaponPos,
        Vector3Add(weaponPos, aimForward),
        worldUp
    );

    Matrix weaponRotation = MatrixInvert(lookAt);
    Quaternion q = QuaternionFromMatrix(weaponRotation);

    float clampedW = Clamp(q.w, -1.0f, 1.0f);
    float angle = 2.0f * acosf(clampedW);
    float angleDeg = angle * RAD2DEG;

    float sinTheta = sqrtf(fmaxf(0.0f, 1.0f - clampedW * clampedW));

    Vector3 axis = { 1.0f, 0.0f, 0.0f };
    if (sinTheta >= 0.001f)
    {
        axis = {
            q.x / sinTheta,
            q.y / sinTheta,
            q.z / sinTheta
        };
    }

    // For now, just put the muzzle a little way forward along the aim vector.
    // This is often easier than trying to rotate a local offset until the model is finalized.
    muzzlePos = Vector3Add(weaponPos, Vector3Scale(aimForward, 40.0f));

    Color tint = TintFromDarkness(weaponDarkness);

    Model& m = (state == CrossbowState::Loaded) ? loadedModel : restModel;

    // Viewmodel scale is often too large for third person.
    Vector3 thirdPersonScale = Vector3Scale(scale, 0.6f);

    DrawModelEx(m, weaponPos, axis, angleDeg, thirdPersonScale, tint);
}


void Crossbow::Draw(const Camera& camera) {

    if (CameraSystem::Get().GetMode() == CamMode::ThirdPerson)
    {
        DrawThirdPerson();
        return;
    }

    // === Camera rotation math ===
    Matrix lookAt = MatrixLookAt(camera.position, camera.target, { 0, 1, 0 });
    Matrix gunRotation = MatrixInvert(lookAt);
    Quaternion q = QuaternionFromMatrix(gunRotation);

    float angle = 2.0f * acosf(q.w);
    float angleDeg = angle * RAD2DEG;
    float sinTheta = sqrtf(fmaxf(0.0f, 1.0f - q.w * q.w));
    Vector3 axis = (sinTheta < 0.001f)
        ? Vector3{ 1, 0, 0 }
        : Vector3{ q.x / sinTheta, q.y / sinTheta, q.z / sinTheta };

    // === Camera basis vectors ===
    Vector3 camForward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    Vector3 camRight   = Vector3Normalize(Vector3CrossProduct(camForward, { 0, 1, 0 }));
    Vector3 camUp      = Vector3CrossProduct(camRight, camForward);

    //Vector3 camDir = Vector3Normalize(Vector3Subtract(camera.target, camera.position));

    // === Aspect ratio correction ===
    float screenAspect = (float)GetScreenWidth() / (float)GetScreenHeight();
    float baseAspect   = 16.0f / 9.0f;

    float aspectCorrection    = (baseAspect - screenAspect) * 10.0f;
    float correctedSideOffset = sideOffset - aspectCorrection;

    // === Weapon positioning ===
    float dynamicForward  = forwardOffset - recoil;
    float dynamicVertical = verticalOffset + bobVertical - reloadDip;

    Vector3 weaponPos = camera.position;
    weaponPos = Vector3Add(weaponPos, Vector3Scale(camForward, dynamicForward));
    weaponPos = Vector3Add(weaponPos, Vector3Scale(camRight,   correctedSideOffset + bobSide));
    weaponPos = Vector3Add(weaponPos, Vector3Scale(camUp,      dynamicVertical));

    // Muzzle: still using your rotated local offset
    Vector3 muzzleLocal = { 0.0f, 0.0f, 0.0f };
    Vector3 muzzleOffsetWorld = Vector3RotateByQuaternion(muzzleLocal, q);


    // final muzzle position in WORLD space
    muzzlePos = Vector3Add(weaponPos, muzzleOffsetWorld);

    
    Color tint = WHITE;

    if (!isDungeon){
        tint = TintFromDarkness(ShaderSetup::gSky.skyTransition, WHITE);
    }

    Model& m = (state == CrossbowState::Loaded) ? loadedModel : restModel;
    DrawModelEx(m, weaponPos, axis, angleDeg, scale, tint);
}



