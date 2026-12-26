#include "dungeonMods.h"
#include "raylib.h"
#include "world.h"
#include "sound_manager.h"
#include "dungeonGeneration.h"
#include "ui.h"
#include "resourceManager.h"
#include "render_pipeline.h"
#include "camera_system.h"
#include "world_update.h"
#include "game_settings.h"
#include "saveGame.h"
#include <cstdio>
#include <cstdarg>
#include "logger.h"

//As above, so below.


int main() {
    Logger::Init(); //Hide spam, but show LOG_TRACE

    if (GameSettings::useVsync) SetConfigFlags(FLAG_VSYNC_HINT); //disable for uncapped frame rate
    
    int screenWidth = GameSettings::squareRes ? 1024 : 1600; //square resolution for youtube shorts...
    int screenHeight = GameSettings::squareRes ? 1024 : 900;
    //normally start 1600x900 window, toggle fullscreen to fit to monitor.



    InitWindow(screenWidth, screenHeight, "Marooned");

    InitBootScreen(screenWidth, screenHeight);

    InitAudioDevice();
    SetAudioStreamBufferSizeDefault(8192); //ambient audio was stuttering on laptop, maybe this fixes that. 

    //SetTargetFPS(60); //using vsync instead.

    //linux icon
    Image icon = LoadImage("assets/icon.png");
    ImageFormat(&icon, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    SetWindowIcon(icon);
    UnloadImage(icon);

    SetExitKey(KEY_NULL); //Escape brings up menu, not quit
    ResourceManager::Get().LoadAllResources();
    SoundManager::GetInstance().LoadSounds();
    SoundManager::GetInstance().InitMusic();
    SoundManager::GetInstance().InitSoundEffects();
    controlPlayer = true; 

    float aspect = (float)GetScreenWidth() / (float)GetScreenHeight();
    float fovy   = (aspect < (16.0f/9.0f)) ? 50.0f : 45.0f; //bump up FOV if it's narrower than 16x9
    Vector3 camPos = {startPosition.x, startPosition.y + 1000, startPosition.z};

    CameraSystem::Get().Init(camPos, player.lookForward); 
    CameraSystem::Get().SetFOV(fovy);

    if (GameSettings::useMods)
    {
        modLevels = LoadModLevels();

        if (modLevels.empty())
            GameSettings::useMods = false;
    }

    // Load the correct save file once
    save = SaveGame::Load();

    if (GameSettings::useMods)
    {
        SaveGame::UnlockAllLevels();
    }

    auto& levels = GetActiveLevels();

    levelIndex = std::min(save.levelIndex, (int)levels.size() - 1);

    MainMenu::gLevelPreviews = BuildLevelPreviews(true);

    InitMenuLevel(campaignLevels[0]);

    SaveGame::LoadPlayerData();
    SaveGame::LoadJournalData();

    if (levelIndex > 0)
    {
        MainMenu::InitLevelPreviewFromSavedLevel();
    }


    //main game loop
    while (!WindowShouldClose()) {
        float rawDt = GetFrameTime();
        ElapsedTime += rawDt;

        float deltaTime = rawDt;
        if (deltaTime > 0.05f) deltaTime = 0.05f;

        Camera3D& camera = CameraSystem::Get().Active();

        UpdateFade(camera, deltaTime);

        if (HandleFadeLevelSwap(camera)) {
            continue;
        }

        UpdateStateTransitions();

        if (currentGameState == GameState::Menu) {
            UpdateMenuState(camera, deltaTime, ElapsedTime);

            if (currentGameState == GameState::Quit)
                break;

            continue;
        }

        if (currentGameState == GameState::Playing) {
            UpdatePlayingFrame(camera, player, deltaTime, ElapsedTime);
            RenderFrame(camera, player, deltaTime);

        }

        if (currentGameState == GameState::Quit)
            break;
    }


    //last level that was actually loaded.
    // save.levelIndex = gCurrentLevelIndex;
    // SaveGame::Save(save);

    // Cleanup
    ClearLevel();
    ResourceManager::Get().UnloadAll();
    SoundManager::GetInstance().UnloadAll();
    CloseAudioDevice();
    CloseWindow();

    //system("pause"); // ← waits for keypress
    return 0;
}
