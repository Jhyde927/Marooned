// world.h
#pragma once
#include "raylib.h"
#include "player.h"
#include <vector>
#include "character.h"
#include "bullet.h"
#include "vegetation.h"
#include "decal.h"
#include "level.h"
#include "collectable.h"
#include "collectableWeapon.h"
#include "list"
#include "dungeonGeneration.h"
#include "shadows.h"
#include "miniMap.h"
#include "heightmapPathfinding.h"
#include "main_menu.h"
#include "NPC.h"
#include "portal.h"
#include "raft.h"
#include "tentacle.h"
#include "powerUps.h"
#include "kraken.h"
#include "cannon.h"
#include "cannonballPile.h"
#include "debug_overlay.h"
#include "JournalUI.h"
#include "JournalShopUI.h"
#include "particleSystem.h"
#include "magicMissile.h"
#include "chainLightning.h"

enum class GameState {
    Menu,
    Playing,
    LoadingLevel,
    Quit
};

// Globals or in a FadeController:
enum class FadePhase { Idle, FadingOut, Swapping, FadingIn };

extern Image heightmap;
extern Kraken gKraken;
extern Vector3 terrainScale;
extern ParticleSystem particleSystem;


//gobal vars
extern Player player;
extern Vector3 boatPosition;
extern Vector3 startPosition;
extern Vector3 playerSpawnPoint;

extern Vector3 waterPos;
extern Vector3 bottomPos;

extern MiniMap miniMap;
extern Raft raft;
extern JournalUI journalUI;
extern JournalShopUI journalShopUI;

extern bool showStats;
extern bool controlPlayer;
extern bool isDungeon;
extern float dungeonPlayerHeight; 
extern float floorHeight;
extern float wallHeight;
extern unsigned char* heightmapPixels;
extern int selectedOption; // 0 = Start, 1 = Quit
extern int levelIndex;
extern int previousLevelIndex;
extern int pendingLevelIndex;
extern bool modsSelected;

extern float boatSpeed;
extern float waterHeightY;
extern float ceilingHeight;
extern bool switchFromMenu;
extern float tileSize;

extern float menuDrawDist;

extern bool first;
extern float dungeonEnemyHeight;
extern float ElapsedTime;
extern bool debugInfo;
extern bool isLoadingLevel;
extern float weaponDarkness;
extern bool drawCeiling;
extern bool unlockEntrances;
extern bool playerInit;
extern float fade;
extern bool hasStaff;
extern bool hasBlunderbuss;
extern bool hasCrossbow;
extern bool hasHarpoon;
extern bool hasDoubleShot;
extern bool hasIce;
extern bool hasMissile;
extern bool hasLightning;
extern bool drawCeiling;
extern bool levelLoaded;
extern bool isFullscreen;
extern bool hasIslandNav;
extern int gEnemyCounter;
extern int gCurrentLevelIndex; //for resuming game
extern bool gModsSelected; // for correct resume behavior
extern bool quitQued;
extern float lavaOffsetY;
extern bool enteredDungeon1;

extern Model oceanModel;
extern GameState currentGameState;
extern FadePhase gFadePhase;
extern MainMenu::State gMenu;
extern HeightmapNavGrid gIslandNav;
extern TreeShadowMask gTreeShadowMask;
extern std::vector<DungeonEntrance> dungeonEntrances;
//extern std::vector<Bullet> activeBullets;
extern std::list<Bullet> activeBullets; // instead of std::vector
extern std::vector<MagicMissile> activeMagicMissiles;
extern std::vector<ChainLightning> activeChainLightnings;
extern std::vector<Decal> decals;
extern std::vector<Collectable> collectables;
extern std::vector<PowerUpPickup> g_powerUps;
extern std::vector<MuzzleFlash> activeMuzzleFlashes;
extern std::vector<CollectableWeapon> worldWeapons;
extern std::vector<Portal> portals;
extern std::vector<Character> enemies;  
extern std::vector<Character*> enemyPtrs;
extern std::vector<NPC> gNPCs;
extern std::vector<Tentacle> tentacles;
extern std::vector<Cannon> cannons;
extern std::vector<CannonballPile> cannonballPiles;

LevelData &GetLevel(int i);
LevelData &GetLevel(int i, bool modded);
PreviewInfo &GetLevelPreview(int i);
PreviewInfo &GetLevelPreview(int i, bool modded);
std::vector<LevelData> &GetLevelVector();
std::vector<PreviewInfo> &GetLevelPreviewVector();

Character* FindEnemyById(int id);
void ClearLevel();
void InitLevel(LevelData& level, Camera& camera);
void InitDungeonLights();
void UpdateFade(Camera& camera, float deltaTime);
void removeAllCharacters();
void generateRaptors(int amount, Vector3 centerPos, float radius);
void generateDactyls(int amount, Vector3 centerPos, float radius);
void generateTrex(int amount, Vector3 centerPos, float radius, float minPlayerDistance);

void GenerateEntrances();
void HandleWaves(Camera& camera);
void UpdateEnemies(float deltaTime);
void UpdateNPCs(float deltaTime);
void DrawEnemyShadows();
void UpdateMuzzleFlashes(float deltaTime);

void UpdateMagicMissile(float deltaTime);
void UpdateChainLightning(float deltaTime);

void UpdateBullets(Camera& camera, float dt, ParticleSystem& particleSystem);
void EraseBullets();
void UpdateEnemyDrops();
float CalculateDarknessFactor(Vector3 playerPos, const std::vector<LightSource>& lights);
void UpdateDecals(float deltaTime);
void UpdateCollectables(float deltaTime);
void DrawBullets(Camera& camera);
void DrawOverworldProps();
void DrawCannons();
void UpdateCannons(float deltaTime);
void EventLockAllDoors(bool lock);
void DrawReticle(WeaponType& weaponType);
Vector3 ResolveSpawnPoint(const LevelData& level, bool isDungeon, bool first, float floorHeight);
float GetHeightAtWorldPosition(Vector3 position, Image& heightmap, Vector3 terrainScale);
void UpdateWorldFrame(float dt, Player& player);
void StartFadeOutToLevel(int levelIndex);
void StartFadeOutFromTeleport();
void StartFadeInFromBlack(); 
void OpenEventLockedDoors();
void InitOverworldWeapons();
void InitRaftCollectables();
void InitMenuLevel(LevelData& level);
void MovePlayerToFreeCam();
void InitShaders();
void EnterMenu();
void UpdateShadersPerFrame(float deltaTime, float ElapsedTime, Camera& camera);
void InitNPCs();
void eraseCharacters();
void DrawWaterPlane();
void DrawDungeonWaterPlane();
void ActivatePowerUp();
bool HasLoadedLevel();
bool CurrentLevelIs(const std::string& name);
void UpdateSlashEffects(float deltaTime);
void UpdateKraken(float deltaTime);
void DrawKraken(Camera& camera);
void SpawnTentacle(Vector3 startPos, bool onRight);
void ToggleFreeCam();
void GiveWeapons();
void ClearCollected();
void GiveKeys();
void UnlockAllDoors();
void KillEnemies();
void TeleportPlayerToEnd();
void ToggleVSync();
void UpdateOverlayInfo(DebugOverlayInfo& overlayInfo);
void InitBootScreen(float screenWidth, float screenHeight);
void ToggleThirdPerson();
void DrawCollectableModels(const std::vector<Collectable>& collectables);
void UpdateAggro();
void InitTextureSettings();
void UpdateRaftInteraction();
void DrawMagicMissiles();
void UpdateMagicMissile(float deltaTime);
void FireMagicMissiles(Vector3 startPosition, Vector3 forwardDirection, Vector3 targetPoint, bool enemyMissile); 
void DrawFrameLightGlows(const Camera3D& camera, const Texture2D& glowTexture);
void DrawChainLightnings(const Camera3D& camera);
void ChangeLevel(int idx);
void DropGold(Vector3 dropPos, int count, int radius = 1);
void FireEnemyLightning(Vector3 origin, Vector3 aimPoint, float damage, Character* caster);
void DebugDrawEnemyHitBox();
