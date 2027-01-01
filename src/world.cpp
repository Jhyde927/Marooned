#include "world.h"
#include "player.h"
#include "raymath.h"
#include "resourceManager.h"
#include "vegetation.h"
#include "dungeonGeneration.h"
#include "dungeonColors.h"
#include "boat.h"
#include "algorithm"
#include "sound_manager.h"
#include <iostream>
#include "pathfinding.h"
#include "camera_system.h"
#include "list"
#include "assert.h"
#include "lighting.h"
#include "ui.h"
#include "terrainChunking.h"
#include "spiderEgg.h"
#include "miniMap.h"
#include "heightmapPathfinding.h"
#include "shaderSetup.h"
#include "dialogManager.h"
#include "portal.h"
#include "switch_tile.h"
#include "raft.h"
#include "game_settings.h"
#include "vegetation_instanced.h"
#include "debug_console.h"
#include "grass.h"
#include "dungeon_props.h"
#include "dungeonInstancing.h"
#include "saveGame.h"
#include "particle.h"
#include "collisions.h"
#include "shopPortals.h"


GameState currentGameState = GameState::Menu;
MainMenu::State gMenu;
//global variables, clean these up somehow. 

Image heightmap;
Vector3 terrainScale = {16000.0f, 200.0f, 16000.0f}; //very large x and z, 
HeightmapNavGrid gIslandNav;
Kraken gKraken;
TreeShadowMask gTreeShadowMask;
int levelIndex = 0; //current level, levels[levelIndex]
int previousLevelIndex = 0;
bool first = true; //for first player start position
bool isDungeon = false;
unsigned char* heightmapPixels = nullptr;
Player player = {};
Vector3 startPosition = {5475.0f, 300.0f, -5665.0f}; //middle island start pos
Vector3 boatPosition = {-3727.55f,-20.0f, 5860.31f}; //set in level not here

Vector3 playerSpawnPoint = {0,0,0};
Vector3 waterPos = {0, 0, 0};
int pendingLevelIndex = -1; //wait to switch level until faded out. UpdateFade() needs to know the next level index. 
bool unlockEntrances = false; // unlock entrances after levelindex 4
bool drawCeiling = true;
bool showStats = false;
bool levelLoaded = false;
float waterHeightY = 60;
Vector3 bottomPos = {0, waterHeightY - 100, 0};
float dungeonPlayerHeight = 100;
float ceilingHeight = 480;

//float maxDrawDist = 15000.0f;
float menuDrawDist = 50000.0f;

float fadeSpeed = 1.0f; // units per second

float tileSize = 200;
bool switchFromMenu = false;
int selectedOption = 0;
float floorHeight = 100; //100
float wallHeight = 270;
float dungeonEnemyHeight = 180.0f;
float elevationHeight = 800.0f;
float ElapsedTime = 0.0f;
bool debugInfo = false;
bool isLoadingLevel = false;
float weaponDarkness = 0.0f;
bool playerInit = false;
bool hasStaff = false;
bool hasBlunderbuss = false;
bool hasCrossbow = false;
bool hasHarpoon = false;
bool hasDoubleShot = false;
bool hasFireball = false;
bool hasIce = false;
bool hasMissile = false;
bool hasLightning = false; //true for now. 
float fade = 0.0f;
bool isFullscreen = true;
bool hasIslandNav = false;
int gEnemyCounter = 0;
float lavaOffsetY = 250.0f;
bool enteredDungeon1 = false;
// bool squareRes = false;
// bool showTutorial = true;

int gCurrentLevelIndex = 0;

FadePhase gFadePhase = FadePhase::Idle;
Model oceanModel;
//std::vector<Bullet> activeBullets;
std::list<Bullet> activeBullets; // instead of std::vector
std::vector<MagicMissile> activeMagicMissiles;
std::vector<ChainLightning> activeChainLightnings;
std::vector<Portal> portals;
std::vector<Decal> decals;
std::vector<MuzzleFlash> activeMuzzleFlashes;
std::vector<Collectable> collectables;
std::vector<PowerUpPickup> g_powerUps;
std::vector<CollectableWeapon> worldWeapons; //weapon pickups
std::vector<Character> enemies;
std::vector<Character*> enemyPtrs;
std::vector<NPC> gNPCs;
std::vector<Tentacle> tentacles;
std::vector<Cannon> cannons;
std::vector<CannonballPile> cannonballPiles;
std::vector<DungeonEntrance> dungeonEntrances;
std::vector<PreviewInfo> levelPreviews;

static LevelSnapshot levelSnapshot;

Raft raft;
MiniMap miniMap;
JournalUI journalUI;
JournalShopUI journalShopUI;
ParticleSystem particleSystem;



using namespace dungeonColors;

void EnterMenu() {
    bool isShip = CurrentLevelIs("Ship");
    EnableCursor();
    CinematicDesc cd = CameraSystem::Get().MakeEnterMenuCinematic(
        isDungeon,
        isShip,
        dungeonWidth
    );

    ShaderSetup::gBloom.letterboxTarget = 0.0f; //skipping cutscene removes letterbox
    CameraSystem::Get().StartCinematic(cd);
    MainMenu::SetCurrentPreview(gCurrentLevelIndex);

    
}

void InitBootScreen(float screenWidth, float screenHeight){
    // Force the first visible frame to be black
    Font titleFont = LoadFontEx("assets/fonts/PiecesOfEight.ttf", 128, nullptr, 0);
    SetTextureFilter(titleFont.texture, TEXTURE_FILTER_BILINEAR);
    BeginDrawing();
    ClearBackground(BLACK);
    float textSize = MeasureTextEx(titleFont, "Loading...", 64, 4).x/2;
    Vector2 textPos = Vector2{(float)screenWidth/2 - textSize, (float)screenHeight/2};
    DrawTextEx(titleFont, "Loading...", textPos, 64, 4, WHITE);
    EndDrawing();
    UnloadFont(titleFont);
}

void InitMenuLevel(LevelData& level){
    UpdateLoadingScreen(.10, "Initializing Menu Level");
    ClearLevel();
    isDungeon = false;
    InitShaders();
    ShaderSetup::ApplyLevelDefaultSky(); 
    heightmap = LoadImage(level.heightmapPath.c_str());
    ImageFormat(&heightmap, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE);
    UpdateLoadingScreen(.80, "Building Terrain From Heightmap");
    terrain = BuildTerrainGridFromHeightmap(heightmap, terrainScale, 193, true); //193 bigger chunks less draw calls.
    Grass::GenerateFromHeightmap(heightmap, terrainScale, 40.0f, 0.90f, 5000);
    GenerateEntrances();
    UpdateLoadingScreen(.10, "Generating Vegetation");
    VegetationInstanced::Generate();
    VegetationInstanced::InitShader();
    //generateVegetation(); //vegetation checks entrance positions. generate after assinging entrances.
    UpdateLoadingScreen(.10, "Initializing Boat");
    //InitBoat(player_boat,Vector3{0.0, -25, 0.0});
    UpdateLoadingScreen(.10, "Setting Shader Values");
    R.SetShaderValues();

    if (!isDungeon) R.SetTerrainShaderValues();

    CinematicDesc cd = CameraSystem::Get().MakeStartupMenuCinematic();
    CameraSystem::Get().StartCinematic(cd);

    if (!isDungeon) ShaderSetup::StartSkyCycle(
        30.0f, // day hold
        30.0f, // night hold
        30.0f,  // transition
        0.97f    // outdoor night/twilight amount
    );
}

void InitShaders(){

    ShaderSetup::InitPortalShader(R.GetShader("portalShader"), ShaderSetup::gPortal);
    ShaderSetup::InitWaterShader(R.GetShader("waterShader"), ShaderSetup::gWater, terrainScale);
    ShaderSetup::InitLavaShader(R.GetShader("lavaShader"), ShaderSetup::gLava, R.GetModel("lavaTile"));
    ShaderSetup::InitBloomShader(R.GetShader("bloomShader"), ShaderSetup::gBloom);
    

    ShaderSetup::SetBloomTonemap(ShaderSetup::gBloom, isDungeon, lightConfig.islandExposure, lightConfig.dungeonExposure);

    float bloomStr = isDungeon
        ? GameSettings::dungeonBloomStrength
        : GameSettings::outdoorBloomStrength;

    ShaderSetup::SetBloomStrength(ShaderSetup::gBloom, bloomStr);

    Model& treeModel      = R.GetModel("palmTree");
    Model& smallTreeModel = R.GetModel("palm2");
    Model& bushModel      = R.GetModel("bush");
    Model& doorwayModel   = R.GetModel("doorWayGray");
    Model& skyModel       = R.GetModel("skyModel");
    Model& campFire       = R.GetModel("campFire");

    
    ShaderSetup::InitSkyShader(R.GetShader("skyShader"), ShaderSetup::gSky, skyModel, isDungeon);

    
    if (!isDungeon) ShaderSetup::InitTreeShader(R.GetShader("treeShader"), ShaderSetup::gTree, {
        &treeModel,
        &smallTreeModel,
        &bushModel,
        &doorwayModel,
        &campFire
    });
}

void UpdateShadersPerFrame(float deltaTime,float ElapsedTime, Camera& camera){
    ShaderSetup::UpdateLavaShaderPerFrame(ShaderSetup::gLava, ElapsedTime, isLoadingLevel);
    ShaderSetup::UpdatePortalShader(ElapsedTime);
    ShaderSetup::UpdateWaterShaderPerFrame(ShaderSetup::gWater, ElapsedTime, camera);
    ShaderSetup::UpdateTreeShader(ShaderSetup::gTree, camera);
    ShaderSetup::UpdateSkyShaderPerFrame(ShaderSetup::gSky, ElapsedTime);
    ShaderSetup::UpdateBloomShaderPerFrame(ShaderSetup::gBloom, deltaTime);
    ShaderSetup::UpdateGhostShaderPerFrame(ShaderSetup::gGhost);
}



void StartCutScene(){
    //Middle island intro

    if (CurrentLevelIs("MiddleIsland") && first){ //only show cutscene the first time.
        //hard coded positions
        Cutscenes::StartIslandIntro();
        ShaderSetup::gBloom.letterboxTarget = 0.14f;

    }else if (CurrentLevelIs("Dungeon1")){

        //Cutscenes::StartDungeonHallwayIntro();
        //ShaderSetup::gBloom.letterboxTarget = 0.14f;
        CameraSystem::Get().SetMode(CamMode::Player);


    }else if (CurrentLevelIs("River")){
        Cutscenes::StartRiverIntro();
        ShaderSetup::gBloom.letterboxTarget = 0.14f;
    } else{
        CameraSystem::Get().SetMode(CamMode::Player);
    }

}

void CaptureLevelSnapshot()
{
    levelSnapshot.inventory = player.inventory;
    levelSnapshot.gold = player.gold;
    levelSnapshot.health = player.currentHealth;
    levelSnapshot.mana = player.currentMana;
}

void RestoreLevelSnapshot()
{
    player.inventory = levelSnapshot.inventory;
    player.gold = levelSnapshot.gold;
    player.currentHealth = levelSnapshot.health;
    player.currentMana = levelSnapshot.mana;
}

void ChangeLevel(int idx)
{
    previousLevelIndex = levelIndex;

    pendingLevelIndex = idx;
    StartFadeOutToLevel(pendingLevelIndex);

    isLoadingLevel = true;
    currentGameState = GameState::LoadingLevel;
}




static void ApplyLevelSetup(LevelData& level){
    if (level.name == "River"){
        Vector3 trexPos = {183.0f, 332.0f, 5095.0f};
        generateDactyls(5, level.raptorSpawnCenter, 6000.0f);  
        generateTrex(1, trexPos, 10000.0f, 5000.0f); //generate 1 t-rex on river level.  
        JournalData::Progress::DiscoverJournalEntry(JournalData::JournalEntryID::River); 
    }

    if (level.name == "Dungeon1"){
        enteredDungeon1 = true;
        JournalData::Progress::DiscoverJournalEntry(JournalData::JournalEntryID::FoundRuins);
    } 
    if (level.name == "Dungeon2"){
        JournalData::Progress::DiscoverJournalEntry(JournalData::JournalEntryID::DeeperStill);
    }

    if (level.name == "Dungeon3") unlockEntrances = true; // unlock entrance 3, lock entrance 1 

    if (level.name == "Dungeon4" && !hasHarpoon){ //if you somehow missed harpoon pickup, give it at the start of 4
        hasHarpoon = true;
        JournalData::Progress::DiscoverJournalEntry(
            JournalData::JournalEntryID::FoundHarpoon
        );
    } 


    if (level.name == "MiddleIsland" && unlockEntrances){ //you have completed dungeon3
        JournalData::Progress::DiscoverJournalEntry(JournalData::JournalEntryID::Resurface);
        raft.hasBody = true;

        //InitBoat(player_boat,Vector3{0.0, -75, 0.0}); //remove boat from middle island. 
    }


}




void InitLevel(LevelData& level, Camera& camera) {
    (void)camera; //we may need this later. 
    auto& levels = GetActiveLevels();
    //Make sure we end texture mode, was causing problems with terrain.
    EndTextureMode();
    DisableCursor();
    isLoadingLevel = true;
    isDungeon = false;

    raft.InitBoundingBox();

    //Called when starting game and changing level. init the level you pass it. the level is chosen by menu or door's linkedLevelIndex. 
    ClearLevel();//clears everything.
    enemies.reserve(100); 
    decals.reserve(1024);
    DebugConsole::Init();
    CameraSystem::Get().StopCinematic();
    CameraSystem::Get().SetMode(CamMode::Cinematic);
    InitTextureSettings(); //set filters on specific textures
    
    levelIndex = level.levelIndex; //update current level index to new level. 
    gCurrentLevelIndex = levelIndex; //save current level globally so we can tell if we are changing levels or resuming. 

    heightmap = LoadImage(level.heightmapPath.c_str());
    ImageFormat(&heightmap, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE);

    if (!CurrentLevelIs("Ship")){  
        UpdateLoadingScreen(0.80f, "Building Terrain From Heightmap");
        terrain = BuildTerrainGridFromHeightmap(heightmap, terrainScale, 193, true); //193 bigger chunks less draw calls. 
        //instanced grass
        UpdateLoadingScreen(0.10f, "Instancing Grass");
        Grass::GenerateFromHeightmap(heightmap, terrainScale, 25.0f, 0.80f, 10000);

    }else{
        Grass::Clear();
    }


    hasIslandNav = false;

    if (heightmap.data != NULL && heightmap.width > 0)
    {
        UpdateLoadingScreen(0.10f, "Building NavGrid");
        float navSeaLevel = 60/255.0f; // match your actual sea level

        gIslandNav = HeightmapPathfinding::BuildNavGridFromHeightmap(
            heightmap,
            256, 256,
            navSeaLevel,
            terrainScale.x,
            terrainScale.z
        );

        if (gIslandNav.gridWidth > 0 && !gIslandNav.walkable.empty())
            hasIslandNav = true;
    }

    journalUI.Init();
    journalShopUI.Init();

    dungeonEntrances = level.entrances; //get level entrances from level data
    GenerateEntrances();

    VegetationInstanced::InitShader();
    VegetationInstanced::Generate();

    generateRaptors(level.raptorCount, level.raptorSpawnCenter, 6000.0f);

    ApplyLevelSetup(level); //level specific parameters

    InitOverworldWeapons();
    TutorialSetup();
    InitDialogs();

    ShaderSetup::ApplyLevelDefaultSky();
    ShaderSetup::StartLevelSkyCycle();

    if (level.isDungeon){
        isDungeon = true;
        drawCeiling = level.hasCeiling;
        UpdateLoadingScreen(.10, "Initializing Dungeon");
        
        LoadDungeonLayout(level.dungeonPath);
        ConvertImageToWalkableGrid(dungeonImg);
    
        PortalSystem::GenerateFromDungeon(dungeonImg, dungeonWidth, dungeonHeight, tileSize, floorHeight);
        // PortalSystem::InitPortalRender(512, 512);
        // PortalSystem::SetTestRenderPairFromGroup(0); // or whichever group has 2 portals

        if (!CurrentLevelIs("Ship")) ShaderSetup::gSky.skyTransition = 1.0f;
        ApplyLevelLighting(level.name);
        GenerateLightSources(floorHeight);

        UpdateLoadingScreen(.10, "Generating Floors");
        GenerateFloorTiles(floorHeight);
        GenerateBridges();
        GenerateElevators();
        GenerateSwitches(floorHeight);
        ResolveBridgeSwitches();
        UpdateLoadingScreen(.25, "Generating walls");
        GenerateWallTiles(wallHeight); //model is 400 tall with origin at it's center, so wallHeight is floorHeight + model height/2. 270
        GenerateSecrets(wallHeight);
        BindSecretWallsToRuns(); //assign wallrun index,     
        GenerateInvisibleWalls(floorHeight);
        UpdateLoadingScreen(.55, "Generating Doors");
        GenerateDoorways(floorHeight - 20, levelIndex); //calls generate doors from archways
        UpdateLoadingScreen(.65, "Generating Skirts");
        GenerateLavaSkirtsFromMask(floorHeight);
        UpdateLoadingScreen(.75, "Generating Barrels");
        GenerateBarrels(floorHeight);
        
        GenerateLaunchers(floorHeight);
        GenerateSpiderWebs(floorHeight);
        GenerateChests(floorHeight);

        GeneratePotions(floorHeight);
        GeneratePowerUps(floorHeight);
        GenerateHarpoon(floorHeight);
        GenerateKeys(floorHeight);
        GenerateWeapons(200);
        GenerateGrapplePoints(floorHeight);
        GenerateBoxesFromImage(floorHeight);

        GenerateHermitFromImage(floorHeight);
        GenerateShopKeeper();
        UpdateLoadingScreen(.85, "Generating Props");
        GenerateProps(floorHeight + 20);


        

        if (level.name != "Shop" && level.name != "Dungeon3"){ //Shop level and dungeon3 shop portal is added later. 
            PortalSystem::AddExitPortal(level.name); //add shop exits. 
        }


        if (level.name == "Ship"){
            UpdateLoadingScreen(.10, "Generating Ship");
            GenerateShipLevel();

        } 
        //generate enemies.
        GenerateEnemiesFromImage(dungeonEnemyHeight);
        OpenSecrets();   // set wallRuns[idx] enabled = false, player doesn't collide with disabled wallruns. 

        
        if (levelIndex == 4) levels[0].startPosition = {-5484.34, 180, -5910.67}; //exit dungeon 3 to dungeon enterance 2 position.
        
        //XZ dynamic lightmap + shader lighting with occlusion
        UpdateLoadingScreen(.95, "Init Dungeon Lights");
        InitDungeonLights();
        
        //init lights first then floor instance. 
        UpdateLoadingScreen(.99, "Init Dungeon Instancing");
        InitDungeonInstancing();
        miniMap.Initialize(4);
        miniMap.SetDrawSize(288.0f);


    }
   
    InitRaftCollectables(); //generate dungeon before init raft collectables.
    isLoadingLevel = false;
    //R.SetPortalShaderValues();
    UpdateLoadingScreen(.10, "Set Shader Values");
    R.SetShaderValues();
    InitShaders();
    R.SetTerrainShaderValues();

    Vector3 resolvedSpawn = ResolveSpawnPoint(level, isDungeon, first, floorHeight);
    InitPlayer(player, resolvedSpawn); //start at green pixel if there is one. otherwise level.startPos or first startPos
    if (level.name == "MiddleIsland" || level.name == "River"){
        InitNPCs();

    }

    InitWeaponBar();

    CameraSystem::Get().InitPlayerView();

    
    WeaponModelSetup::ApplyWeaponDungeonLightingIfReady(isDungeon, R.GetShader("lightingShader"));
    hasCrossbow = true;
    player.previousWeapon = WeaponType::Sword;
    player.activeWeapon = WeaponType::Crossbow;
    player.currentWeaponIndex = 0;

    StartFadeInFromBlack();
    levelLoaded = true;

    StartCutScene();

    
    first = false;
    

    
}

static float fadeValue = 0.0;   // 0 = clear, 1 = black
static int queuedLevel = -1;

inline float FadeDt() {
    // Use unpaused time, but cap it to avoid spikes
    float dt = GetFrameTime();               // or your unscaled dt source
    if (dt > 0.05f) dt = 0.05f;              // cap to 50 ms (20 fps) for fades
    return dt;
}

void StartFadeOutFromTeleport() {
    gFadePhase = FadePhase::FadingOut;
    fadeSpeed = 10.0f; //fade back in really fast
}


void StartFadeOutFromMenu() {

    fadeSpeed = 1.0f;
    queuedLevel = levelIndex;
    gFadePhase = FadePhase::FadingOut;
    // don't rely on previous value; clamp explicitly
    fadeValue = std::clamp(fadeValue, 0.0f, 1.0f);   
}


void StartFadeOutToLevel(int levelIndex) {
    fadeSpeed = 1.0f;
    queuedLevel = levelIndex;
    gFadePhase = FadePhase::FadingOut;
    // don't rely on previous value; clamp explicitly
    fadeValue = std::clamp(fadeValue, 0.0f, 1.0f);
}

void StartFadeOutToRaft()
{
    fadeSpeed = 1.0f;
    raft.raftDeparturePending = true;

    player.canMove = false;

    gFadePhase = FadePhase::FadingOut;
    fadeValue = std::clamp(fadeValue, 0.0f, 1.0f);
}

void StartFadeInFromBlack() {
    gFadePhase = FadePhase::FadingIn;
    fadeValue = 1.0f; // start fully black, then tick down
}

void BeginRaftDeparture()
{
    raft.raftDeparturePending = false;
    raft.raftDepartureActive = true;
    raft.showMessage = false;

    // Move raft to the center of the ocean
    raft.position = {0.0f, 80.0f, 0.0f};
    raft.InitBoundingBox();

    float deckY = raft.boundingBox.max.y;

    // Position player on raft
    player.position = {
        130.0f,
        deckY + 50.0f,
        80.0f
    };

    player.canMove = false;

    // Position Hermit on raft
    for (NPC& npc : gNPCs)
    {
        if (npc.type == NPCType::Hermit)
        {
            npc.position = {
                130.0f,
                deckY + 100.0f,
                0.0f
            };

            npc.isActive = true;

            // Force idle animation
            npc.state = NPCState::Idle;
            npc.animIntent = AnimIntent::Idle;
            npc.animMode = NPCAnimMode::None;
            npc.ResetAnim(0, 0, 1, 0.10f);

            break;
        }
    }

    Cutscenes::StartRaftDeparture();

    ShaderSetup::gBloom.letterboxTarget = 0.14f;

    StartFadeInFromBlack();
}


// Called every frame before any world/menu update or rendering
void UpdateFade(Camera& camera, float deltaTime) {
    (void)deltaTime;
    (void)camera;
    const float dt = FadeDt();
    switch (gFadePhase) {
    case FadePhase::FadingOut:
        if (player.position.y > 0) player.canMove = false; //player can still fall into voids, so canMove remains true if below ground level. 
        if (currentGameState == GameState::Menu){
            
            //it didn't print 0.99 it never reaches 1, clamp? 
            if (fadeValue >= 0.98) {
                //pendingLevelIndex = levelIndex; //causing bug?
                gFadePhase = FadePhase::Swapping;
                break;
            }
        }

        if (raft.raftDeparturePending)
        {
            fadeValue = fminf(1.0f, fadeValue + fadeSpeed * dt);

            if (fadeValue >= 1.0f)
            {
                BeginRaftDeparture();
            }
        }
        else if (pendingLevelIndex != -1)
        {
            fadeValue = fminf(1.0f, fadeValue + fadeSpeed * dt);

            if (fadeValue >= 1.0f)
            {
                gFadePhase = FadePhase::Swapping;
            }
        }
        else
        {
            // Fade out to spawn point
            fadeValue = fminf(1.0f, fadeValue + fadeSpeed * dt);

            if (fadeValue >= 1.0f)
                StartFadeInFromBlack();
        }

        break;

    case FadePhase::FadingIn:
        fadeValue = fmaxf(0.0f, fadeValue - fadeSpeed * dt);

        if (fadeValue <= 0.0f)
        {
            gFadePhase = FadePhase::Idle;

            if (!raft.raftDepartureActive)
                player.canMove = true;
        }

        break;

    case FadePhase::Swapping:
    case FadePhase::Idle:
        // no-op
        break;
    }

    // Only touch the shader when we are not swapping
    if (gFadePhase != FadePhase::Swapping) {
        ShaderSetup::gBloom.fadeToBlack = fadeValue;
    }
}

void InitOverworldWeapons(){
    if (unlockEntrances){ //unlock staff by hermit position on far island, if you've visited dungeon3
        // Vector3 spos = {-5790.0f, 250.0f, 5907.0f};
        // // worldWeapons.push_back(CollectableWeapon(WeaponType::MagicStaff, spos, R.GetModel("staffModel")));
        // Collectable p = {CollectableType::Harpoon, spos, R.GetTexture("harpoon"), 80};
        // collectables.push_back(p);
    }

}

void InitRaftCollectables(){

    // if (unlockEntrances && CurrentLevelIs("MiddleIsland")){
    //     Vector3 bpos = {-3444.0f, 150.0f, -4640.0f};//{5956.0f, 250.0, -4910.0f};
    //     Collectable p = {CollectableType::raftBody, bpos, R.GetTexture("raftBody"), 100.0f}; 
    //     collectables.push_back(p);

    // }

    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];  
            //automatically given on spider death. 
            // if (EqualsRGB(current, ColorOf(Code::raftMast))){
            //     Vector3 mastPos = GetDungeonWorldPos(x, y, tileSize, 200.0f);
            //     Collectable mast = {CollectableType::raftMast, mastPos, R.GetTexture("raftMast"), 100.0f};
            //     collectables.push_back(mast);

            // }

            if (EqualsRGB(current, ColorOf(Code::raftSail))){
                Vector3 sailPos = GetDungeonWorldPos(x, y, tileSize, 200.0f);
                Collectable sail = {CollectableType::raftSail, sailPos, R.GetTexture("raftSail"), 100.0f};
                collectables.push_back(sail);

            }
        }

    }


}


void InitDungeonLights(){

    UpdateLoadingScreen(.95, "Build Dynamic Lightmap");
    InitDynamicLightmap(dungeonWidth * 4); //128 for 32 pixel map. keep same ratio if bigger map. 
    InitWallDynamicLightmap(dungeonWidth * 4);
    UpdateLoadingScreen(.98, "Build Static Lightmap");
    BuildStaticLightmapOnce(dungeonLights);

    BuildDynamicLightmapFromFrameLights(frameLights); // build dynamic light map once for good luck.

    R.SetLightingShaderValues();

}

void DrawCannons(){
    for (Cannon& c : cannons){
        c.Draw();
    }

    for (CannonballPile& pile : cannonballPiles){
        pile.Draw();
    }   
}

bool HasLoadedLevel()
{
    auto& levels = GetActiveLevels();
    return gCurrentLevelIndex >= 0 &&
           gCurrentLevelIndex < (int)levels.size();
}

bool CurrentLevelIs(const std::string& name)
{
    auto& levels = GetActiveLevels();
    return HasLoadedLevel() &&
           levels[gCurrentLevelIndex].name == name;
}

void DrawDungeonWaterPlane(){
    float dungeonWorldWidth  = dungeonWidth  * tileSize;
    float dungeonWorldHeight = dungeonHeight * tileSize;

    Vector3 dungeonCenter = {
        dungeonWorldWidth  * 0.5f,
        -200.0f,
        dungeonWorldHeight * 0.5f
    };

    DrawModel(R.GetModel("waterModel"), dungeonCenter, 1.0f, WHITE);

}


void DrawWaterPlane()
{

    DrawModel(R.GetModel("waterModel"), Vector3{0, 0, 0}, 1.0f, WHITE);
}

void DebugDrawEnemyHitBox(){
    for (Character* enemy : enemyPtrs){
        if (!enemy) continue;
        DrawBoundingBox(enemy->GetBoundingBox(), WHITE);
    }
}

void DrawEnemyShadows()
{
    if (raft.raftDepartureActive) return;
    Model& shadowModel = R.GetModel("shadowQuad");

    // Keep depth testing enabled while drawing without depth writes.
    rlEnableDepthTest();
    rlDisableDepthMask();

    for (NPC& npc : gNPCs)
    {
        Vector3 groundPos = {
            npc.position.x,
            npc.GetFeetPosY() + 1.0f,
            npc.position.z
        };

        DrawModelEx(shadowModel, groundPos, {0, 1, 0}, 0.0f, {100, 100, 100}, BLACK);
    }

    for (const Character* enemy : enemyPtrs)
    {
        if (!enemy)
            continue;

        if (enemy->type == CharacterType::Bat ||
            enemy->type == CharacterType::Bug)
            continue;

        Vector3 groundPos = enemy->position;
        if (isDungeon)
        {
            groundPos.y -= 42.0f;
        }
        else
        {
            groundPos.y = GetHeightAtWorldPosition(
                enemy->position, heightmap, terrainScale) + 10.0f;
        }

        if (enemy->type == CharacterType::Trex){
            groundPos.y -= 100.0f;
        }

        float shadowSize = 100.0f;

        switch (enemy->type)
        {
            case CharacterType::GiantSpider:
                shadowSize = 300.0f;
                break;

            case CharacterType::Trex:
                shadowSize = 400.0f;
                break;

            default:
                break;
        }

        DrawModelEx(
            shadowModel,
            groundPos,
            {0, 1, 0},
            0.0f,
            {shadowSize, shadowSize, shadowSize},
            BLACK
        );
    }

    rlEnableDepthMask();
}

void MovePlayerToFreeCam(){
    //Press P to teleport player entitiy to free cam position, and enter player mode. 
    if (CameraSystem::Get().GetMode() == CamMode::Free){
        player.position = CameraSystem::Get().Active().position;
        CameraSystem::Get().SetMode(CamMode::Player);
        CameraSystem::Get().SnapAllToPlayer();
    }

}

void ClearCollected(){
    hasCrossbow = true;
    hasBlunderbuss = false;
    hasStaff = false;
    hasHarpoon = false;
    hasDoubleShot = false;
    hasFireball = false;
    hasIce = false;
    hasMissile = false;
    hasLightning = false;

    //clear power ups
    player.quadDamage = false;

    //clear inventory
    player.inventory.Clear();
    player.inventory.AddItem("HealthPotion");

    player.previousWeapon = WeaponType::Sword;
    player.activeWeapon = WeaponType::Crossbow;
    player.currentWeaponIndex = 1;

    player.gold = 0;
}

void UpdateSlashEffects(float deltaTime){
    RemoveSlashEffects();
    for (SlashEffect& s : gSlashEffects){
        UpdateSwordSlash(s, deltaTime);
    }
}


void HandleWaves(Camera& camera){
    //water
    (void)camera;
    // update position (keep your existing waterModel)
    Vector3 waterCenter = {0.0f, waterHeightY, 0.0f};
    Matrix xform = MatrixTranslate(waterCenter.x, waterCenter.y + sinf(GetTime()*0.5f)*10.9f, waterCenter.z);
    R.GetModel("waterModel").transform = xform;


}

void UnlockAllDoors(){
    for (Door& door : doors){
        if (door.isLocked) door.isLocked = false;   
    }
    SoundManager::GetInstance().Play("unlock");
}

void OpenEventLockedDoors(){
    SoundManager::GetInstance().Play("unlock"); //play unlock sound, non positionally so you can here the door unlock.

    for (size_t i = 0; i < doors.size(); i++){
        if (doors[i].eventLocked){
            doors[i].eventLocked = false;
            doors[i].isLocked = false;
            doors[i].isOpen = true; //let the monsters out

            //unlock all eventlocked doors. temporary solution. 
        }
    }
}

void removeAllCharacters(){
    enemies.clear();
    enemyPtrs.clear();
    gNPCs.clear();

}

void ToggleThirdPerson(){
    if (CameraSystem::Get().GetMode() != CamMode::ThirdPerson){
        CameraSystem::Get().SetMode(CamMode::ThirdPerson);
    }else{
        CameraSystem::Get().SetMode(CamMode::Player);
    }
}




// Darkness factor should be in [0.0, 1.0]
// 0.0 = fully dark, 1.0 = fully lit
float CalculateDarknessFactor(Vector3 playerPos, const std::vector<LightSource>& lights) {
    float maxLight = 0.0f;
    const float lightRange = 700.0f;


    for (const LightSource& l : lights) {
        float dist = Vector3Distance(playerPos, l.position);
        float contribution = Clamp(1.0f - dist / l.range, 0.0f, 1.0f) * l.intensity;
        maxLight = fmax(maxLight, contribution);
    }

    for (const LightSample& ls : frameLights){
        float dist = Vector3Distance(playerPos, ls.pos);
        float contribution = Clamp(1.0f - dist / lightRange, 0.0f, 1.0);
        maxLight = fmax(maxLight, contribution);
        
    }

    // Invert to get "darkness"
    float darkness = 1.0f - Clamp(maxLight, 0.0f, 1.0f);
    return darkness;
}



void GenerateEntrances() {
    doors.clear();
    doorways.clear();

    for (size_t i = 0; i < dungeonEntrances.size(); ++i) {
        const DungeonEntrance& e = dungeonEntrances[i];
        Door d{};
        d.position = e.position;
        
        d.doorTexture = R.GetTexture("doorTexture");
        d.isOpen = false;
        d.isLocked = e.isLocked;
        if (i == 2) d.isLocked = !unlockEntrances; //entrance 3 unlocks
        if (i == 0 && levelIndex == 0){
            d.isLocked = unlockEntrances; //lock entrance 1, prevent player from replaying first 3 levels.
            
        } 
        if (e.position.x == -5484.0f) d.isLocked = true; //entrance 2 always remains locked, make damn sure. 

        d.scale = {300, 365, 1};
        d.tint = WHITE;
        d.linkedLevelIndex = e.linkedLevelIndex;
        d.doorType = DoorType::GoToNext;

        constexpr float DOOR_MODEL_ROTATION_OFFSET = 90.0f * DEG2RAD;

        float entranceRot = e.rotationY;
        float doorVisualRot = entranceRot + DOOR_MODEL_ROTATION_OFFSET;

        d.rotationY = doorVisualRot;

        // keep old collider harmless / unused
        d.collider = { d.position, d.position };

        d.useEntranceCollider = true;
        d.entranceCollider.center = d.position;
        d.entranceCollider.rotationY = doorVisualRot; // try this first
        //d.entranceCollider.rotationY = entranceRot;
        d.entranceCollider.halfWidth = 150.0f;
        d.entranceCollider.halfDepth = 12.0f;
        d.entranceCollider.height = 365.0f;

        doors.push_back(d);

        DoorwayInstance dw{};
        dw.position = e.position;
        dw.rotationY = e.rotationY;//radians
        dw.isOpen = false;
        //dw.isLocked = d.isLocked;
        dw.tint = WHITE;
        doorways.push_back(dw);
    }


}


void generateTrex(int amount, Vector3 centerPos, float radius, float minPlayerDistance)
{
    int spawned = 0;
    int attempts = 0;

    const int maxAttempts = 2000;
    const float minCenterDistance = 2000.0f;
    const float minPlayerDistanceSqr = minPlayerDistance * minPlayerDistance;

    while (spawned < amount && attempts < maxAttempts)
    {
        ++attempts;

        float angle = GetRandomValue(0, 360) * DEG2RAD;
        float distance = (float)GetRandomValue((int)minCenterDistance, (int)radius);

        float x = centerPos.x + cosf(angle) * distance;
        float z = centerPos.z + sinf(angle) * distance;

        Vector3 spawnPos = { x, 0.0f, z };

        // Keep T-Rex far enough from player, ignoring height.
        Vector3 toPlayer = Vector3Subtract(spawnPos, player.position);
        toPlayer.y = 0.0f;

        if (Vector3LengthSqr(toPlayer) < minPlayerDistanceSqr)
        {
            continue;
        }

        float terrainHeight = GetHeightAtWorldPosition(spawnPos, heightmap, terrainScale);

        if (terrainHeight <= 80.0f)
        {
            continue;
        }

        float spriteHeight = 300.0f;
        spawnPos.y = terrainHeight + spriteHeight / 2.0f;

        Character Trex(
            spawnPos,
            R.GetTexture("trexSheet"),
            300,
            300,
            1,
            0.5f,
            1.0f,
            0,
            CharacterType::Trex
        );

        Trex.maxHealth = 2000;
        Trex.currentHealth = Trex.maxHealth;

        enemies.push_back(Trex);

        enemyPtrs.push_back(&enemies.back());

        ++spawned;
    }
}

void generateDactyls(int amount, Vector3 centerPos, float radius) {
    //Dactyls on spawn on land. Just like raptors
    int spawned = 0;
    int attempts = 0;
    const int maxAttempts = 1000;
    //try 1000 times to spawn all the raptors either above 80 on heightmap or on empty floor tiles in dungeon. 
    while (spawned < amount && attempts < maxAttempts) {
        ++attempts;

        float angle = GetRandomValue(0, 360) * DEG2RAD;
        float distance = GetRandomValue(500, (int)radius);
        float x = centerPos.x + cosf(angle) * distance;
        float z = centerPos.z + sinf(angle) * distance;

        Vector3 spawnPos = { x, 0.0f, z }; //random x, z  get height diferrently for dungeon
        
        float terrainHeight = GetHeightAtWorldPosition(spawnPos, heightmap, terrainScale);
        //if (terrainHeight <= 80.0f) continue; //try again
        //dactyls can spawn over water

        float spriteHeight = 200 * 0.5f;
        spawnPos.y = terrainHeight + spriteHeight / 2.0f;
    

        Character dactyl(spawnPos, R.GetTexture("dactylSheet"), 512, 512, 1, 0.5f, 0.5f, 0, CharacterType::Pterodactyl);
        dactyl.scale = 0.4;
        dactyl.maxHealth = 100; //one harpoon shot will kill it. otherwise we would have to figure out 3d grapple pull
        dactyl.currentHealth = dactyl.maxHealth;
        dactyl.state = CharacterState::Idle;
        enemies.push_back(dactyl);
        enemyPtrs.push_back(&enemies.back()); 
        ++spawned;
    }

}


void generateRaptors(int amount, Vector3 centerPos, float radius) {

    int spawned = 0;
    int attempts = 0;
    const int maxAttempts = 1000;
    //try 1000 times to spawn all the raptors either above 80 on heightmap or on empty floor tiles in dungeon. 
    while (spawned < amount && attempts < maxAttempts) {
        ++attempts;

        float angle = GetRandomValue(0, 360) * DEG2RAD;
        float distance = GetRandomValue(500, (int)radius);
        float x = centerPos.x + cosf(angle) * distance;
        float z = centerPos.z + sinf(angle) * distance;

        Vector3 spawnPos = { x, 0.0f, z }; //random x, z  get height diferrently for dungeon
        
        if (isDungeon) {
            // Convert world x,z to dungeon tile coordinates
            const float tileSize = 200.0f; 
            int gridX = (int)(x / tileSize);
            int gridY = (int)(z / tileSize);

            if (!IsDungeonFloorTile(gridX, gridY)) continue; //try again

            float dh = 85.0f;
            float spriteHeight = 200 * 0.5f;
            spawnPos.y = dh + spriteHeight / 2.0f;

        } else {
            float terrainHeight = GetHeightAtWorldPosition(spawnPos, heightmap, terrainScale);
            if (terrainHeight <= 80.0f) continue; //try again

            float spriteHeight = 200 * 0.5f;
            spawnPos.y = terrainHeight + spriteHeight / 2.0f;
        }

        //speed then scale. 

        Character raptor(spawnPos, R.GetTexture("raptorTexture"), 512, 512, 1, 0.5f, 0.18f, 0, CharacterType::Raptor);

        raptor.baseScale = 0.2f;

        ConfigureElite(
            raptor,
            150,                // normal health
            500,                // elite health
            raptor.baseScale, // normal scale
            0.3f,               // elite scale
            levelIndex > 7      // elites allowed
        );

        raptor.id++;
        enemies.push_back(raptor);
        enemyPtrs.push_back(&enemies.back()); 
        ++spawned;
    }


}

Character* FindEnemyById(int id)
{
    for (Character* e : enemyPtrs)
    {
        if (!e) continue;
        if (e->id == id)
            return e;
    }
    return nullptr;
}

void UpdateRaftInteraction()
{
    if (raft.raftDepartureActive) return;
    if (raft.raftDeparturePending) return;
    if (gFadePhase != FadePhase::Idle) return;

    if (raft.PlayerInRange(player.position, 700.0f) &&
        raft.IsComplete() &&
        !DebugConsole::IsOpen())
    {
        if (IsKeyPressed(KEY_E))
        {
            StartFadeOutToRaft();
        }
    }
}

// void UpdateRaftInteraction()
// {
//     if (raft.PlayerInRange(player.position, 700.0f) && raft.IsComplete() && !DebugConsole::IsOpen()){
//         if (IsKeyPressed(KEY_E)){
//             int shipLevel = 17;
//             ChangeLevel(shipLevel);
//         }
//     }
// }

void UpdateNPCs(float deltaTime){
    for (NPC& npc : gNPCs){
        //npc.Update(deltaTime);
        npc.Update(deltaTime, enemyPtrs);
        npc.UpdateAnim(deltaTime);
    }

}

void UpdateEnemies(float deltaTime) {
    if (isLoadingLevel) return;
    if (GameSettings::freezeAI) return;
    if (CameraSystem::Get().GetMode() == CamMode::Cinematic) return; //dont update enemies when in cutscenes. 
    
    for (Character* e : enemyPtrs){
        e->Update(deltaTime, player);
    }
}

void UpdateMuzzleFlashes(float deltaTime) {
    for (auto& flash : activeMuzzleFlashes) {
        flash.age += deltaTime;
    }

    // Remove expired flashes
    activeMuzzleFlashes.erase(
        std::remove_if(activeMuzzleFlashes.begin(), activeMuzzleFlashes.end(),
                       [](const MuzzleFlash& flash) { return flash.age >= flash.lifetime; }),
        activeMuzzleFlashes.end());

    // Light while any flash is active
    lightConfig.playerIntensity = activeMuzzleFlashes.empty() ? 0.5f : 0.25f;
    lightConfig.playerRadius = activeMuzzleFlashes.empty() ? 400.0f : 1600.0f;
}




void DrawChainLightnings(const Camera3D& camera){
    for (ChainLightning& cl : activeChainLightnings){
        cl.Draw(camera, R.GetTexture("gradientBar"));
    }
}

void DrawMagicMissiles()
{
    Model& missileModel = R.GetModel("magicMissile");
    Vector3 modelScale = {15, 15, 15};
    Color missileColor = Fade(PINK, 0.45f);

    if (!isDungeon) missileColor = Fade(PINK, 1.0);

    for (const MagicMissile& missile : activeMagicMissiles)
    {
        //DrawSphere(missile.position, 12.0f, PURPLE);
        Vector3 modelForward = { 0.0f, 1.0f, 0.0f };
        Vector3 direction = Vector3Normalize(missile.travelDirection);

        Vector3 rotationAxis = Vector3CrossProduct(modelForward, direction);
        float dot = Clamp(Vector3DotProduct(modelForward, direction), -1.0f, 1.0f);
        float angle = acosf(dot) * RAD2DEG;

        if (Vector3LengthSqr(rotationAxis) < 0.0001f)
        {
            rotationAxis = { 1.0f, 0.0f, 0.0f }; // Handles parallel directions
        }

        DrawModelEx(
            missileModel,
            missile.position,
            rotationAxis,
            angle,
            modelScale,
            missileColor
        );
    }
}

bool AcquireMagicMissileTarget(MagicMissile& missile)
{
    if (missile.enemyMissile)
    {
        missile.targetPoint = player.position;
        return true;
    }
    constexpr float acquisitionRange = 2000.0f;
    float closestDistanceSq = acquisitionRange * acquisitionRange;

    Character* closestEnemy = nullptr;

    for (Character* enemy : enemyPtrs)
    {
        if (!enemy || enemy->isDead) continue;

        float distanceSq = Vector3DistanceSqr(
            missile.position,
            enemy->position
        );

        // Avoid doing LOS on enemies that cannot win the search.
        if (distanceSq >= closestDistanceSq) continue;

        if (isDungeon && // only check LOS while in dungeons. 
            !DDAHasLineOfSightWorld(missile.position, enemy->position))
        {
            continue;
        }

        closestDistanceSq = distanceSq;
        closestEnemy = enemy;
    }

    if (!closestEnemy)
    {
        return false;
    }

    missile.targetPoint = closestEnemy->position;
    return true;
}

void UpdateChainLightning(float deltaTime){
    for (ChainLightning& cl : activeChainLightnings){
        cl.Update(deltaTime);
    }
}

void UpdateMagicMissile(float deltaTime)
{
    for (MagicMissile& missile : activeMagicMissiles)
    {

        if (!missile.active)
        {
            missile.explosionLightTimer = std::max(0.0f, missile.explosionLightTimer - deltaTime);
            continue;
        }

        if (missile.age >= missile.burstTime)
        {
            missile.retargetTimer -= deltaTime;


            if (missile.retargetTimer <= 0.0f)
            {
                if (AcquireMagicMissileTarget(missile))
                {
                    missile.targetAcquired = true;
                }

                missile.retargetTimer = missile.retargetInterval;
            }
        }

        missile.Update(deltaTime);
    }

    activeMagicMissiles.erase(
        std::remove_if(
            activeMagicMissiles.begin(),
            activeMagicMissiles.end(),
            [](const MagicMissile& missile)
            {
                return !missile.active && missile.explosionLightTimer <= 0.0f;
            }
        ),
        activeMagicMissiles.end()
    );
}

void FireEnemyLightning(Vector3 origin, Vector3 aimPoint, float damage, Character* caster)
{
    const Vector3 targetPoint = ClipLightningToWorld(origin, aimPoint);

    const bool reachedPlayer =
        targetPoint.x == aimPoint.x &&
        targetPoint.y == aimPoint.y &&
        targetPoint.z == aimPoint.z;

    if (reachedPlayer)
    {
        int damageVsPlayer = damage;
        player.TakeDamage(damageVsPlayer);
        // Apply damage using the same player-hit code as enemy magic missiles.
    }

    // const Color boltColor = (caster && caster->type == CharacterType::Bug)
    //     ? Color{255, 50, 50, 255}
    //     : Color{30, 120, 255, 255};

    const Color boltColor = Color{30, 120, 255, 255};

    activeChainLightnings.emplace_back(
        origin, targetPoint, nullptr, damage, reachedPlayer, caster, boltColor);

}

void UpdateBullets(Camera& camera, float dt, ParticleSystem& particleSystem)
{
    for (Bullet& b : activeBullets)
    {
        b.Update(camera, dt, particleSystem);

        if (b.exploded &&
            b.light.active &&
            b.light.detachOnDeath &&
            !b.light.detached)
        {
            b.light.detached = true;
            b.light.age = 0.0f;
            b.light.posWhenDetached = b.position;
        }

        // Ricochets can detach a light while the bullet remains alive.
        if (b.light.detached)
        {
            b.light.age += dt;
        }
    }
}

void EraseBullets() {

    activeBullets.remove_if(
        [](Bullet& b) { return b.IsDone(); }
    );
    // activeBullets.erase(
    //     std::remove_if(activeBullets.begin(), activeBullets.end(),
    //         [](Bullet& b) { return b.IsDone();}),
    //     activeBullets.end()
    // );
}

void DrawFrameLightGlows(const Camera3D& camera, const Texture2D& glowTexture)
{
    rlDrawRenderBatchActive();
    rlDisableDepthMask();  // Keep depth testing, disable depth writing
    BeginBlendMode(BLEND_ADDITIVE);


    for (const LightSample& light : frameLights)
    {
        if (light.glowRadius <= 0.0f ||
            light.glowIntensity <= 0.0f)
            continue;

        Color tint = {
            static_cast<unsigned char>(
                Clamp(light.color.x, 0.0f, 1.0f) * 255.0f),
            static_cast<unsigned char>(
                Clamp(light.color.y, 0.0f, 1.0f) * 255.0f),
            static_cast<unsigned char>(
                Clamp(light.color.z, 0.0f, 1.0f) * 255.0f),
            static_cast<unsigned char>(
                Clamp(light.glowIntensity, 0.0f, 1.0f) * 255.0f)
        };

        DrawBillboard(
            camera,
            glowTexture,
            light.pos,
            light.glowRadius,
            tint
        );
    }

    EndBlendMode();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}


void UpdateAggro(){
    if (GameSettings::forceGlobalAggro){
        for (Character* enemy : enemyPtrs){
            enemy->lastKnownPlayerPos = player.position;
            enemy->timeSinceLastSeen = 0.0f;
            // Only wake enemies that aren't already fighting.
            if (enemy->state == CharacterState::Idle ||
                enemy->state == CharacterState::Patrol)
            {
                enemy->ChangeState(CharacterState::Chase);
            }
        }
    }
}


void UpdateCannons(float deltaTime){
    for (Cannon& c : cannons){
        c.Update(deltaTime, player);

    }

    for (CannonballPile& pile : cannonballPiles){
        pile.Update(player);
    }
}

void UpdateKraken(float deltaTime){
    gKraken.Update(deltaTime, player);
    if (gKraken.isDead){
        EventLockAllDoors(false);

        if (CurrentLevelIs("Ship"))
        {
            for (NPC& npc : gNPCs)
            {
                if (npc.type == NPCType::Hermit &&
                    npc.dialogId != "hermit_5" &&
                    npc.dialogId != "hermit_outro")
                {
                    // Move Hermit to the front of the ship
                    npc.position = TileToWorld(23, 4, tileSize, npc.position.y);
                    npc.previousPosition = npc.position;
                    npc.dialogId = "hermit_5";
                    npc.isInteractable = true;
                    break;
                }
            }
        }
    }

    for (Tentacle& t : tentacles){
        if (gKraken.isDead){
            t.isDead = true;
        }
        t.Update(deltaTime, Vector3{0, 0, 0}, player, enemyPtrs);

        
    }
}

void DrawKraken(Camera& camera){
    gKraken.Draw(camera);

    for (Tentacle& t : tentacles){
        t.Draw();
    }
}

void DrawCollectableModels(const std::vector<Collectable>& collectables)
{
    for (const Collectable& c : collectables) {
        if (c.visualType != CollectableVisualType::Model)
            continue;

        DrawModelEx(
            c.model,
            c.position,
            Vector3{0.0f, 1.0f, 0.0f},
            c.modelRotation,
            Vector3{c.modelScale, c.modelScale, c.modelScale},
            WHITE
        );
    }
}



void UpdateCollectables(float deltaTime) { 
    for (size_t i = 0; i < collectables.size(); i++) {
        Collectable& c = collectables[i];

        if (isDungeon && c.type == CollectableType::Gold &&
            !c.isSpawning && !c.isHarpooned)
        {
            if (!c.fallingIntoVoid)
            {
                Vector2 tile = WorldToImageCoords(c.position);

                if (IsVoid(static_cast<int>(tile.x),
                        static_cast<int>(tile.y)))
                {
                    c.fallingIntoVoid = true;
                    c.spawnVelocityY = 0.0f;
                }
            }

            if (c.fallingIntoVoid)
            {
                c.spawnVelocityY -= 1500.0f * deltaTime;
                c.position.y += c.spawnVelocityY * deltaTime;
                c.RebuildBoxes();

                if (c.position.y < floorHeight - 1000.0f)
                {
                    collectables.erase(collectables.begin() + i);
                    i--;
                }

                continue;
            }
        }


        collectables[i].Update(deltaTime, player.position);

        // Pickup logic
        if (collectables[i].CheckPickup(player.position, 180.0f)) { //180 radius

            if (collectables[i].type == CollectableType::HealthPotion) {
                player.inventory.AddItem("HealthPotion");
                SoundManager::GetInstance().Play("clink");
            }
            else if (collectables[i].type == CollectableType::GoldKey) {
                player.hasGoldKey = true;
                SoundManager::GetInstance().Play("key");

            } else if (collectables[i].type == CollectableType::SilverKey){
                player.hasSilverKey = true;
                SoundManager::GetInstance().Play("key");
                
            }else if (collectables[i].type == CollectableType::SkeletonKey){
                player.hasSkeletonKey = true;
                SoundManager::GetInstance().Play("key");

            }else if (collectables[i].type == CollectableType::Gold) {
                player.gold += collectables[i].value;
                SoundManager::GetInstance().Play("key");

            } else if (collectables[i].type == CollectableType::ManaPotion) {
                player.inventory.AddItem("ManaPotion");
                SoundManager::GetInstance().Play("clink");

            } else if (collectables[i].type == CollectableType::Harpoon) {
                hasHarpoon = true;
                SoundManager::GetInstance().Play("ratchet");
                JournalData::Progress::DiscoverJournalEntry(
                    JournalData::JournalEntryID::FoundHarpoon
                );

            } else if (collectables[i].type == CollectableType::raftMast) {
                //call journal here. 
                JournalData::Progress::DiscoverJournalEntry(JournalData::JournalEntryID::RaftMast);
                raft.hasMast = true;

            } else if (collectables[i].type == CollectableType::raftBody) {
                raft.hasBody = true; // resurface journal entry. We should trigger hasbody to true there. So you dont actually have to pick it up. 

            } else if (collectables[i].type == CollectableType::raftSail) {
                JournalData::Progress::DiscoverJournalEntry(JournalData::JournalEntryID::RaftSail);
                raft.hasSail = true;
            }

            collectables.erase(collectables.begin() + i);
            i--;
        }
    }
}




void UpdateDecals(float deltaTime){
    //update decal animation timers
    for (auto& d : decals) {
        d.Update(deltaTime);
        
    }
    decals.erase(std::remove_if(decals.begin(), decals.end(),
                [](const Decal& d) { return !d.alive; }),
                decals.end());
}




void DrawBullets(Camera& camera) {
    for (const Bullet& b : activeBullets) {
        b.Draw(camera);
    }

}

void ActivatePowerUp(){
    if (journalShopUI.IsOpen()) return;

    switch (player.currentPowerUp)
    {
    case PowerUpType::QuadDamage:
        player.quadDamage = true;

        player.currentPowerUp = PowerUpType::None;
        player.powerUpTimer = 30.0f;
        SoundManager::GetInstance().Play("QuadDamage");
        break;

    case PowerUpType::Haste:
        player.haste = true;

        player.currentPowerUp = PowerUpType::None;
        player.powerUpTimer = 30.0f;
        SoundManager::GetInstance().Play("Haste");
        break;

    case PowerUpType::OverHealth:
        player.currentPowerUp = PowerUpType::None;
        player.maxHealth = 200.0f;
        player.currentHealth = player.maxHealth;
        SoundManager::GetInstance().Play("overHealth");
        break;
    
    default:
        break;
    }
}

void SpawnTentacle(Vector3 startPos, bool onRight){
    Tentacle tentacle;
    //offset the underbelly in the opposite direction if onRight is true. 
    tentacle.undersideOffset = onRight ? Vector3{ 15.0f, -8.0f,  0.0f } : Vector3{ -15.0f, -8.0f,  0.0f };
    tentacle.Init(startPos, 13, 150.0f); //13, 150.0f
    tentacles.push_back(tentacle);
}

void EventLockAllDoors(bool lock){
    //specifically for ship level, but could be reused for other boss fights. 
    for (Door& door : doors){
        if (lock){
            door.isOpen = false; //closes all doors. I guess that's ok. 
            door.eventLocked = true;
        }else{
            door.eventLocked = false;
        }
    }
}



// void DrawCeilings()
// {
//     const float half = tileSize * 0.5f;

//     for (const Vector3& pos : ceilingTiles)
//     {
//         Vector3 a = { pos.x - half, pos.y, pos.z - half };
//         Vector3 b = { pos.x + half, pos.y, pos.z - half };
//         Vector3 c = { pos.x + half, pos.y, pos.z + half };
//         Vector3 d = { pos.x - half, pos.y, pos.z + half };

//         DrawTriangle3D(a, b, c, GRAY);
//         DrawTriangle3D(a, c, d, GRAY);
//     }
// }



void DrawOverworldProps() {
    auto& levels = GetActiveLevels();

    for (const auto& p : levels[levelIndex].overworldProps) {
        
        const char* modelKey =
            (p.type == PropType::Barrel) ? "barrelModel" :
            (p.type == PropType::FirePit)? "campFire": "barrelModel";

        Vector3 propPos = p.position;
        float propY = GetHeightAtWorldPosition(propPos, heightmap, terrainScale);
        propPos.y = propY;
        DrawModelEx(R.GetModel(modelKey), propPos,
                    {0,1,0}, p.yawDeg, {p.scale,p.scale,p.scale}, WHITE);
    }

}





Vector3 ResolveSpawnPoint(const LevelData& level, bool isDungeon, bool first, float floorHeight) 
{
    Vector3 resolvedSpawn = level.startPosition; // default fallback

    bool last = (raft.IsComplete() && CurrentLevelIs("MiddleIsland"));

    if (first || last) {
        resolvedSpawn = {5475.0f, 300.0f, -5665.0f}; // hardcoded spawn for first level
    }

    if (isDungeon) {
        Vector3 pixelSpawn = FindSpawnPoint(dungeonPixels, dungeonWidth, dungeonHeight, tileSize, floorHeight + player.height/2);
        if (pixelSpawn.x != 0 || pixelSpawn.z != 0) {
            resolvedSpawn = pixelSpawn; // green pixel overrides everything
        }
    }

    return resolvedSpawn;
}

void InitNPCs() //spawn hermit on island. 
{
    gNPCs.clear();
    auto& levels = GetActiveLevels();
    NPC hermit;
    hermit.type = NPCType::Hermit;
    //(1304.0f, 316.0f, -1141.0f)
    Vector3 hermitStart = {4851.0f, 318.0f, -5552.0f};
    //Vector3 hermitFarIsland = {-5815.0f, 304.0f, 6359.0f};

    Vector3 newHermitPos = hermitStart;
    if (levels[levelIndex].name == "River"){
        newHermitPos = Vector3{5531.0f, 320.0f, -4990.0f};
    }

    hermit.position = newHermitPos;

    Vector3 toPlayer = Vector3Subtract(player.position, hermit.position);
    toPlayer.y = 0.0f;

    float rotY = atan2f(toPlayer.x, toPlayer.z) * RAD2DEG;
    
    hermit.Init(
        R.GetTexture("hermitSheet"), // or hermitTex
        400,                    // frame width
        400,                    // frame height
        0.4f,                   // scale (tweak until it feels right)
        rotY

    );

    // Idle pose (single frame)
    hermit.ResetAnim(
        /*row*/ 0,
        /*start*/ 0,
        /*count*/ 1,
        /*speed*/ 0.05f
    );

    // Interaction
    hermit.interactRadius = 400.0f;

    if (CurrentLevelIs("River")){
        gHermitIntroDone = false;
        gHermitFollowing = false;
        hermit.canFollow = false;
        hermit.dialogId = "hermit_2";
    }else if (CurrentLevelIs("MiddleIsland")){
        hermit.dialogId = raft.IsComplete() ? "hermit_3" : "hermit_intro";
    }else{
        hermit.dialogId = "";
    }
    

    hermit.tint = { 220, 220, 220, 255 }; //darker when not interacting.
    hermit.isInteractable = true;
    hermit.position.y = hermit.GetFeetPosY() + (hermit.frameHeight/2) * hermit.scale;
    gNPCs.push_back(hermit);
}



float GetHeightAtWorldPosition(Vector3 position, Image& heightmap, Vector3 terrainScale) {
    //read heightmap pixels and return the height in world space. 
    int width = heightmap.width;
    int height = heightmap.height;
    unsigned char* pixels = (unsigned char*)heightmap.data;

    // Convert world X/Z into heightmap image coordinates
    float xPercent = (position.x + terrainScale.x / 2.0f) / terrainScale.x;
    float zPercent = (position.z + terrainScale.z / 2.0f) / terrainScale.z;

    // Clamp to valid range
    xPercent = Clamp(xPercent, 0.0f, 1.0f);
    zPercent = Clamp(zPercent, 0.0f, 1.0f);

    // Convert to pixel indices
    int x = (int)(xPercent * (width - 1));
    int z = (int)(zPercent * (height - 1));
    int index = z * width + x;

    // Get grayscale pixel and scale to world height
    float heightValue = (float)pixels[index] / 255.0f;
    return heightValue * terrainScale.y;
}

void FireMagicMissiles(Vector3 startPosition, Vector3 forwardDirection, Vector3 targetPoint, bool enemyMissile)
{
    float damageMultiplier = player.quadDamage ? 4.0f : 1.0f;
    for (int i = 0; i < 3; ++i)
    {
        activeMagicMissiles.emplace_back(
            startPosition,
            forwardDirection,
            targetPoint,
            enemyMissile,
            i == 1  // middle missile carries the volley’s sound
        );

        MagicMissile& missile = activeMagicMissiles.back();

        missile.carriesLight = (i == 0);
        missile.qDamage = damageMultiplier;

        SoundManager::GetInstance().PlaySoundAtPosition("missileLaunch", missile.position, player.position, 0.0f, 3000.0f);

    }
    
}



void DrawReticle(WeaponType& weaponType){
    if (player.isCarrying) return; //Don't draw reticle, if carrying a box. 
    if (weaponType == WeaponType::Blunderbuss){
        Texture2D tex = R.GetTexture("shotgunReticle");

        float minScale = 0.25f;
        float maxScale = 1.0f;


        player.spreadDegrees = Lerp(player.spreadMinDeg, player.spreadMaxDeg, player.crosshairBloom);

        float scale = Lerp(minScale, maxScale, player.crosshairBloom);



        // ---- Tunables ----
        //const float scale      = 0.33f;                 // change this freely
        const float xBias      = 0.01f;                // your 0.51f -> +1% width bias
        const float yOffsetPct = 0.10f;                // 10% down
        Color tint = { 255, 0, 0, 50 };                // semi-transparent red
        Color islandTint = {255, 0, 0, 75};           //brighter reticle outside. 
        Color minTint = {255, 0, 0, 150};
        // ---- Position (screen space) ----
        float x = GetScreenWidth()  * (0.5f + xBias);
        float y = GetScreenHeight() * 0.5f + GetScreenHeight() * yOffsetPct;

        // ---- Source & destination rects ----
        Rectangle src = { 0, 0, (float)tex.width, (float)tex.height };

        // Destination rect is centered on (x, y) via origin
        Rectangle dst = { x, y, tex.width * scale, tex.height * scale };
        Vector2 origin = { dst.width * 0.5f, dst.height * 0.5f };

        Color finalTint = (isDungeon) ? tint : islandTint;
        if (scale == minScale) finalTint = minTint;
        DrawTexturePro(tex, src, dst, origin, 0.0f, finalTint);

    }else if (weaponType == WeaponType::Crossbow){
        float yOffset = 100.0f;
        Vector2 ret = {
            GetScreenWidth()  * 0.51f,
            GetScreenHeight() * 0.5f + yOffset //half the screen height
        };
        
        DrawLineV({ret.x - 6, ret.y}, {ret.x + 6, ret.y}, RAYWHITE);
        DrawLineV({ret.x, ret.y - 6}, {ret.x, ret.y + 6}, RAYWHITE);
    }
    
}

float GetMaxFrameTimeMs()
{
    static float maxFrameTimeMs = 0.0f;
    static float displayedMaxMs = 0.0f;
    static float timer = 0.0f;

    float deltaTime = GetFrameTime();
    float frameTimeMs = deltaTime * 1000.0f;

    if (frameTimeMs > maxFrameTimeMs)
    {
        maxFrameTimeMs = frameTimeMs;
    }

    timer += deltaTime;

    if (timer >= 1.0f)
    {
        displayedMaxMs = maxFrameTimeMs;
        maxFrameTimeMs = 0.0f;
        timer -= 1.0f;
    }

    return displayedMaxMs;
}

void InitTextureSettings(){
    SetTextureFilter(
        R.GetTexture("borderLeft"),
        TEXTURE_FILTER_BILINEAR
    );

    SetTextureFilter(
        R.GetTexture("borderRight"),
        TEXTURE_FILTER_BILINEAR
    );

    SetTextureFilter(
        R.GetTexture("paper"),
        TEXTURE_FILTER_BILINEAR
    );

}

static const Character* GetNearestEnemy(
    Vector3 position,
    float maxDistance = 3000.0f)
{
    const Character* nearestEnemy = nullptr;
    float nearestDistSq = maxDistance * maxDistance;

    Vector2 pTile = WorldToTile(position);

    for (const Character* enemy : enemyPtrs)
    {
        if (!enemy || enemy->isDead)
            continue;

        float distSq = Vector3DistanceSqr(position, enemy->position);

        if (distSq >= nearestDistSq)
            continue;

        if (isDungeon)
        {
            Vector2 eTile = WorldToTile(enemy->position);

            if (!DDAHasLineOfSight(pTile, eTile))
                continue;
        }

        nearestDistSq = distSq;
        nearestEnemy = enemy;
    }

    return nearestEnemy;
}

static const char* CharacterStateToString(CharacterState state)
{
    switch (state)
    {
        case CharacterState::Idle:        return "Idle";
        case CharacterState::Chase:       return "Chase";
        case CharacterState::Attack:      return "Attack";
        case CharacterState::RunAway:     return "RunAway";
        case CharacterState::Freeze:      return "Freeze";
        case CharacterState::Stagger:     return "Stagger";
        case CharacterState::Reposition:  return "Reposition";
        case CharacterState::Patrol:      return "Patrol";
        case CharacterState::MeleeAttack: return "MeleeAttack";
        case CharacterState::Harpooned:   return "Harpooned";
        case CharacterState::Shamble:     return "Shamble";
        case CharacterState::Death:       return "Death";
        //case CharacterState::WaitForPath: return "WaitForPath";
        default:                          return "Unknown";
    }
}

static const char* CharacterTypeToString(CharacterType type)
{
    switch (type)
    {
        case CharacterType::Raptor:      return "Raptor";
        case CharacterType::Skeleton:    return "Skeleton";
        case CharacterType::Pirate:      return "Pirate";
        case CharacterType::Spider:      return "Spider";
        case CharacterType::Ghost:       return "Ghost";
        case CharacterType::Trex:        return "T-Rex";
        case CharacterType::GiantSpider: return "GiantSpider";
        case CharacterType::Pterodactyl: return "Pterodactyl";
        case CharacterType::Wizard:      return "Wizard";
        case CharacterType::Bat:         return "Bat";
        case CharacterType::Bug:         return "Bug";
        case CharacterType::Zombie:      return "Zombie";
        case CharacterType::Captain:     return "Captain";
        default:                         return "Unknown";
    }
}

void UpdateOverlayInfo(DebugOverlayInfo& overlayInfo){
    CamMode mode = CameraSystem::Get().GetMode(); 
    int freeCam = (mode == CamMode::Free) ? true : false;
    auto& levels = GetActiveLevels();
    overlayInfo.elapsedTime = ElapsedTime;
    overlayInfo.freeCam = freeCam;
    overlayInfo.useVsync = GameSettings::useVsync;
    overlayInfo.useBloom = GameSettings::useBloom;
    overlayInfo.useDDALighting = GameSettings::useDDALighting;
    overlayInfo.showCeiling = drawCeiling;
    overlayInfo.fps = GetFPS();
    overlayInfo.maxFrameTimeMs = GetMaxFrameTimeMs();
    overlayInfo.levelName = levels[gCurrentLevelIndex].name.c_str();
    overlayInfo.levelIndex = gCurrentLevelIndex;
    overlayInfo.drawDistance = GameSettings::maxDrawDist;
    overlayInfo.fovY = CameraSystem::Get().Active().fovy;
    overlayInfo.visibleInstances = GameSettings::gVisibleDungeonInstanceCount;
    overlayInfo.totalInstances = GameSettings::gTotalDungeonInstanceCount;
    overlayInfo.totalFoliage = VegetationInstanced::GetTotalInstanceCount();
    overlayInfo.visibleFoliage = VegetationInstanced::GetVisibleInstanceCount();
    overlayInfo.totalTerrainChunks = terrainStats.totalChunks;
    overlayInfo.visibleTerrainChunks = terrainStats.visibleChunks;

    overlayInfo.staticLights = dungeonLights.size();
    overlayInfo.dynamicLights = frameLights.size();
    overlayInfo.dungeonWidth  = dungeonWidth;
    overlayInfo.dungeonHeight = dungeonHeight;
    overlayInfo.lightmapWidth = gDynamic.tex.width;
    overlayInfo.lightmapHeight = gDynamic.tex.height;
    overlayInfo.skyTransition = ShaderSetup::gSky.skyTransition;
    overlayInfo.activeEnemies = enemyPtrs.size();




    // Nearest living enemy
    const Character* nearest = GetNearestEnemy(player.position);
    overlayInfo.nearestEnemy = nearest
        ? CharacterTypeToString(nearest->type)
        : "None";
    overlayInfo.enemyState = nearest
        ? CharacterStateToString(nearest->state)
        : "None";

    overlayInfo.activeBullets = activeBullets.size();
    overlayInfo.maxParticles = particleSystem.GetMaxParticleCount();
    overlayInfo.activeParticles = particleSystem.GetActiveParticleCount();
    overlayInfo.currentWeapon = WeaponTypeToString(player.activeWeapon);
    overlayInfo.showFreeCameraHint = true;
    overlayInfo.lookForward = player.lookForward;
    overlayInfo.rotationY = player.rotation.y;


}

void ToggleFreeCam(){
    auto m = CameraSystem::Get().GetMode();
    if (m == CamMode::Free){
        GameSettings::drawMinimap = true;
        player.position = CameraSystem::Get().Active().position; //teleport player to free cam position. 
    }else{
        GameSettings::drawMinimap = false;
    }
    CameraSystem::Get().SetMode(m == CamMode::Player ? CamMode::Free : CamMode::Player);
    CameraSystem::Get().SnapAllToPlayer();

}

void GiveKeys(){
    player.hasGoldKey = true;
    player.hasSilverKey = true;
    player.hasSkeletonKey = true;
    SoundManager::GetInstance().Play("key");
}

void GiveWeapons(){
    hasBlunderbuss = true; 
    hasCrossbow = true;
    hasHarpoon = true;
    hasStaff = true;
    hasDoubleShot = true;
    hasFireball = true;
    hasIce = true;
    hasMissile = true;
    hasLightning = true;
    player.activeWeapon = WeaponType::Blunderbuss;
    SoundManager::GetInstance().Play("reload");
}

void KillEnemies(){
    for (Character* enemy : enemyPtrs){
        enemy->TakeDamage(enemy->maxHealth);
    }
}

void TeleportPlayerToEnd(){
    for (Door& door : doors){
        if (door.doorType == DoorType::GoToNext){
            //check neighboring tiles for a valid one. teleport there. 
            Vector2 doorTile = WorldToImageCoords(door.position);
            Vector2 teleportTile;
            if (FindFirstWalkableNeighbor(doorTile.x, doorTile.y, teleportTile)){
                Vector3 telePos = GetDungeonWorldPos((int)teleportTile.x, (int)teleportTile.y, tileSize, floorHeight);
                player.position = telePos;

                return; //stop after first valid GoToNext door
            }else{
                std::cout << "No Valid Tile\n";
            }

        }
    }
}

void ToggleVSync()
{
    GameSettings::useVsync = !GameSettings::useVsync;

    if (GameSettings::useVsync)
    {
        SetWindowState(FLAG_VSYNC_HINT);
        SetTargetFPS(0); // Let vsync control the frame pacing
    }
    else
    {
        ClearWindowState(FLAG_VSYNC_HINT);
        SetTargetFPS(0); // Uncapped
    }
}

void UpdateWorldFrame(float dt, Player& player) {

    PlayerView pv{
        player.position,
        player.rotation.y,
        player.rotation.x,
        player.isSwimming,
        player.onBoard,
        player_boat.position,
        0.0f //dip
        
    };

    CameraSystem::Get().SyncFromPlayer(pv); //synce to players rotation

    // Update camera (handles free vs player internally)
    CameraSystem::Get().Update(dt);

}

static void RebuildEnemyPtrs()
{
    enemyPtrs.clear();
    enemyPtrs.reserve(enemies.size());

    for (Character& e : enemies)
    {
        enemyPtrs.push_back(&e);
    }
}

void DropManaPotion(Vector3 dropPos)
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

void DropGold(Vector3 dropPos, int count, int radius)
{
    if (count <= 0)
    {
        return;
    }

    const Vector2 start = WorldToImageCoords(dropPos);
    const int startX = static_cast<int>(start.x);
    const int startY = static_cast<int>(start.y);

    if (startX < 0 || startY < 0 ||
        startX >= dungeonWidth || startY >= dungeonHeight)
    {
        return;
    }

    std::vector<Vector2> validTiles;

    for (int y = startY - radius; y <= startY + radius; ++y)
    {
        for (int x = startX - radius; x <= startX + radius; ++x)
        {
            if (x < 0 || y < 0 || x >= dungeonWidth || y >= dungeonHeight)
            {
                continue;
            }

            if (!walkable[x][y])
            {
                continue;
            }

            const Vector2 target = {
                static_cast<float>(x),
                static_cast<float>(y)
            };

            if (!DDAHasLineOfSight(start, target))
            {
                continue;
            }

            validTiles.push_back(target);
        }
    }

    Collectable gold(
        CollectableType::Gold,
        dropPos,
        R.GetTexture("coinTexture"),
        15
    );

    gold.value = 1;
    gold.baseY = dropPos.y - 32;
    gold.isSpawning = true;
    gold.spawnVelocityY = 1500.0f;

    for (int i = 0; i < count; ++i)
    {
        Vector2 dropTile = start;

        if (!validTiles.empty())
        {
            const int index = GetRandomValue(0, static_cast<int>(validTiles.size()) - 1);
            dropTile = validTiles[index];

            validTiles[index] = validTiles.back();
            validTiles.pop_back();
        }

        gold.StartDrop(GetDungeonWorldPos(
            dropTile.x, dropTile.y, tileSize, gold.baseY
        ));
        collectables.push_back(gold);
    }
}

void UpdateEnemyDrops()
{
    for (Character* e : enemyPtrs)
    {
        if (e->deathTimer <= 0.0f || !e->canDropGold)
        {
            continue;
        }

        e->canDropGold = false;

        bool dropsGold = GetRandomValue(1, 100) <= 80;

        switch (e->type)
        {
            case CharacterType::GiantSpider:
                DropGold(e->position, 4);
                break;

            case CharacterType::Spider:
                // Spiders don't have pockets.
                break;

            case CharacterType::Bat:
                break;

            case CharacterType::Skeleton:
                if (dropsGold)
                {
                    DropGold(e->position, GetRandomValue(1, 2));
                }
                break;

            case CharacterType::Pirate:
                // Pirates always carry some gold.
                DropGold(e->position, GetRandomValue(1, 3));
                break;

            case CharacterType::Wizard:
                if (dropsGold)
                {
                    DropGold(e->position, GetRandomValue(1, 4));
                }

                // Independent 50% chance for mana.
                if (GetRandomValue(0, 1) == 1)
                {
                    DropManaPotion(e->position);
                }
                break;

            default:
                break;
        }
    }
}

void eraseCharacters() {
    // Remove dead enemies

    // IMPORTANT: enemies is a vector → pointers invalid after erase or reallocation
    // Always rebuild enemyPtrs after modifying this container
    enemies.erase(std::remove_if(enemies.begin(), enemies.end(),
        [](const Character& e) {
            return e.isDead && e.deathTimer > 5.0f; //is dead AND deathtimer > 5, keeps dead bodies for 5 seconds.
        }),
        enemies.end());

    // Rebuild enemyPtrs
    RebuildEnemyPtrs();
}

void ClearLevel() {
    
    removeAllCharacters();
    ClearDungeon();
    RemoveAllVegetation();
    ClearDungeonInstancingSources();
    ClearDungeonProps();
    EventLockAllDoors(false);
    ShopPortals::ResetForLevelLoad();
    PortalSystem::Clear();
    VegetationInstanced::Clear();
    SpawnManager::Clear();
    activeBullets.clear();
    activeMagicMissiles.clear();
    activeChainLightnings.clear();
    billboardRequests.clear();
    bridges.clear();
    dungeonEntrances.clear();
    masts.clear();
    tentacles.clear();
    cannons.clear();
    g_powerUps.clear();
    player_boat = {};
    
     //unload mesh and heightmap when switching levels. if they exist
    if (heightmap.data != nullptr) UnloadImage(heightmap); 
    UnloadTerrainGrid(terrain);

    isDungeon = false;
    player.hasGoldKey = false;
    player.hasSilverKey = false;
    player.hasSkeletonKey = false;

}



