#include "world_update.h"
#include "raylib.h"
#include "world.h"
#include "sound_manager.h"
#include "collisions.h"
#include "lighting.h"
#include "NPC.h"
#include "boat.h"
#include "dungeonGeneration.h"
#include "ui.h"
#include "spiderEgg.h"
#include "input.h"
#include "render_pipeline.h"
#include "shaderSetup.h"
#include "game_settings.h"
#include "debug_console.h"
#include "grass.h"
#include "transparentDraw.h"
#include "JournalUI.h"
#include "saveGame.h"
#include "shopPortals.h"
#include "elevator.h"



void UpdateLevelMusic(){
    if (CurrentLevelIs("Ship"))
    {
        UpdateMusicStream(SoundManager::GetInstance().GetMusic("oceanAmbience"));
    }
    else
    {
        UpdateMusicStream(
            SoundManager::GetInstance().GetMusic(
                isDungeon ? "dungeonAir" : "jungleAmbience"
            )
        );
    }

}

void UpdateMenuState(Camera3D& camera, float deltaTime, float elapsedTime)
{
    CameraSystem::Get().Update(deltaTime);

    R.UpdateShaders(camera);
    
    UpdateShadersPerFrame(deltaTime, elapsedTime, camera);

    ShaderSetup::UpdateSkyTransition(deltaTime);

    //ship is a dungeon. 
    if (CurrentLevelIs("Ship") || !isDungeon){
        ShaderSetup::UpdateSkyCycle(deltaTime);
        GatherTransparentDrawRequests(camera, deltaTime);
    }


    drawCeiling = false;

    UpdateMenu(camera, deltaTime);

    UpdateLevelMusic();

    if (currentGameState == GameState::Quit)
        return;

    RenderMenuFrame(camera);


}

static bool restartingLevel = false;


void RestartCurrentLevel()
{
    if (restartingLevel || isLoadingLevel) return;
    if (gFadePhase != FadePhase::Idle) return;
    if (!HasLoadedLevel()) return;

    restartingLevel = true;

    pendingLevelIndex = levelIndex;
    StartFadeOutToLevel(pendingLevelIndex);
}

bool HandleFadeLevelSwap(Camera3D& camera)
{
    if (gFadePhase != FadePhase::Swapping)
        return false;

    if (!restartingLevel)
    {
        SaveGame::StorePlayerData();
        SaveGame::StoreJournalData();
        SaveGame::DiscoverLevel(pendingLevelIndex);
        save.levelIndex = pendingLevelIndex;
        SaveGame::Save(save);
    }
    else //restarting current level to the state you entered it at. Reseting all potential puzzles in the process. 
    {
        RestoreLevelSnapshot();

        // Reset player state
        player.dying = false;
        player.dead = false;
        player.deathTimer = 0.0f;
        player.isFallingIntoVoid = false;
        player.overVoid = false;
        player.overLava = false;
        player.state = PlayerState::Normal;

        // Release reference before destroying boxes
        player.carriedBox = nullptr;
        player.isCarrying = false;
    }

    if (raft.raftDepartureActive)
    {
        raft.raftDepartureActive = false;
        raft.raftDeparturePending = false;

        raft.position = {5997.0f, 80.0f, -2610.0f};
        raft.InitBoundingBox();
    }

    InitLevel(GetActiveLevels()[pendingLevelIndex], camera);

    if (!restartingLevel)
    {
        CaptureLevelSnapshot();
    }

    restartingLevel = false;
    pendingLevelIndex = -1;

    currentGameState = GameState::Playing;
    gFadePhase = FadePhase::FadingIn;

    return true;
}


// bool HandleFadeLevelSwap(Camera3D& camera)
// {
//     if (gFadePhase != FadePhase::Swapping)
//         return false;

//     SaveGame::StorePlayerData();
//     SaveGame::StoreJournalData();
//     SaveGame::DiscoverLevel(pendingLevelIndex);
//     save.levelIndex = pendingLevelIndex;
//     SaveGame::Save(save);

//     //InitLevel(levels[pendingLevelIndex], camera);
//     InitLevel(GetActiveLevels()[pendingLevelIndex], camera);
//     pendingLevelIndex = -1;

//     currentGameState = GameState::Playing;
//     gFadePhase = FadePhase::FadingIn;

//     return true;
// }

void UpdateStateTransitions()
{
    static GameState prevState = currentGameState;

    bool enteredMenu =
        currentGameState == GameState::Menu &&
        prevState != GameState::Menu;

    prevState = currentGameState;

    if (enteredMenu)
    {
        EnterMenu();
    }
}

static void UpdateGameplaySystems(Camera3D& camera, Player& player, float dt)
{
    miniMap.Update(dt, player.position);
    PortalSystem::Update(player.position, player.radius, dt);
    DebugConsole::Update(dt);
    journalUI.Update(dt);
    journalShopUI.Update();
    particleSystem.Update(dt);

    UpdateRaftInteraction();
    UpdateEnemies(dt);
    UpdateEnemyDrops();
    UpdateCannons(dt);
    UpdateKraken(dt);
    UpdateNPCs(dt);
    UpdateDungeonEvents();
    UpdateSlashEffects(dt);
    UpdateBullets(camera, dt, particleSystem);
    UpdateMagicMissile(dt);
    UpdateChainLightning(dt);
    GatherFrameLights();
    UpdateAggro();
    UpdateDecals(dt);
    UpdateMuzzleFlashes(dt);
    ShopPortals::Update(enemyPtrs);

    UpdateBoat(player_boat, dt);
    UpdateCollectables(dt);
    UpdateCollectableWeapons(dt);
    UpdatePowerUps(player, dt);

    UpdateLauncherTraps(dt);
    UpdateMonsterDoors(dt);
    SpawnManager::Update(dt);
    UpdateDungeonChests();
    UpdateBridges(dt);
    UpdateElevators(dt);
    UpdateBoxes(dt);
    if (!isDungeon){
        raft.Update(player, dt);
    }
    UpdateDoorDelayedActions(dt);
    UpdateSpiderEggs(dt, player.position);
    UpdateDungeonTileFlags(player, dt);
    ApplyEnemyLavaDPS();

    if (GameSettings::showTutorial){
        UpdateHintManager(dt);
    }


    UpdateInteractionNPC();
}

static void UpdateGameplayPresentation(Camera3D& camera, Player& player, float dt)
{

    if (isDungeon)
    {
        HandleDungeonTints();
    }

    GatherTransparentDrawRequests(camera, dt);

    UpdateWorldFrame(dt, player);
    UpdatePlayer(player, dt, camera);

    if (!isLoadingLevel && isDungeon)
        BuildDynamicLightmapFromFrameLights(frameLights);
}

static void UpdateGameplayCollisions(Camera3D& camera)
{
    UpdateCollisions(camera);
    HandleDoorInteraction(camera);
    eraseCharacters();
}

void UpdatePlayingFrame(Camera3D& camera, Player& player, float dt, float elapsedTime)
{
    if (IsKeyPressed(KEY_ESCAPE) && gFadePhase == FadePhase::Idle){
        if (!journalUI.IsOpen() && !journalShopUI.IsOpen()){
            currentGameState = GameState::Menu;
        }

    }

    CameraSystem::Get().Update(dt);
    SoundManager::GetInstance().Update(dt); //update speech.

    UpdateLevelMusic();

    player.godMode = false;
    if (player.dying || CameraSystem::Get().GetMode() == CamMode::Free || GameSettings::setGodMode){
        player.godMode = true;
    }


    UpdateWeaponBarLayoutOnResize();
    debugControls(camera, dt);

    R.UpdateShaders(camera);
    ShaderSetup::UpdateSkyTransition(dt);
    if (!isDungeon) ShaderSetup::UpdateSkyCycle(dt); //day night cycle on island maps only. 
    
    UpdateShadersPerFrame(dt, elapsedTime, camera);

    if (raft.raftDepartureActive)
    {
        // Keep NPC idle animations playing
        for (NPC& npc : gNPCs)
        {
            npc.UpdateAnim(dt);
        }

        GatherTransparentDrawRequests(camera, dt);

        // Cutscene finished, fade out to Ship
        if (!CameraSystem::Get().IsCutsceneActive() &&
            gFadePhase == FadePhase::Idle)
        {
            previousLevelIndex = levelIndex;
            pendingLevelIndex = 17;

            StartFadeOutToLevel(pendingLevelIndex);
        }

        return;
    }


    UpdateGameplaySystems(camera, player, dt);
    UpdateGameplayCollisions(camera);
    UpdateGameplayPresentation(camera, player, dt);
    EraseBullets();
}