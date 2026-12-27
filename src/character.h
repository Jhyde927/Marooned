#pragma once

#include "raylib.h"
#include "player.h"
#include <vector>
#include "emitter.h"
#include "utilities.h"
#include "decal.h"

enum class CharacterType {
    Raptor,
    Skeleton,
    Pirate,
    Spider,
    Ghost,
    Trex,
    GiantSpider,
    Pterodactyl,
    Wizard,
    Bat,
    Bug,
    Zombie,
    Captain
   
};


enum class CharacterState {
    Idle, 
    Chase,
    Attack,
    RunAway,
    Freeze,
    Stagger,
    Reposition,
    Patrol,
    MeleeAttack,
    Harpooned,
    Shamble,
    Death,
};

enum class SpawnSource {
    Map,
    Spawner,
    Player
};

struct AnimDesc {
    int row;
    int frames;
    float frameTime;
    bool loop;

};

enum class FacingMode
{
    Approaching,
    ApproachingDiagonal,
    Strafing,
    LeavingDiagonal,
    Leaving
};



class Character {
public:
    Vector3 position;
    Texture2D texture;
    Vector3 previousPosition;
    CharacterState state = CharacterState::Idle;
    Emitter bloodEmitter;
    
    int frameWidth, frameHeight;
    int currentFrame, maxFrames;
    int rowIndex;
    float animationTimer, animationSpeed;
    int animationStart = 0;
    int animationFrameCount = 1;
    float scale;
    float rotationY = 0.0f; // in degrees
    float stateTimer = 0.0f;
    float stepTimer = 0.0f;
    int id = -1;
    float baseScale = 0.5f;
    float raptorSpeed = 700.0f;
    float raptorSoundCooldown = 0.0f;
    Vector3 patrolTarget{0,0,0};
    bool hasPatrolTarget = false;
    float wanderAngle = 0.0f;
    Vector3 velocity = {0,0,0};     // steering velocity (world units/sec) flying enemies    
    bool isDead = false;
    bool hasFired = false;
    bool animationLoop;
    bool canSee;
    float spriteHeight;
    int lastAttackid = -1;
    float deathTimer = 0.0f;
    float attackCooldown = 0.0f;
    float attackChargeTime = 1.8f;
    float chaseDuration = 0.0f;
    float hitTimer = 0.0f;
    float freezeTimer = 0.0f;
    float runawayAngleOffset = 0.0f;
    int patrolRadius = 3;
    bool hasRunawayAngle = false;
    float idleThreshold = 0.0f; // for random movements when idle
    float randomDistance = 0.0f; //how far away to run before stopping. 
    float randomTime = 0.0f;
    float pathCooldownTimer = RandomFloat(0.25, 0.55);
    Vector2 lastPlayerTile = {-1, -1}; // Initialized to invalid tile
    float skeleSpeed = 650;
    bool playerVisible = false;
    float timeSinceLastSeen = 9999.0f;  // Large to start
    float forgetTime = 5.0f;           // After 3 seconds of no visibility, give up
    Vector3 lastKnownPlayerPos;
    bool hasLastKnownPlayerPos = false;
    int failedPathAttempts = 0;
    bool canBleed = true;
    float radius = 100;
    int maxHealth = 150;
    int currentHealth = maxHealth;
    float accumulateDamage = 0.0f;

    bool canMelee = true;
    bool   isLeaving = false;          // choose "walk away" row vs "walk toward"
    float  prevDistToPlayer = -1.0f;   // for distance trend fallback
    Vector3 prevPos = {0,0,0};         // to compute velocity
    Vector3 fleeTarget = { 0, 0, 0 };
    Vector3 harpoonTarget = {0, 0, 0};   // usually player position (updated each frame)
    unsigned int lastBulletIDHit = 2;
    int    approachStreak = 0;         // hysteresis counters
    int    leaveStreak    = 0;
    int    strafeStreak = 0;
    int approachDiagonalStreak = 0;
    int leaveDiagonalStreak = 0;
    float strafeSideSign = 1.0f; // >0 = one way, <0 = the other
    bool    hasFleeTarget = false;
    bool overLava = false;
    bool overVoid = false;
    bool lavaDamageApplied = false;
    bool lostLimb = false;
    bool canDropGold = true;
    float harpoonDuration = 2.0f;
    float harpoonMinDist  = 175.0f; // stop just in front of player

    int   navPathIndex = -1;        // current waypoint
    bool  navHasPath   = false;     // are we using nav path for this chase?

    // optional: to avoid rebuilding path too often
    float navRepathTimer = 0.0f;
    static constexpr float NAV_REPATH_INTERVAL = 1.5f; // seconds, tweak

    //Giant Spider
    float spiderAgroTimer = 0.0f;
    bool canLayEgg = true;
    int spiderWalkSoundId = 0;
    float spiderWalkStopTimer = 0.0f;
    bool spiderAgro = false;

    //dactyl
    float verticalVel   = 0.0f;   // Y velocity
    float desiredAlt    = 0.0f;   // target altitude above ground
    bool  inAir         = false;  // optional latch: are we airborne?
    float patrolAlt     = 1200.0f;

    //Bat bob
    float bobPhase = 0.0f;        // radians
    float bobSpeed = 3.5f;        // radians per second
    float bobAmplitude = 18.0f;   // world units
    float hoverHeight = 225.0f;   // base offset above ground

    //bloat
    bool bloatBat = false;
    bool hasExploded = false;

    //Bug
    //Give each Bug a different starting phase at spawn.
    float bugWeavePhase = 0.0f;
    float bugHoverY = 0.0f;
    float bugBobPhase = 0.0f;

    float chaseSoundTimer = 0.0f;
    bool wasChasing = false;

    bool isElite = false;

    bool iceWizard = false;
    bool arcaneWizard = false;
    bool lightningWizard = false;

    //pirates vs zombies
    Character* target = nullptr;
    float targetDist = 99999999.0f;
    bool  targetCanSee = false;
    float targetRefreshTimer = 0.0f; // like pathCooldownTimer
    bool canLoseLimb = true;
    bool canGib = true;
    bool canRes = true;
    float shambleCooldown = 1.0f; //zombie shamble

    //wizard missile stream
    float missileCastRemaining = 0.0f;
    float missileBurstTimer = 0.0f;

    //fail safe
    float offPathTimer = 0.0f;

    FacingMode facingMode = FacingMode::Approaching;
    CharacterType type;
    SpawnSource spawnSource = SpawnSource::Map;
    std::vector<Vector2> currentPath;
    std::vector<Vector3> currentWorldPath;

    std::vector<Vector3> navPath;   // heightmap pathfinding path

    Character(Vector3 pos, Texture2D& tex, int fw, int fh, int frames, float speed, float scl, int row = 0, CharacterType t = CharacterType::Raptor);
    BoundingBox GetBoundingBox() const;
    Vector3 ComputeRepulsionForce(const std::vector<Character*>& allRaptors, float repulsionRadius = 500.0f, float repulsionStrength = 6000.0f);
    Vector3 GetFeetPos() const;
    void SetFeetPos(const Vector3& feet);
    void ApplyGroundSnap();
    void Update(float deltaTime, Player& player);
    void UpdateTrexAI(float deltaTime, Player& player);
    void UpdateRaptorAI(float deltaTime, Player& player);
    void UpdateDactylAI(float deltaTime, Player& player);
    void UpdateAltitude(float dt, float groundY, float desiredAltitude);
    void UpdateAI(float deltaTime, Player& player); 
    void UpdateSkeletonAI(float deltaTime, Player& player);
    void UpdateZombieAI(float deltaTime, Player& player);
    void UpdateBatAI(float deltaTime, Player& player);
    void UpdateGiantSpiderAI(float deltaTime, Player& player);
    void UpdateGiantSpiderWalkSound(bool isMoving);
    void UpdatePirateAI(float deltaTime, Player& player);
    void UpdateWizardAI(float deltaTime, Player& player);
    void UpdateBugAI(float dt);
    void UpdatePlayerVisibility(const Vector3& playerPos, float dt, float epsilon);
    bool FindRepositionTarget(const Player& player, const Vector3& selfPos, Vector3& outTarget);
    void RecoverFromUnwalkableTile(float deltaTime);

    void AlertNearbySkeletons(const Vector3& alertOrigin, float radius);
    void UpdateRaptorVisibility(const Player& player, float dt);
    void UpdatePatrolSteering(float dt);
    void UpdateChaseSteering(float dt);
    void SetPath(Vector2 start);
    void UpdateMovementAnim();
    void SetPathTo(const Vector3& goalWorld);
    bool ChooseFleeTarget();
    void BuildPathToPlayer();
    bool ChoosePatrolTarget();
    bool BuildPathTo(const Vector3& goalWorld);
    void PlayDeathSound();
    void TakeDamage(int amount);
    void SpawnGibs();
    void SetAnimation(int row, int frames, float speed, bool loop=true);
    void playRaptorSounds();
    void PlayDamageSounds();
    void SpawnFlyingGib(Vector3 spawnPos, DecalType type, const std::string& textureName, bool emitBlood);
    void ChangeState(CharacterState next);
    bool MoveAlongPath(std::vector<Vector3>& path, Vector3& pos, float& yawDeg,float speed, float dt, float arriveEps = 25.0f, Vector3 repulsion = {});
    void UpdatePatrol(float deltaTime);
    void UpdateRunaway(float deltaTime);
    void UpdateRunawaySteering(float dt);
    void UpdateChase(float deltaTime);
    void UpdateChaseSound(float deltaTime, Player& player);
    void UpdateTrexStepSFX(float dt);
    void ApplyAreaDamage();
    AnimDesc GetAnimFor(CharacterType type, CharacterState state);
    void UpdateTargeting(float dt, Player& player, const std::vector<Character*>& enemyPtrs);
    void UpdateLeavingFlag(const Vector3& playerPos, const Vector3& playerPrevPos);
    void AddSwordDecal();
    void HandleSpiderAgro();
    void RefreshAnimation();
    void UnlockCreature(CharacterType type);

};

