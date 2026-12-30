#include "camera_system.h"
#include "raymath.h"
#include "world.h"
#include "shaderSetup.h"

namespace Cutscenes {

    static Vector3 GetTrexPos(){
        Vector3 trexPos = Vector3 {0, 0, 0};
        for (const Character* trex : enemyPtrs){
            if (trex == nullptr) continue;
            if (trex->type != CharacterType::Trex) continue;
            if (trex->isDead) continue;

            trexPos = trex->position;
            break;
        }

        return trexPos;
    }

    static Vector3 GetTrexCamStartPos()
    {

        Vector3 finalPosition = player.position;
        if (!CurrentLevelIs("River"))
        {
            return finalPosition;
        }

        const float dirOffset = 1600.0f;

        for (const Character* trex : enemyPtrs)
        {
            if (trex == nullptr) continue;
            if (trex->type != CharacterType::Trex) continue;
            if (trex->isDead) continue;

            // Direction from T-rex toward player.
            Vector3 dir = Vector3Subtract(player.position, trex->position);
            dir.y = 0.0f;

            if (Vector3LengthSqr(dir) < 0.001f)
            {
                dir = { 0.0f, 0.0f, 1.0f };
            }
            else
            {
                dir = Vector3Normalize(dir);
            }

            // Put camera between player and T-rex, near the T-rex.
            finalPosition = Vector3Add(trex->position, Vector3Scale(dir, dirOffset));

            // Raise it so it is not on the ground.
            finalPosition.y += 0.0f;

            break;
        }

        return finalPosition;
    }


    void StartRaftDeparture()
    {
        CutsceneDesc intro;

        intro.startPos = {
            450.0f,
            300.0f,
            650.0f
        };

        intro.endPos = {
            2000.0f,
            1800.0f,
            4500.0f
        };

        intro.target = {
            0.0f,
            200.0f,
            0.0f
        };

        intro.lockTarget = true;

        intro.duration = 12.0f;
        intro.arcHeight = 0.0f;
        intro.pathType = CutscenePathType::ArcY;

        intro.returnToPlayerOnFinish = false;
        intro.mergeToPlayerViewAtEnd = false;

        CameraSystem::Get().StartCutscene(intro);
    }

    void StartRiverIntro(){
        CutsceneDesc intro;

        Vector3 playerForward = player.lookForward;

        Vector3 playerViewTarget = Vector3Add(
            player.position,
            Vector3Scale(playerForward, 10000.0f)
        );

        intro.startPos = GetTrexCamStartPos();//{ -10845.8, 2000.0, 2969.99 };
        intro.endPos = player.position;
        intro.endTarget = playerViewTarget;


        // This is what the camera looks at for most of the cutscene.
        intro.target   = GetTrexPos();//{ 0.0f, 200.0f, 0.0f };
        intro.lockTarget = true;

        intro.duration = 25.0f;
        intro.arcHeight = 1000.0f;
        intro.pathType = CutscenePathType::ArcY;
        intro.returnToPlayerOnFinish = true;

        intro.mergeToPlayerViewAtEnd = true;
        intro.mergeStartT = 0.5f;

        CameraSystem::Get().StartCutscene(intro);

    }

    void StartIslandIntro()
    {
        CutsceneDesc intro;
        GameSettings::useFog = false;

        intro.pathType = CutscenePathType::ArcSide;
        intro.arcHeight = 1000.0f;

        Vector3 forward = player.lookForward;
        forward.y = 0.0f;
        forward = Vector3Normalize(forward);

        Vector3 up = { 0.0f, 1.0f, 0.0f };

        float distance = 11000.0f;

        // Compensate for the sideways arc.
        float angle = atanf(PI * intro.arcHeight / distance);

        Vector3 travelDir = Vector3RotateByAxisAngle(
            forward,
            up,
            angle
        );

        Vector3 skyStart = Vector3Subtract(
            player.position,
            Vector3Scale(travelDir, distance)
        );

        skyStart.y = 3300.0f;

        Vector3 playerViewTarget = Vector3Add(
            player.position,
            Vector3Scale(player.lookForward, 10000.0f)
        );

        intro.startPos = skyStart;
        intro.endPos = player.position;
        intro.endTarget = playerViewTarget;

        intro.target = player.position;
        intro.lockTarget = true;

        intro.startDelay = 0.0f;
        intro.duration = 16.0f;

        intro.returnToPlayerOnFinish = true;
        intro.mergeToPlayerViewAtEnd = true;
        intro.mergeStartT = 0.6f;

        CameraSystem::Get().StartCutscene(intro);
    }


    void StartIslandWaypointIntro()
    {
        CameraSystem& camSys = CameraSystem::Get();

        Vector3 playerCamPos;
        Vector3 playerCamTarget;
        camSys.GetPlayerCameraPose(playerCamPos, playerCamTarget);

        WaypointCutsceneDesc desc;
        desc.snapOnStart = true;
        desc.returnToPlayerOnFinish = true;
        desc.hideCeiling = false;


        //Work In Progress
        const float camY = 1800.0f;
        //const float lookY = 300.0f;

        //Vector3 startPos    = Vector3{ 5475.0f,   camY, -5665.0f };
        //Vector3 rightIsland = Vector3{-8254.4, camY, -8892.74};
        Vector3 farIsland   = Vector3{-8722.67, camY, 9487.32 };
        //Vector3 leftIsland  = Vector3{ 8281.82, camY, 8645.83};


        //Vector3(-940.195, 653.18, 840.402)
        Vector3 middle = Vector3{ -940.0f, camY, -840.0f};



        Vector3 p0 = farIsland;
        Vector3 p1 = middle;
        //Vector3 p2 = startPos;
        // Vector3 p3 = leftIsland;
        // Vector3 p4 = startPos;

        CameraWaypoint w0;
        w0.position = p0;
        w0.target = Vector3{0, 300, 0};
        w0.durationToNext = 15.0f;
        desc.points.push_back(w0);

        CameraWaypoint w1;
        w1.position = p1;
        w1.target =  Vector3{0, camY, 0};
        w1.durationToNext = 15.0f;
        desc.points.push_back(w1);

        CameraWaypoint w2;
        w2.position = playerCamPos;
        w2.target =  playerCamTarget;
        w2.durationToNext = 0.0f;
        desc.points.push_back(w2);

        // CameraWaypoint w3;
        // w3.position = p3;
        // w3.target =  Vector3{0};
        // w3.durationToNext = 9.0f;
        // desc.points.push_back(w3);

        // Circle back near the start before merging.
        // CameraWaypoint w4;
        // w4.position = p4;
        // w4.target = playerCamTarget;
        // w4.durationToNext = 2.0f;
        // desc.points.push_back(w4);

        // // Final exact player camera merge.
        // CameraWaypoint w5;
        // w5.position = playerCamPos;
        // w5.target = playerCamTarget;
        // w5.durationToNext = 0.0f;
        // desc.points.push_back(w5);

        camSys.StartWaypointCutscene(desc);
    }

    void StartKrakenScene()
    {
        GameSettings::drawMinimap = false;
        CameraSystem& camSys = CameraSystem::Get();

        Vector3 playerCamPos;
        Vector3 playerCamTarget;
        camSys.GetPlayerCameraPose(playerCamPos, playerCamTarget);


        const float camY = 300.0f;     // tweak
        const float lookY = 260.0f;    // tweak

        Vector3 p0 = DungeonTileCenter(27, 29, dungeonWidth, dungeonHeight, tileSize, camY);
        Vector3 p1 = DungeonTileCenter(24,  22, dungeonWidth, dungeonHeight, tileSize, camY);
        Vector3 p2 = DungeonTileCenter(17,  22, dungeonWidth, dungeonHeight, tileSize, camY-100);

        Vector3 middleDeck = DungeonTileCenter(24, 22, dungeonWidth, dungeonHeight, tileSize, lookY);
        Vector3 krakenPos = gKraken.startPos;//DungeonTileCenter(2, 7, dungeonWidth, dungeonHeight, tileSize, lookY);

        WaypointCutsceneDesc desc;
        desc.snapOnStart = true;
        desc.returnToPlayerOnFinish = true;
        desc.hideCeiling = false;

        CameraWaypoint w0;
        w0.position = p0;
        w0.target = middleDeck;
        w0.durationToNext = 9.0f;
        desc.points.push_back(w0);

        CameraWaypoint w1;
        w1.position = p1;
        w1.target = krakenPos;
        w1.durationToNext = 6.0f;
        desc.points.push_back(w1);

        CameraWaypoint w2;
        w2.position = p2;
        Vector3 krakenOffset = {
            krakenPos.x,
            krakenPos.y + 200.0f,
            krakenPos.z
        };
        w2.target = krakenOffset;
        w2.durationToNext = 5.0f;
        desc.points.push_back(w2);

        // Pull backward and upward
        Vector3 backward = Vector3Subtract(p2, krakenPos);
        backward.y = 0.0f;
        backward = Vector3Normalize(backward);

        const float pullBack = 1600.0f;
        const float rise = 800.0f;

        CameraWaypoint w3;
        w3.position = Vector3Add(p2, Vector3Scale(backward, pullBack));
        w3.position.y += rise;

        w3.target = {
            krakenPos.x,
            krakenPos.y + 700.0f,
            krakenPos.z
        };

        w3.durationToNext = 3.0f;
        desc.points.push_back(w3);

        // Hold the wide shot for 4 seconds
        CameraWaypoint w4 = w3;
        w4.durationToNext = 0.6f;
        desc.points.push_back(w4);

        // Quickly return to player
        CameraWaypoint w5;
        w5.position = playerCamPos;
        w5.target = playerCamTarget;
        w5.durationToNext = 0.0f;
        desc.points.push_back(w5);

        camSys.StartWaypointCutscene(desc);

        // CameraWaypoint w2;
        // w2.position = p2;
        // Vector3 krakenOffset = {krakenPos.x, krakenPos.y + 200, krakenPos.z};
        // w2.target = krakenOffset;
        // w2.durationToNext = 3.0f;
        // desc.points.push_back(w2);

        // //w3

        // CameraWaypoint w3;
        // w3.position = p1;
        // w3.target = krakenPos;
        // w3.durationToNext = 3.0f;
        // desc.points.push_back(w3);

        // CameraWaypoint w4;
        // w4.position = playerCamPos;
        // w4.target = playerCamTarget;
        // w4.durationToNext = 0.0f;
        // desc.points.push_back(w4);

        // camSys.StartWaypointCutscene(desc);
    }


    void StartSpiderScene(){
        GameSettings::drawMinimap = false;
        CameraSystem& camSys = CameraSystem::Get();
        ShaderSetup::gBloom.letterboxTarget = 0.14f;

        Vector3 giantSpiderPos;
        for (Character* gs : enemyPtrs){
            if (gs->type == CharacterType::GiantSpider){
                giantSpiderPos = gs->position;
                break;
            }
        }

        Vector3 playerCamPos;
        Vector3 playerCamTarget;
        camSys.GetPlayerCameraPose(playerCamPos, playerCamTarget);
        const float camY = 300.0f;  

        Vector3 p0 = DungeonTileCenter(28, 17, dungeonWidth, dungeonHeight, tileSize, camY);
        Vector3 p1 = DungeonTileCenter(27,  23, dungeonWidth, dungeonHeight, tileSize, camY);
        Vector3 p2 = DungeonTileCenter(21,  23, dungeonWidth, dungeonHeight, tileSize, camY);

        WaypointCutsceneDesc desc;
        desc.snapOnStart = true;
        desc.returnToPlayerOnFinish = true;
        desc.hideCeiling = false;

        CameraWaypoint w0;
        w0.position = p0;
        w0.target = p1;
        w0.durationToNext = 9.0f;
        desc.points.push_back(w0);

        CameraWaypoint w1;
        w1.position = p1;
        w1.target = p2;
        w1.durationToNext = 6.0f;
        desc.points.push_back(w1);

        CameraWaypoint w2;
        w2.position = p2;
        w2.target = giantSpiderPos;
        w2.durationToNext = 6.0f;
        desc.points.push_back(w2);

        CameraWaypoint w3;
        w3.position = p1;
        w3.target = giantSpiderPos;
        w3.durationToNext = 6.0f;
        desc.points.push_back(w3);


        CameraWaypoint w4;
        w4.position = p0;
        w4.target = p1;
        w4.durationToNext = 0.0f;
        desc.points.push_back(w4);

        camSys.StartWaypointCutscene(desc);


    }

    void StartDungeonHallwayIntro()
    {
        GameSettings::drawMinimap = false;
        CameraSystem& camSys = CameraSystem::Get();

        Vector3 playerCamPos;
        Vector3 playerCamTarget;
        camSys.GetPlayerCameraPose(playerCamPos, playerCamTarget);


        const float camY = 300.0f;     // tweak
        const float lookY = 260.0f;    // tweak

        Vector3 p0 = DungeonTileCenter(30, 1, dungeonWidth, dungeonHeight, tileSize, camY);
        Vector3 p1 = DungeonTileCenter(8,  1, dungeonWidth, dungeonHeight, tileSize, camY);
        Vector3 p2 = DungeonTileCenter(2,  7, dungeonWidth, dungeonHeight, tileSize, camY);

        Vector3 lookDownHall = DungeonTileCenter(8, 1, dungeonWidth, dungeonHeight, tileSize, lookY);
        Vector3 lookLeftRoom = DungeonTileCenter(2, 7, dungeonWidth, dungeonHeight, tileSize, lookY);

        WaypointCutsceneDesc desc;
        desc.snapOnStart = true;
        desc.returnToPlayerOnFinish = true;
        desc.hideCeiling = false;

        CameraWaypoint w0;
        w0.position = p0;
        w0.target = lookDownHall;
        w0.durationToNext = 9.0f;
        desc.points.push_back(w0);

        CameraWaypoint w1;
        w1.position = p1;
        w1.target = lookLeftRoom;
        w1.durationToNext = 6.0f;
        desc.points.push_back(w1);

        CameraWaypoint w2;
        w2.position = p2;
        w2.target = playerCamTarget;
        w2.durationToNext = 3.0f;
        desc.points.push_back(w2);

        CameraWaypoint w3;
        w3.position = playerCamPos;
        w3.target = playerCamTarget;
        w3.durationToNext = 0.0f;
        desc.points.push_back(w3);

        camSys.StartWaypointCutscene(desc);
    }

}


static float Smooth01(float t)
{
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;

    return t * t * (3.0f - 2.0f * t);
}

void CameraSystem::SwitchToPlayerCamera()
{
    mode = CamMode::Player;

    Vector3 pos;
    Vector3 target;
    GetPlayerCameraPose(pos, target); // should calculate from player pos/yaw/pitch NOW

    playerRig.cam.position = pos;
    playerRig.cam.target = target;

    // Important if UpdatePlayerCam uses smoothed state
    playerRig.smoothedPos = pos;
    // playerCamSmoothedPos = pos;
    // playerCamSmoothedTarget = target;
}

void CameraSystem::StartWaypointCutscene(const WaypointCutsceneDesc& desc)
{
    if (desc.points.size() < 2) {
        return;
    }

    waypointCutscene = desc;
    waypointIndex = 0;
    waypointT = 0.0f;
    waypointActive = true;

    cineKind = CinematicKind::Waypoints;
    cineActive = false;
    cutsceneActive = false;
    cutsceneT = 0.0f;

    mode = CamMode::Cinematic;

    // if (waypointCutscene.hideCeiling) {
    //     drawCeiling = false;
    // }

    cinematicRig.fov = (playerRig.fov > 0.0f) ? playerRig.fov : GameSettings::fovY;
    cinematicRig.cam.fovy = cinematicRig.fov;
    cinematicRig.cam.up = Vector3{0, 1, 0};
    cinematicRig.cam.projection = CAMERA_PERSPECTIVE;

    if (waypointCutscene.snapOnStart) {
        cinematicRig.cam.position = waypointCutscene.points[0].position;
        cinematicRig.cam.target = waypointCutscene.points[0].target;
    }
}

void CameraSystem::UpdateWaypointCutsceneCam(float dt)
{
    auto& levels = GetActiveLevels();
    if (!waypointActive) {
        return;
    }
    player.canMove = false;

    if (waypointCutscene.points.size() < 2) {
        waypointActive = false;
        SetMode(CamMode::Player);

 
        return;
    }

    int nextIndex = waypointIndex + 1;

    if (nextIndex >= (int)waypointCutscene.points.size()) {
        waypointActive = false;
        drawCeiling = levels[gCurrentLevelIndex].hasCeiling;
        ShaderSetup::gBloom.letterboxTarget = 0.0f;
        GameSettings::drawMinimap = true; //turn minimap back on after waypoint cutscene.
        GameSettings::useFog = true;
        player.canMove = true;
        if (CurrentLevelIs("Ship")) SpawnManager::cutSceneFinished = true; //kraken cut scene finished. 

        if (waypointCutscene.returnToPlayerOnFinish) {
            //SnapAllToPlayer();
            SwitchToPlayerCamera();
            
            //SetMode(CamMode::Player);
        }

        return;
    }

    const CameraWaypoint& a = waypointCutscene.points[waypointIndex];
    const CameraWaypoint& b = waypointCutscene.points[nextIndex];

    float duration = a.durationToNext;
    if (duration <= 0.0f) {
        duration = 0.001f;
    }

    waypointT += dt / duration;

    float t = waypointT;
    if (t > 1.0f) {
        t = 1.0f;
    }

    float e = Smooth01(t);

    // Vector3 camPos = Vector3Lerp(a.position, b.position, e);

    // Vector3 travelDir = Vector3Subtract(b.position, a.position);
    // if (Vector3LengthSqr(travelDir) > 0.01f) {
    //     travelDir = Vector3Normalize(travelDir);
    // }

    // Vector3 lookTarget = Vector3Add(b.position, Vector3Scale(travelDir, 500.0f));
    // lookTarget.y = b.target.y;

    // cinematicRig.cam.position = camPos;
    // cinematicRig.cam.target = lookTarget;

    cinematicRig.cam.position = Vector3Lerp(a.position, b.position, e);
    cinematicRig.cam.target = Vector3Lerp(a.target, b.target, e);
    cinematicRig.cam.up = Vector3{0, 1, 0};
    cinematicRig.cam.fovy = cinematicRig.fov;
    cinematicRig.cam.projection = CAMERA_PERSPECTIVE;

    if (waypointT >= 1.0f) {
        waypointIndex++;
        waypointT = 0.0f;
    }
}

