// render_pipeline.cpp
#include "render_pipeline.h"
#include "resourceManager.h"
#include "ui.h"
#include "world.h"
#include "transparentDraw.h"
#include "boat.h"
#include "rlgl.h"
#include "dungeonGeneration.h"
#include "player.h"
#include "input.h"
#include "camera_system.h"
#include "lighting.h"
#include "shadows.h"
#include "terrainChunking.h"
#include "main_menu.h"
#include "portal.h"
#include "raft.h"
#include "game_settings.h"
#include "debug_overlay.h"
#include "shaderSetup.h"
#include "vegetation_instanced.h"
#include "debug_console.h"
#include "grass.h"
#include "dungeon_props.h"


static void EnsureRenderTargetsMatchWindow(RenderTexture2D& rt)
{
    //resize RenderTextures to match new fullscreen size
    int w = GetScreenWidth();
    int h = GetScreenHeight();

    int curW = rt.texture.width;
    int curH = rt.texture.height;

    if (rt.id != 0 && curW == w && curH == h) return;

    if (rt.id != 0) UnloadRenderTexture(rt);
    rt = LoadRenderTexture(w, h);

}




void RenderMenuFrame(Camera3D& camera) {
    auto& levels = GetActiveLevels();
    //Render level background for menu
    RenderTexture2D& sceneTexture = R.GetRenderTexture("sceneTexture");
    //RenderTexture2D& postTexture = R.GetRenderTexture("postProcessTexture");

    EnsureRenderTargetsMatchWindow(sceneTexture);
    //EnsureRenderTargetsMatchWindow(postTexture);

    // --- 3D scene to sceneTexture ---
    BeginTextureMode(R.GetRenderTexture("sceneTexture")); //MENU FRAME
        ClearBackground(SKYBLUE);
        float farClip = isDungeon ? 50000.0f : 100000.0f;
        float nearclip = 30.0f;

        if (!isDungeon || CurrentLevelIs("Ship")){
            HandleWaves(camera);
        }
        CameraSystem::Get().BeginCustom3D(camera, nearclip, farClip);

        //skybox
        rlDisableBackfaceCulling(); rlDisableDepthMask(); rlDisableDepthTest();
        DrawModel(R.GetModel("skyModel"), camera.position, 10000.0f, WHITE);
        rlEnableDepthMask(); rlEnableDepthTest();
        //BeginBlendMode(BLEND_ALPHA);

        if (CurrentLevelIs("Ship")){
            DrawWaterPlane();
            DrawCannons();
        }

        if (!isDungeon){

            if (!raft.raftDepartureActive){ //hide terrain and trees for final cutscene. 

                DrawTerrainGrid(terrain, camera, GameSettings::maxDrawDist); //draw the chunks
                VegetationInstanced::Draw(camera);
                DrawOverworldProps();
            }


            DrawBoat(player_boat);
            HandleWaves(camera); //update water plane bob. 

            DrawWaterPlane();


        }
        rlDisableDepthMask();
        //rlDisableDepthTest();

        rlEnableDepthMask();
        rlEnableDepthTest();
        DrawDungeonGeometry(camera, GameSettings::maxDrawDist);
        DrawDungeonPropModels(camera);
        DrawPowerUps(camera);
        DrawDungeonPillars();
        DrawDungeonBarrels();
        DrawLaunchers();
        DrawMagicMissiles();
        DrawBullets(camera);
        DrawFrameLightGlows(camera, R.GetTexture("gradientCircle"));


        DrawTransparentDrawRequests(camera);

        EndBlendMode();
        EndMode3D();
        rlDisableDepthTest();
    EndTextureMode();

    // --- final to backbuffer + UI ---
    BeginDrawing();
        ClearBackground(WHITE);
        BeginShaderMode(R.GetShader("bloomShader"));
            auto& post = R.GetRenderTexture("sceneTexture");
            Rectangle src = { 0, 0,
                            (float)post.texture.width,
                            -(float)post.texture.height }; // flip Y!
            Rectangle dst = { 0, 0,
                            (float)GetScreenWidth(),
                            (float)GetScreenHeight() };
            DrawTexturePro(post.texture, src, dst, {0,0}, 0.0f, WHITE);
        EndShaderMode();

        if (gFadePhase != FadePhase::FadingOut) MainMenu::Draw(gMenu, levelIndex, levels.data(), (int)levels.size());
        
        
    EndDrawing();
    }




void RenderFrame(Camera3D& camera, Player& player, float dt) {
    //Main Render frame
    RenderTexture2D& sceneTexture = R.GetRenderTexture("sceneTexture");
    (void)dt; //we may need this later
    EnsureRenderTargetsMatchWindow(sceneTexture);
    // --- 3D scene to sceneTexture ---
    BeginTextureMode(R.GetRenderTexture("sceneTexture"));
        ClearBackground(SKYBLUE);
        float farClip = isDungeon ? 50000.0f : 100000.0f;
        float nearclip = 30.0f;
        HandleWaves(camera); //update water plane bob.
        CameraSystem::Get().BeginCustom3D(camera, nearclip, farClip);
 
        //skybox
        rlDisableBackfaceCulling(); rlDisableDepthMask(); rlDisableDepthTest();
        DrawModel(R.GetModel("skyModel"), camera.position, 10000.0f, WHITE);
        rlEnableDepthMask(); 
        rlEnableDepthTest();
        BeginBlendMode(BLEND_ALPHA);
        

        if (!isDungeon) {
            if (!raft.raftDepartureActive){ //hide terrain and trees for final cutscene. 
                
                DrawTerrainGrid(terrain, camera, GameSettings::maxDrawDist); //draw the chunks
                VegetationInstanced::Draw(camera);
                DrawOverworldProps();
                DrawDungeonGeometry(camera, GameSettings::maxDrawDist);
            }


            DrawBoat(player_boat);

            DrawWaterPlane();

            // Transparent ghost raft LAST-ish
            if (CurrentLevelIs("MiddleIsland") &&
                (!CameraSystem::Get().IsCutsceneActive() || raft.raftDepartureActive))
            {
                rlEnableDepthTest();
                if (!raft.IsComplete()) rlDisableDepthMask();
                raft.Draw();
                rlEnableDepthMask();
            }
                        


        } else {
            //draw the dungeon
            DrawDungeonGeometry(camera, GameSettings::maxDrawDist);
            DrawDungeonBarrels();
            DrawDungeonPropModels(camera);
            DrawLaunchers();
            DrawDungeonChests();
            DrawDungeonPillars();
            DrawBoxes();
            PortalSystem::UpdatePortalRenderCamera(CameraSystem::Get().Active());
            //PortalSystem::RenderPortalView(DrawSceneForPortalTest);

            if (CurrentLevelIs("Ship")){
                DrawDungeonWaterPlane(); //draw ship water plane. Ship is dungeon, so we need to draw it separetly.
                DrawKraken(camera);
                //DrawModel(R.GetModel("cannon"), Vector3{2655, 210, 1209}, 25.0f, GRAY);
                DrawCannons();
            }



            // for (WallRun& b : wallRunColliders){ //debug draw wall colliders
            //     DrawBoundingBox(b.bounds, WHITE);
            // }

        }

        DrawPlayer(player, camera);
        //DebugDrawEnemyHitBox();   //show enemy hitbox
        DrawEnemyShadows();
        DrawBullets(camera);
        DrawMagicMissiles();
        DrawChainLightnings(camera);
        DrawCollectableWeapons();
        DrawPowerUps(camera);
        DrawCollectableModels(collectables);
        // transparency last

        DrawTransparentDrawRequests(camera);

        DrawFrameLightGlows(camera, R.GetTexture("gradientCircle"));

        rlDisableDepthMask();
        //DrawBloodParticles(camera);
        particleSystem.Draw(camera);

        rlEnableDepthMask();



        EndBlendMode();
        EndMode3D();

        rlDisableDepthTest();
    EndTextureMode();

    // --- final to backbuffer + UI ---
    BeginDrawing();
        ClearBackground(WHITE);
        BeginShaderMode(R.GetShader("bloomShader"));
            auto& postRT = R.GetRenderTexture("sceneTexture");
            Rectangle src = { 0, 0,
                            (float)postRT.texture.width,
                            -(float)postRT.texture.height }; // flip Y!
            Rectangle dst = { 0, 0,
                            (float)GetScreenWidth(),
                            (float)GetScreenHeight() };


            DrawTexturePro(postRT.texture, src, dst, {0,0}, 0.0f, WHITE);


            rlDisableDepthTest();
            BeginMode3D(camera);
                if (!player.dying) DrawWeapons(player, camera); //weapons drawn on top of render texture.
            EndMode3D();
            //rlEnableDepthTest(); //Leave depth test off. If left on it messes with minimap

        EndShaderMode();

        
        if (pendingLevelIndex != -1) {
            //loading screen, no other UI
            DrawText("Loading...", GetScreenWidth()/2 - MeasureText("Loading...", 20)/2,
                     GetScreenHeight()/2, 20, WHITE);
        } else {

            //health mana stam bars UI
            if (CameraSystem::Get().IsPlayerControlled()) DrawUI();

            //draw mini map
            if (isDungeon && GameSettings::drawMinimap) miniMap.DrawMiniMap();

            if (journalShopUI.IsOpen())
            {
                journalShopUI.Draw(player.gold);
            }
            else
            {
                journalUI.DrawJournalPrompt();

                if (journalUI.IsOpen())
                {
                    journalUI.Draw();
                }
            }
            //draw sword slash
            for (SlashEffect& s : gSlashEffects){
                DrawSwordSlash(s);

            }

            DebugConsole::Draw();
            
            DebugConsole::DrawTimer();
            if (showStats) {
                DebugOverlayInfo overlayInfo;
                UpdateOverlayInfo(overlayInfo);
                DrawDebugOverlay(overlayInfo);
                
            }

            //DrawText(TextFormat("%d FPS", GetFPS()), 350, 10, 20, WHITE);
            
        } 
    EndDrawing();
}
