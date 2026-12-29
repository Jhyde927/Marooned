#include "dungeonGeneration.h"
#include "raymath.h"
#include <iostream>
#include "player.h"
#include "vector"
#include "world.h"
#include "rlgl.h"
#include "sound_manager.h"
#include "transparentDraw.h"
#include "pathfinding.h"
#include "resourceManager.h"
#include "utilities.h"
#include "dungeonColors.h"
#include "lighting.h"
#include <cstdint>
#include "spiderEgg.h"
#include "viewCone.h"
#include <algorithm>
#include "ui.h"
#include "box.h"
#include "switch_tile.h"
#include "powerUps.h"
#include "spawn_manager.h"
#include "game_settings.h"
#include "dungeon_props.h"
#include "dungeonInstancing.h"
#include "load_timer.h"
#include "shopPortals.h"
#include "elevator.h"
#include <cstring>


Texture2D ceilingVoidMaskTex;
Texture2D ceilingMaskTex;
std::vector<uint8_t> voidMask;
std::vector<uint8_t> ceilingMask; 
std::vector<uint8_t> lavaMask; // width*height, 1 = lava, 0 = not
std::vector<unsigned char> elevatedMask; //
std::vector<int> elevatorMask;
// 1 = ship wall/hull tile, 0 = not hull
std::vector<uint8_t> shipWallMask;


std::vector<LightSample> frameLights;
std::vector<LauncherTrap> launchers;
//std::vector<FloorTile> floorTiles; //no floor tile struct anymore, we push straight to intancing. 
std::vector<FloorTile> lavaTiles;
std::vector<WallInstance> wallInstances;
//std::vector<CeilingTile> ceilingTiles;
std::vector<BarrelInstance> barrelInstances;
std::vector<SpiderWebInstance> spiderWebs;
std::vector<ChestInstance> chestInstances;
std::vector<DoorwayInstance> doorways;
std::vector<Door> doors;
std::vector<SecretWall> secretWalls;
std::vector<PillarInstance> pillars;
std::vector<WallRun> wallRunColliders;
std::vector<InvisibleWall> invisibleWalls;
std::vector<LightSource> dungeonLights; //static lights.
std::vector<GrapplePoint> grapplePoints;
std::vector<WindowCollider> windowColliders;
std::vector<Box> boxes;
std::vector<ShipMast> masts;
std::vector<BridgeTile> bridgeTiles;
std::vector<BoundingBox> elevatedFloorColliders;

std::vector<Vector3> ceilingTiles;

std::vector<Fire> fires;
static std::vector<DoorDelayedAction> gDoorDelayed;
static constexpr float kDoorDelay = 0.25f;

Image dungeonImg; //save the dungeon info globaly
Color* dungeonPixels = nullptr;
int dungeonWidth = 0;
int dungeonHeight = 0;

float lavaTimer = 0.0f;
float tickDamage = 0.5;

bool  bridgeActivated = false;
float bridgeTimer = 0.0f;


size_t gStaticLightCount = 0; 

using namespace dungeonColors;

// Epsilon for float compares
static inline bool NearlyEq(float a, float b, float eps = 1e-4f) { return fabsf(a - b) < eps; }


Mesh GenerateCeilingMesh()
{
    Mesh mesh{};

    const float half = tileSize * 0.5f;

    mesh.vertexCount = 4;
    mesh.triangleCount = 2;

    // Allocate memory for mesh data
    mesh.vertices = static_cast<float*>(
        MemAlloc(mesh.vertexCount * 3 * sizeof(float)));

    mesh.normals = static_cast<float*>(
        MemAlloc(mesh.vertexCount * 3 * sizeof(float)));

    mesh.texcoords = static_cast<float*>(
        MemAlloc(mesh.vertexCount * 2 * sizeof(float)));

    mesh.indices = static_cast<unsigned short*>(
        MemAlloc(mesh.triangleCount * 3 * sizeof(unsigned short)));

    // Vertices centered around the origin
    const float vertices[] = {
        -half, 0.0f, -half,  // A
         half, 0.0f, -half,  // B
         half, 0.0f,  half,  // C
        -half, 0.0f,  half   // D
    };

    // Downward-facing normals
    const float normals[] = {
        0.0f, -1.0f, 0.0f,
        0.0f, -1.0f, 0.0f,
        0.0f, -1.0f, 0.0f,
        0.0f, -1.0f, 0.0f
    };

    // Texture coordinates
    const float texcoords[] = {
        0.0f, 0.0f,
        1.0f, 0.0f,
        1.0f, 1.0f,
        0.0f, 1.0f
    };

    // Same winding as our working DrawTriangle3D version
    const unsigned short indices[] = {
        0, 1, 2,
        0, 2, 3
    };

    std::memcpy(mesh.vertices, vertices, sizeof(vertices));
    std::memcpy(mesh.normals, normals, sizeof(normals));
    std::memcpy(mesh.texcoords, texcoords, sizeof(texcoords));
    std::memcpy(mesh.indices, indices, sizeof(indices));

    // Upload static mesh to GPU
    UploadMesh(&mesh, false);

    return mesh;
}

void DebugOpenAllDoors(){
    for (Door& door : doors){
        door.isOpen = true;
        door.isLocked = false;
        walkable[door.tileX][door.tileY]    = false;
        walkableBat[door.tileX][door.tileY] = false;

    }
}

void ScheduleDoorAction(int doorIndex, bool open, bool relockOnClose)
{
    if (doorIndex < 0 || doorIndex >= (int)doors.size()) return;

    Door& door = doors[doorIndex];

    // Replace any pending action for this door
    for (auto& a : gDoorDelayed)
    {
        if (a.doorIndex == doorIndex)
        {
            a.open = open;
            a.relockOnClose = relockOnClose;
            a.t = kDoorDelay;
            
            return;
        }
    }



    SoundManager::GetInstance().PlaySoundAtPosition(
        open ? "doorOpen" : "doorClose",
        door.position,
        player.position,
        0.0f, 4000.0f
    );

    gDoorDelayed.push_back({ doorIndex, open, relockOnClose, kDoorDelay });
}


void UpdateDoorDelayedActions(float dt)
{
    for (int i = (int)gDoorDelayed.size() - 1; i >= 0; --i)
    {
        auto& a = gDoorDelayed[i];
        a.t -= dt;
        if (a.t > 0.0f) continue;

        const int di = a.doorIndex;
        Door& door = doors[di];

        door.isOpen = a.open;

            // Wait until enemies have cleared the doorway
        if (!a.open)
        {
            bool occupied = false;

            for (Character* enemy : enemyPtrs)
            {
                if (!enemy || enemy->isDead) continue;

                if (CheckCollisionBoxSphere(
                        door.collider,
                        enemy->position,
                        enemy->radius))
                {
                    occupied = true;
                    break;
                }
            }

            if (occupied)
            {
                a.t = 0.1f;
                continue;
            }
        }

        // Keep doorway in sync
        if (di >= 0 && di < (int)doorways.size())
        {
            doorways[di].isOpen = a.open;
        }

        // Keep walkability in sync with door state
        if (a.open)
        {
            SetTileWalkable(door.tileX, door.tileY, true);
        }
        else
        {
            SetTileUnwalkable(door.tileX, door.tileY, true);
        }

        // Locking rules
        if (a.open)
        {
            // Opening never implies "lock"
            door.isLocked = false;
        }
        else
        {
            // Only relock when caller asked for it (floor switch)
            if (a.relockOnClose)
            {
                door.isLocked = true;
            }
        }

        gDoorDelayed.erase(gDoorDelayed.begin() + i);
    }
}

void CloseDoor(int doorIndex, bool eventLock)
{
    if (doorIndex < 0 || doorIndex >= (int)doors.size())
        return;

    Door& door = doors[doorIndex];

    door.isOpen = false;

    if (eventLock)
    {
        door.eventLocked = true;
        door.isLocked = true;
    }

        //play close door sound
    SoundManager::GetInstance().Play("doorClose");

    // Keep doorway in sync.
    if (doorIndex < (int)doorways.size())
    {
        doorways[doorIndex].isOpen = false;
    }

    // Closed doors block all pathfinding.
    SetTileUnwalkable(
        door.tileX,
        door.tileY,
        true
    );



}

Vector3 ColorToNormalized(Color color) {
    return (Vector3){
        color.r / 255.0f,
        color.g / 255.0f,
        color.b / 255.0f
    };
}

float ColorAverage(Color c) {
    return ((c.r + c.g + c.b) / 3.0f) / 255.0f;
}

void ConfigureElite(Character& enemy, int normalHealth, int eliteHealth, float normalScale, float eliteScale, bool elitesAllowed)
{
    enemy.isElite = 
        elitesAllowed &&
        GetRandomValue(0, 99) < GameSettings::BossPercentage; //2 percent maybe still too much. 

    if (enemy.isElite)
    {
        enemy.maxHealth = eliteHealth;
        enemy.currentHealth = eliteHealth;
        enemy.scale = eliteScale;
    }
    else
    {
        enemy.maxHealth = normalHealth;
        enemy.currentHealth = normalHealth;
        enemy.scale = normalScale;
    }
}

void GeneratePowerUps(float Height) {
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];
            float pHeight = Height + 100.0f;

            if (EqualsRGB(current, ColorOf(Code::quadDamage))) {
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, pHeight);
                pos.y += elevationHeight * elevatedMask[Idx(x,y)]; //elevated powerups. 
                PowerUpPickup powerUp = {PowerUpType::QuadDamage, pos, R.GetTexture("quadDamage")};

                g_powerUps.push_back(powerUp);
            }

            if (EqualsRGB(current, ColorOf(Code::haste))) {
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, pHeight);
                PowerUpPickup powerUp = {PowerUpType::Haste, pos, R.GetTexture("haste")};
                g_powerUps.push_back(powerUp);
            }

            if (EqualsRGB(current, ColorOf(Code::overHealth))) {
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, pHeight);
                PowerUpPickup powerUp = {PowerUpType::OverHealth, pos, R.GetTexture("overHealth")};
                g_powerUps.push_back(powerUp);
            }

            if (EqualsRGB(current, ColorOf(Code::doubleShot))){
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, pHeight);
                PowerUpPickup powerUp = {PowerUpType::DoubleShot, pos, R.GetModel("cannonBalls")};
                powerUp.useModel = true;
                powerUp.scale = 10.0f;
                g_powerUps.push_back(powerUp);
            }



        }
    }

}



void GenerateWeapons(float Height){
    worldWeapons.clear();

    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            if (EqualsRGB(current,ColorOf(Code::MagicStaffDarkRed))) { // Dark red staff
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, Height);
                worldWeapons.push_back(CollectableWeapon(WeaponType::MagicStaff, pos, R.GetModel("staffModel")));

            }

            if (EqualsRGB(current, ColorOf(Code::Blunderbuss))) {
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, Height);
                worldWeapons.push_back(CollectableWeapon(WeaponType::Blunderbuss, pos, R.GetModel("blunderbuss")));
            }
        }
    }
}

void GenerateSecrets(float baseY)
{
    secretWalls.clear();

    for (int y = 0; y < dungeonHeight; ++y) {
        for (int x = 0; x < dungeonWidth; ++x) {

            Color c = dungeonPixels[y * dungeonWidth + x];
            if (!EqualsRGB(c, ColorOf(Code::SecretDoor))) continue;

            SecretWall sw{};
            sw.position = GetDungeonWorldPos(x, y, tileSize, baseY);

            // Neighbor checks
            bool left  = (x > 0) &&
                IsWallColor(dungeonPixels[y * dungeonWidth + (x - 1)]);
            bool right = (x < dungeonWidth - 1) &&
                IsWallColor(dungeonPixels[y * dungeonWidth + (x + 1)]);
            bool up    = (y > 0) &&
                IsWallColor(dungeonPixels[(y - 1) * dungeonWidth + x]);
            bool down  = (y < dungeonHeight - 1) &&
                IsWallColor(dungeonPixels[(y + 1) * dungeonWidth + x]);

            // Infer orientation
            if ((left || right) && !(up || down)) {
                sw.rotationY = 90.0f;   // horizontal wall run
            }
            else if ((up || down) && !(left || right)) {
                sw.rotationY = 0.0f;    // vertical wall run
            }
            else {
                // Corner or ambiguous — pick one (you like the squeeze anyway)
                sw.rotationY = 0.0f;
            }

            sw.wallRunIndex = -1;
            sw.opened = true; 

            secretWalls.push_back(sw);
        }
    }
}




void OpenSecrets(){
    for (SecretWall& sw : secretWalls){
        if (sw.wallRunIndex >= 0 && sw.wallRunIndex < (int)wallRunColliders.size()) {
            if (sw.opened){
                wallRunColliders[sw.wallRunIndex].enabled = false;

            }
        }
    }
}

void UpdateDungeonChests()
{
    constexpr int OPEN_END_FRAME = 10;

    for (ChestInstance& chest : chestInstances)
    {
        float distToPlayer =
            Vector3Distance(player.position, chest.position);

        if (distToPlayer < 300.0f &&
            IsKeyPressed(KEY_E) &&
            !chest.open &&
            !chest.animPlaying)
        {
            chest.animPlaying = true;
            chest.animFrame = 0.0f;

            SoundManager::GetInstance().Play("chestOpen");
        }

        if (chest.animPlaying)
        {
            chest.animFrame += GetFrameTime() * 50.0f;

            if (chest.animFrame >= OPEN_END_FRAME)
            {
                chest.animFrame = OPEN_END_FRAME;
                chest.animPlaying = false;
                chest.open = true;
            }
        }
        else if (chest.open && chest.canDrop)
        {
            chest.canDrop = false;
            DropChestTreasure(chest);

        }
    }
}

static inline Vector3 BoxCenter(const BoundingBox& b)
{
    return {
        (b.min.x + b.max.x) * 0.5f,
        (b.min.y + b.max.y) * 0.5f,
        (b.min.z + b.max.z) * 0.5f
    };
}

std::vector<BoundingBox> GatherWallBoxesNear(Vector3 desired)
{
    std::vector<BoundingBox> out;

    const float radius    = 400.0f; // 300 + padding
    const float radiusSqr = radius * radius;

    // Optional: reduce reallocs
    out.reserve(wallRunColliders.size() + doors.size() * 3);

    // --- wall runs ---
    for (const WallRun& wall : wallRunColliders)
    {
        const Vector3 center = BoxCenter(wall.bounds);
        if (Vector3DistanceSqr(center, desired) < radiusSqr)
            out.push_back(wall.bounds);
    }

    // --- doors ---
    for (const Door& door : doors)
    {
        // When closed, collide against the main door collider.
        if (!door.isOpen)
        {
            const Vector3 center = BoxCenter(door.collider);
            if (Vector3DistanceSqr(center, desired) < radiusSqr)
                out.push_back(door.collider);
        }
        else
        {
            // When open, collide against the side colliders (door frame / jamb).
            for (const BoundingBox& side : door.sideColliders)
            {
                const Vector3 center = BoxCenter(side);
                if (Vector3DistanceSqr(center, desired) < radiusSqr)
                    out.push_back(side);
            }
        }
    }

    return out;
}



BoundingBox MakeWallBoundingBox(const Vector3& start, const Vector3& end,
                                float thickness, float height)
{
    Vector3 minv = Vector3Min(start, end);
    Vector3 maxv = Vector3Max(start, end);

    const float halfT = thickness * 0.5f;

    if (NearlyEq(start.x, end.x)) {
        // Edge runs along Z, expand thickness in X
        minv.x -= halfT; maxv.x += halfT;
    } else if (NearlyEq(start.z, end.z)) {
        // Edge runs along X, expand thickness in Z
        minv.z -= halfT; maxv.z += halfT;
    } else {
        // Diagonal edge (shouldn't happen for skirts) — expand in both just in case
        minv.x -= halfT; maxv.x += halfT;
        minv.z -= halfT; maxv.z += halfT;
    }

    maxv.y += height; // if you use this path elsewhere; for pits we'll override Ys below
    return { minv, maxv };
}


bool TileNearSolid(int tx, int tz)
{
    // Check 8-neighborhood around this tile
    for (int dz = -1; dz <= 1; ++dz)
    {
        for (int dx = -1; dx <= 1; ++dx)
        {
            if (dx == 0 && dz == 0) continue;

            int nx = tx + dx;
            int nz = tz + dz;

            // Out of bounds counts as solid (prevents edge leaks)
            if (nx < 0 || nz < 0 || nx >= dungeonWidth || nz >= dungeonHeight){
                return true;
            }


            Color c = dungeonPixels[nz * dungeonWidth + nx];

            // Treat any wall / closed door / opaque tile as solid
            if (EqualsRGB(c, ColorOf(Code::Wall))){
                return true;
            }


            // If you encode doors separately:
            if (EqualsRGB(c, ColorOf(Code::Doorway)))
            {
                int doorIndex = GetDoorIndexAtTile(nx, nz);
                if (doorIndex >= 0 && !doors[doorIndex].isOpen)
                    return true;
            }
        }
    }

    return false;
}



void LoadDungeonLayout(const std::string& imagePath) {
    if (dungeonPixels) {
        UnloadImageColors(dungeonPixels); //erase the previous pixels 
    }

    dungeonImg = LoadImage(imagePath.c_str());
    dungeonPixels = LoadImageColors(dungeonImg);
    dungeonWidth = dungeonImg.width;
    dungeonHeight = dungeonImg.height;


}

Vector3 FindSpawnPoint(Color* pixels, int width, int height, float tileSize, float baseY) {
    //look for the green pixel
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            Color current = pixels[y * width + x];
            if (EqualsRGB(current, ColorOf(Code::PlayerStart))) { //pure green
                return GetDungeonWorldPos(x, y, tileSize, baseY);
            }
        }
    }
    return Vector3{ 0, baseY, 0 }; // fallback if none found
}


int Idx(int x, int y)
{
    return y * dungeonWidth + x;
}

bool IsLava(int gx, int gy)
{
    if (gx < 0 || gx >= dungeonWidth ||
        gy < 0 || gy >= dungeonHeight)
        return false;

    return lavaMask[Idx(gx, gy)] != 0;
}

bool IsVoid(int gx, int gy)
{
    if (gx < 0 || gx >= dungeonWidth ||
        gy < 0 || gy >= dungeonHeight)
        return true;

    return voidMask[Idx(gx, gy)] != 0;
}
float GetDungeonFloorHeight(float imageX, float imageY)
{
    if (imageX < 0 || imageX >= dungeonWidth ||
        imageY < 0 || imageY >= dungeonHeight)
        return floorHeight;

    int x = static_cast<int>(imageX);
    int y = static_cast<int>(imageY);

    int index = Idx(x, y);

    // Moving elevator
    int elevatorIndex = elevatorMask[index];

    if (elevatorIndex != -1)
    {
        return elevators[elevatorIndex].position.y;
    }

    // Stationary floor
    return floorHeight + elevationHeight * elevatedMask[index];
}

static std::vector<Color> ceilingMaskRGBA;

void CreateCeilingMaskTexture(int w, int h)
{
    Image img = GenImageColor(w, h, BLACK);
    ceilingMaskTex = LoadTextureFromImage(img);
    UnloadImage(img);

    SetTextureFilter(ceilingMaskTex, TEXTURE_FILTER_POINT);
    SetTextureWrap(ceilingMaskTex, TEXTURE_WRAP_CLAMP);
}



inline bool InBounds(int x, int y) {
    return x >= 0 && y >= 0 && x < dungeonWidth && y < dungeonHeight;
}

inline bool IsVoidTile(const std::vector<uint8_t>& mask, int x, int y) {
    // Treat out-of-bounds as void so edges behave nicely
    if (!InBounds(x,y)) return true;
    return mask[Idx(x,y)] != 0;
}

bool IsPlatformIslandTile(int x, int y, const std::vector<uint8_t>& voidMaskLocal)
{
    // Only consider solid tiles
    if (IsVoidTile(voidMaskLocal, x, y)) return false;

    int voidCount = 0;
    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            if (ox == 0 && oy == 0) continue;
            if (IsVoidTile(voidMaskLocal, x + ox, y + oy)) voidCount++;
        }
    }

    // Tune this:

    return voidCount >= 4; //lowest it can be before holes in normal ceilings
}

void UpdateCeilingMaskTextureFromCPU()
{
    ceilingMaskRGBA.resize(dungeonWidth * dungeonHeight);

    for (int i = 0; i < dungeonWidth * dungeonHeight; ++i)
    {
        unsigned char v = ceilingMask[i]; // 0 or 255
        ceilingMaskRGBA[i] = Color{ v, v, v, 255 };
    }

    UpdateTexture(ceilingMaskTex, ceilingMaskRGBA.data());
}

void UpdateBridges(float dt)
{
    const float riseSpeed = 1500.0f;
    const float retractDelay = 1.5f;
    const float soundRange = 5000.0f;
    const float soundLeadTime = 0.2f;
    const float buildDelayMultiplier = 0.7f;

    for (Bridge& bridge : bridges)
    {
        bridge.timer += dt;

        for (BridgeTile& tile : bridge.tiles)
        {
            float delay = (bridge.activated != bridge.reverse)
                ? tile.delay
                : (bridge.tiles.size() - 1) * bridge.tileDelay - tile.delay;

            // Build rapidly, retract at normal speed
            if (bridge.activated)
            {
                delay *= buildDelayMultiplier;
            }
            else
            {
                delay += retractDelay;
            }

            if (bridge.timer < delay) continue;

            if (bridge.activated)
            {
                if (tile.active) continue;

                float previousY = tile.position.y;

                tile.position.y += riseSpeed * dt;

                // Play whoosh before reaching target height
                float soundY = tile.targetY - riseSpeed * soundLeadTime;

                if (previousY < soundY && tile.position.y >= soundY)
                {
                    Vector3 soundPos = {
                        tile.position.x,
                        tile.targetY,
                        tile.position.z
                    };

                    SoundManager::GetInstance().StartPositionalSound(
                        "floorWoosh",
                        soundPos,
                        player.position,
                        player.lookForward,
                        soundRange
                    );
                }

                // Tile has reached target height
                if (tile.position.y >= tile.targetY)
                {
                    tile.position.y = tile.targetY;
                    tile.active = true;

                    voidMask[Idx(tile.tileX, tile.tileY)] = 0;
                    SetTileWalkable(tile.tileX, tile.tileY, false);
                }
            }
            else
            {
                if (tile.position.y <= floorHeight - 1000.0f)
                    continue;

                // Play whoosh once when retraction begins
                if (tile.active)
                {
                    SoundManager::GetInstance().StartPositionalSound(
                        "floorWoosh",
                        tile.position,
                        player.position,
                        player.lookForward,
                        soundRange
                    );

                    tile.active = false;

                    voidMask[Idx(tile.tileX, tile.tileY)] = 255;
                    SetTileUnwalkable(tile.tileX, tile.tileY, false);
                }

                // Lower the tile
                tile.position.y -= riseSpeed * dt;

                if (tile.position.y < floorHeight - 1000.0f)
                {
                    tile.position.y = floorHeight - 1000.0f;
                }
            }

            DungeonInstanceSource& src =
                gDungeonInstanceSources[tile.instanceIndex];

            src.position = tile.position;

            // Hide bridge tiles 900 units below target height
            if (tile.position.y < floorHeight - 900.0f)
            {
                src.transform = MatrixScale(0.0f, 0.0f, 0.0f);
            }
            else
            {
                src.transform = MakeFloorTransform(tile.position);
            }
        }
    }
}

void GenerateBridges()
{
    bridges.clear();

    std::vector<bool> visited(
        dungeonWidth * dungeonHeight, false
    );

    for (int y = 0; y < dungeonHeight; y++)
    {
        for (int x = 0; x < dungeonWidth; x++)
        {
            int index = y * dungeonWidth + x;

            if (visited[index]) continue;

            Color current = dungeonPixels[index];

            if (current.a == 0) continue;

            if (!EqualsRGB(current, ColorOf(Code::BridgeTile)) &&
                !EqualsRGB(current, ColorOf(Code::BridgeStart)) &&
                !EqualsRGB(current, ColorOf(Code::ElevatedBridge)) &&
                !EqualsRGB(current, ColorOf(Code::BridgeAnchor)))
                continue;

            // Find all connected bridge tiles
            std::vector<Vector2> connectedTiles =
                FindConnectedBridgeTiles(
                    x, y,
                    dungeonPixels,
                    dungeonWidth,
                    dungeonHeight,
                    ColorOf(Code::BridgeTile),
                    ColorOf(Code::BridgeStart),
                    ColorOf(Code::ElevatedBridge),
                    ColorOf(Code::BridgeAnchor),
                    visited
                );

            Bridge bridge;
            bridge.tileDelay = 0.25f;
            bridge.id = 0;

            int bridgeElevation = 0;
            bool foundAnchor = false;

            // Determine elevation and bridge ID
            for (Vector2 coord : connectedTiles)
            {
                int tx = static_cast<int>(coord.x);
                int ty = static_cast<int>(coord.y);

                int idx = Idx(tx, ty);

                // Entire bridge inherits elevation
                if (elevatedMask[idx] > 0)
                {
                    bridgeElevation = elevatedMask[idx];
                }

                // Decode corner markers around bridge anchor
                if (EqualsRGB(dungeonPixels[idx],
                              ColorOf(Code::BridgeAnchor)))
                {
                    if (foundAnchor)
                    {
                        TraceLog(LOG_WARNING,
                            "Multiple bridge anchors at (%i, %i)",
                            tx, ty);
                        continue;
                    }

                    foundAnchor = true;

                    bridge.id = GetBridgeID(
                        dungeonPixels,
                        dungeonWidth,
                        dungeonHeight,
                        tx, ty,
                        ColorOf(Code::BridgeIDVoid)
                    );
                }
            }

            // Warn about duplicate bridge IDs
            if (bridge.id != 0)
            {
                for (const Bridge& existing : bridges)
                {
                    if (existing.id == bridge.id)
                    {
                        TraceLog(LOG_WARNING,
                            "Duplicate bridge ID %i",
                            bridge.id);
                        break;
                    }
                }
            }

            // Generate individual bridge tiles
            for (Vector2 coord : connectedTiles)
            {
                BridgeTile tile;

                tile.tileX = static_cast<int>(coord.x);
                tile.tileY = static_cast<int>(coord.y);

                // All tiles inherit the bridge elevation,
                // including BridgeStart and BridgeAnchor.
                elevatedMask[Idx(tile.tileX, tile.tileY)] =
                    bridgeElevation;

                tile.targetY =
                    floorHeight + elevationHeight * bridgeElevation;

                // All bridges originate in the depths of the void
                tile.position = GetDungeonWorldPos(
                    tile.tileX,
                    tile.tileY,
                    tileSize,
                    floorHeight - 1000.0f
                );

                tile.delay = bridge.tiles.size() * bridge.tileDelay;

                tile.instanceIndex =
                    static_cast<int>(gDungeonInstanceSources.size());

                AddFloorInstanceSource(
                    tile.position, FloorType::Normal
                );

                // Hide the bridge initially
                gDungeonInstanceSources[tile.instanceIndex].transform =
                    MatrixScale(0.0f, 0.0f, 0.0f);

                bridge.tiles.push_back(tile);
            }

            TraceLog(LOG_INFO,
                "Generated bridge ID %i with %i tiles, elevation %i",
                bridge.id,
                static_cast<int>(bridge.tiles.size()),
                bridgeElevation);

            bridges.push_back(std::move(bridge));
        }
    }
}

void ResolveBridgeSwitches()
{
    TraceLog(LOG_INFO,
        "ResolveBridgeSwitches called: %i switches, %i bridges",
        static_cast<int>(switches.size()),
        static_cast<int>(bridges.size()));

    for (SwitchTile& st : switches)
    {
        TraceLog(LOG_INFO,
            "Checking switch with bridge ID %i", st.bridgeID);

        if (st.bridgeID == 0) continue;

        st.bridgeIndex = -1;

        for (int i = 0; i < static_cast<int>(bridges.size()); i++)
        {
            if (bridges[i].id == st.bridgeID)
            {
                st.bridgeIndex = i;

                TraceLog(LOG_INFO,
                    "Resolved bridge ID %i to index %i",
                    st.bridgeID, i);

                break;
            }
        }

        if (st.bridgeIndex == -1)
        {
            TraceLog(LOG_WARNING,
                "Switch references missing bridge ID %i",
                st.bridgeID);
        }
    }
}

void GenerateElevators()
{
    elevators.clear();

    elevatorMask.assign(dungeonWidth * dungeonHeight, -1);

    for (int y = 0; y < dungeonHeight; y++)
    {
        for (int x = 0; x < dungeonWidth; x++)
        {
            int index = Idx(x, y);

            Color current = dungeonPixels[index];

            if (current.a == 0) continue;

            if (!EqualsRGB(current, ColorOf(Code::Elevator)))
                continue;

            Elevator elevator;

            elevator.tileX = x;
            elevator.tileY = y;

            elevator.bottomY = floorHeight;
            elevator.topY = floorHeight + elevationHeight;

            elevator.position = GetDungeonWorldPos(
                x, y, tileSize, elevator.bottomY
            );

            elevator.speed = 800.0f;
            elevator.waitTimer = 2.0f;
            elevator.ascending = true;

            // Register floor instance
            elevator.instanceIndex =
                static_cast<int>(gDungeonInstanceSources.size());

            AddFloorInstanceSource(
                elevator.position, FloorType::Normal
            );

            // Store elevator index for ground height lookups
            elevatorMask[index] =
                static_cast<int>(elevators.size());

            elevators.push_back(elevator);
        }
    }
}

void GenerateCeilings()
{
    ceilingTiles.clear();

    for (int y = 0; y < dungeonHeight; y++)
    {
        for (int x = 0; x < dungeonWidth; x++)
        {
            int idx = Idx(x, y);

            // if (ceilingMask[idx] != 0)
            //     continue;

            
            float ceilingY = floorHeight + wallHeight + 100.0f;

            Vector3 position = {
                x * tileSize,
                ceilingY,
                y * tileSize
            };

            AddCeilingInstanceSource(position);
        }
    }
}



void GenerateFloorTiles(float baseY)
{
    lavaTiles.clear();
    elevatedFloorColliders.clear();
    voidMask.assign(dungeonWidth * dungeonHeight, 0);
    lavaMask.assign(dungeonWidth * dungeonHeight, 0);
    elevatedMask.assign(dungeonWidth * dungeonHeight, 0);

    // --- PASS A: build floor/lava and voidMask/elevatedMask ---
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color pixel = GetImageColor(dungeonImg, x, y);
            Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY);

            if (pixel.a == 0) {
                voidMask[Idx(x,y)] = 255;
                continue;
            }

            if (EqualsRGB(pixel, ColorOf(Code::InvisibleVoidLight)))
            {
                voidMask[Idx(x,y)] = 255;
                continue;
            }

            if (EqualsRGB(pixel, ColorOf(Code::quadDamage)))
{               //elevated quad damage
                if (HasOrthogonalNeighborWithColor(dungeonPixels, dungeonWidth, dungeonHeight, x, y, ColorOf(Code::ElevatedFloor)))
                {
                    elevatedMask[Idx(x,y)] = 1;
                    pos.y += elevationHeight;
                }

                AddFloorInstanceSource(pos, FloorType::Normal);
                continue;
            }

            if (EqualsRGB(pixel, ColorOf(Code::quadDamage)) ||
                EqualsRGB(pixel, ColorOf(Code::Wizard)) ||
                EqualsRGB(pixel, ColorOf(Code::iceWizard)) ||
                EqualsRGB(pixel, ColorOf(Code::arcaneWizard)) ||
                EqualsRGB(pixel, ColorOf(Code::lightningWizard)))
            {
                if (HasOrthogonalNeighborWithColor(
                    dungeonPixels, dungeonWidth, dungeonHeight,
                    x, y, ColorOf(Code::ElevatedFloor)))
                {
                    elevatedMask[Idx(x,y)] = 1;
                    pos.y += elevationHeight;
                }

                AddFloorInstanceSource(pos, FloorType::Normal);
                continue;
            }

            if (EqualsRGB(pixel, ColorOf(Code::tentacle)) || EqualsRGB(pixel, ColorOf(Code::tentacleRight))){
                //skip tentacle tiles for ship level. 
                voidMask[Idx(x,y)] = 255;
                continue;
            }

            if (EqualsRGB(pixel, ColorOf(Code::kraken))){
                //skip kraken tile
                voidMask[Idx(x,y)] = 255;
                continue;
            }

            if (EqualsRGB(pixel, ColorOf(Code::ElevatedBridge)))
            {
                elevatedMask[Idx(x,y)] = 1;
                voidMask[Idx(x,y)] = 255;
                continue;
            }

            if (EqualsRGB(pixel, ColorOf(Code::BridgeTile)) ||
                EqualsRGB(pixel, ColorOf(Code::BridgeStart)) ||
                EqualsRGB(pixel, ColorOf(Code::BridgeAnchor)) ||
                EqualsRGB(pixel, ColorOf(Code::BridgeIDVoid)))
            {
                voidMask[Idx(x,y)] = 255;
                continue;
            }

            if (EqualsRGB(pixel, ColorOf(Code::Elevator)))
            {
                // Generated separately.
                continue;
            }

            if (EqualsRGB(pixel, ColorOf(Code::LavaTile))) {
                FloorTile lavaTile;
                Vector3 offset = {0, -lavaOffsetY, 0};
                lavaTile.position = pos + offset;
                lavaTile.tint = BLACK;
                lavaTile.floorType = FloorType::Lava;
                lavaTiles.push_back(lavaTile);

                lavaMask[Idx(x,y)] = 255;
                continue;
            }

            if (EqualsRGB(pixel, ColorOf(Code::ElevatedFloor)))
            {
                elevatedMask[Idx(x,y)] = 1;
                pos.y += elevationHeight * elevatedMask[Idx(x,y)];

                AddFloorInstanceSource(pos, FloorType::Normal);

                const float half = tileSize * 0.5f;
                const float thickness = 20.0f;
                const float top = floorHeight + elevationHeight;

                elevatedFloorColliders.push_back({
                    {pos.x - half, top - thickness, pos.z - half},
                    {pos.x + half, top,             pos.z + half}
                });

                continue;
            }

            if (EqualsRGB(pixel, ColorOf(Code::bug))) //omit floor tile for lightning bugs surrounded by void. 
            {
                if (x > 0 && x < dungeonWidth - 1 &&
                    y > 0 && y < dungeonHeight - 1)
                {
                    bool surroundedByVoid =
                        GetImageColor(dungeonImg, x - 1, y).a == 0 &&
                        GetImageColor(dungeonImg, x + 1, y).a == 0 &&
                        GetImageColor(dungeonImg, x, y - 1).a == 0 &&
                        GetImageColor(dungeonImg, x, y + 1).a == 0;

                    if (surroundedByVoid)
                    {
                        voidMask[Idx(x, y)] = 255;
                        continue;
                    }
                }
            }


            AddFloorInstanceSource(pos, FloorType::Normal); //push straight to instancing system, no struct needed. 
        }

    }

    // --- PASS B: build ceilingMask (start as "no ceiling over void") ---
    ceilingMask.assign(dungeonWidth * dungeonHeight, 0);

    // for (int y = 0; y < dungeonHeight; y++) {
    //     for (int x = 0; x < dungeonWidth; x++) {
    //         int idx = Idx(x,y);
    //         const bool isVoid = (voidMask[idx] != 0);
    //         // discard over void
    //         ceilingMask[idx] = IsVoidTile(voidMask, x, y) ? 255 : 0;

    //         // discard over isolated platforms
    //         if (!isVoid && IsPlatformIslandTile(x, y, voidMask))
    //             ceilingMask[idx] = 255;
                
    //     }
    // }

    GenerateCeilings();



}


static Vector3 CenterOfBounds(const BoundingBox& bb)
{
    return {
        (bb.min.x + bb.max.x) * 0.5f,
        (bb.min.y + bb.max.y) * 0.5f,
        (bb.min.z + bb.max.z) * 0.5f,
    };
}

void BindSecretWallsToRuns()
{
    for (auto& sw : secretWalls) {
        float bestDist2 = 99999.9;
        int   bestIdx   = -1;

        for (int i = 0; i < (int)wallRunColliders.size(); ++i) {
            auto& run = wallRunColliders[i];

            // Only consider runs with matching orientation
            if (fabsf(run.rotationY - sw.rotationY) > 0.1f) continue;

            Vector3 mid = CenterOfBounds(run.bounds);

            float dx = mid.x - sw.position.x;
            float dz = mid.z - sw.position.z;
            float dist2 = dx*dx + dz*dz;

            if (dist2 < bestDist2) {
                bestDist2 = dist2;
                bestIdx   = i;
            }
        }

        sw.wallRunIndex = bestIdx;
    }
}

Door* GetClosestDoor(Vector3 position){
    float minDist = std::numeric_limits<float>::max();
    Door* closestDoor = nullptr;
    for (Door& door : doors){
        float distSq = Vector3DistanceSqr(position, door.position);
        if (distSq < minDist){
            minDist = distSq;
            closestDoor = &door;
        }
    }
    return closestDoor;
}

int GetDoorIndexAtTile(int nx, int nz){
    for (int i = 0; i < (int)doors.size(); i++){
        if (doors[i].tileX == nx && doors[i].tileY == nz){
            return i;
        }
    }
    return -1;
}



void GenerateInvisibleWalls(float baseY)
{
    invisibleWalls.clear();

    for (int y = 0; y < dungeonHeight; ++y)
    {
        for (int x = 0; x < dungeonWidth; ++x)
        {
            Color c = dungeonPixels[y * dungeonWidth + x];

            if (!EqualsRGB(c, ColorOf(Code::InvisibleWall)))
                continue;

            InvisibleWall iw;
            iw.x = x;
            iw.y = y;

            // Center of the tile in world space
            iw.position = GetDungeonWorldPos(x, y, tileSize, baseY);

            // Full-tile AABB
            const float half = tileSize * 0.5f;

            iw.tileBounds.min = {
                iw.position.x - half,
                iw.position.y,
                iw.position.z - half
            };

            iw.tileBounds.max = {
                iw.position.x + half,
                iw.position.y + wallHeight * 2,   // same height as normal walls
                iw.position.z + half
            };

            iw.enabled = true;

            invisibleWalls.push_back(iw);
        }
    }
}

void GenerateWallTiles(float baseY) {
    LoadTimer timer("GenerateWalls");
    wallInstances.clear();
    wallRunColliders.clear();

    float wallThickness = 40.0f;
    float wallHeight = 400.0f;

    auto IsSolidWall = [&](Color c) {
        if (c.a == 0) return false;          // transparent → no wall
        if (!IsWallColor(c)) return false;   // not a wall color
        if (IsBarrelColor(c)) return false;  // barrels carve holes out of walls
        
        return true;
    };

    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            // If this tile is void or not a wall, don’t start any wall segments from it
            if (!IsSolidWall(current)) continue;


            // === Horizontal Pair ===
            if (x < dungeonWidth - 1) {
                Color right = dungeonPixels[y * dungeonWidth + (x + 1)];

                if (IsSolidWall(right)) {
                    Vector3 a = GetDungeonWorldPos(x,     y, tileSize, baseY);
                    Vector3 b = GetDungeonWorldPos(x + 1, y, tileSize, baseY);

                    Vector3 mid = Vector3Lerp(a, b, 0.5f);
                    mid.y = baseY;

                    WallInstance wall;

                    if (EqualsRGB(current, ColorOf(Code::woodWall))){
                        wall.type = WallType::Wood;
                        
                    }
                    if (EqualsRGB(current, ColorOf(Code::woodWallHalf))){
                        wall.type = WallType::WoodHalf;

                    }

                    if (EqualsRGB(current, ColorOf(Code::shopWall))){
                        wall.type = WallType::Shop;
                    }

                    wall.position  = mid;
                    wall.rotationY = 90.0f;
                    wall.tint      = WHITE;
                    wallInstances.push_back(wall);
                    AddWallInstanceSource(wall); //instance 

                    a.y -= 190.0f;
                    b.y -= 190.0f;

                    BoundingBox bounds = MakeWallBoundingBox(a, b, wallThickness, wallHeight);
                    wallRunColliders.push_back({ a, b, 90.0f, bounds });
                }
            }

            // === Vertical Pair ===
            if (y < dungeonHeight - 1) {
                Color down = dungeonPixels[(y + 1) * dungeonWidth + x];

                if (IsSolidWall(down)) {
                    Vector3 a = GetDungeonWorldPos(x, y,     tileSize, baseY);
                    Vector3 b = GetDungeonWorldPos(x, y + 1, tileSize, baseY);

                    Vector3 mid = Vector3Lerp(a, b, 0.5f);
                    mid.y = baseY;

                    WallInstance wall;

                    if (EqualsRGB(current, ColorOf(Code::woodWall))){
                        wall.type = WallType::Wood;
                    }
                    if (EqualsRGB(current, ColorOf(Code::woodWallHalf))){
                        wall.type = WallType::WoodHalf;

                    }

                    if (EqualsRGB(current, ColorOf(Code::shopWall))){
                        wall.type = WallType::Shop;
                    }

                    wall.position  = mid;
                    wall.rotationY = 0.0f;
                    wall.tint      = WHITE;
                    wallInstances.push_back(wall);
                    AddWallInstanceSource(wall);

                    a.y -= 190.0f;
                    b.y -= 190.0f;

                    BoundingBox bounds = MakeWallBoundingBox(a, b, wallThickness, wallHeight);
                    wallRunColliders.push_back({ a, b, 0.0f, bounds });
                }
            }
        }
    }
}


void GenerateSideColliders(Vector3 pos, float rotationY, DoorwayInstance& archway){
    // 1️⃣ Define local side offset in door-local space
    Vector3 localOffset = { 150, 0, 0 };

    // 2️⃣ Rotate local offset by (rotationY + 90°) so it's perpendicular to the door's opening
    float sideRotation = rotationY + 90.0f * DEG2RAD;
    float cosR = cosf(sideRotation);
    float sinR = sinf(sideRotation);

    Vector3 rotatedOffset = {
        localOffset.x * cosR - localOffset.z * sinR,
        0,
        localOffset.x * sinR + localOffset.z * cosR
    };

    // 3️⃣ Compute world positions for side colliders
    Vector3 leftPos = {
        pos.x - rotatedOffset.x,
        pos.y,
        pos.z - rotatedOffset.z
    };

    Vector3 rightPos = {
        pos.x + rotatedOffset.x,
        pos.y,
        pos.z + rotatedOffset.z
    };

    // 4️⃣ Dimensions for the side walls
    float sideWidth = 50.0f;
    float sideHeight = 400.0f;
    float sideDepth = 50.0f;

    // 5️⃣ Create bounding boxes
    BoundingBox leftBox = MakeDoorBoundingBox(
        leftPos,
        rotationY,
        sideWidth * 0.5f,
        sideHeight,
        sideDepth
    );

    BoundingBox rightBox = MakeDoorBoundingBox(
        rightPos,
        rotationY,
        sideWidth * 0.5f,
        sideHeight,
        sideDepth
    );

    // 6️⃣ Store them
    archway.sideColliders.push_back(leftBox);
    archway.sideColliders.push_back(rightBox);

}

void GenerateDoorways(float baseY, int currentLevelIndex) {
    doorways.clear();
    auto& levels = GetActiveLevels();

    for (int y = 1; y < dungeonHeight - 1; y++) {
        for (int x = 1; x < dungeonWidth - 1; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            bool isDoor = EqualsRGB(current, ColorOf(Code::Doorway));   // purple
            bool isExit     = EqualsRGB(current, ColorOf(Code::ExitTeal));   // teal
            bool nextLevel =  EqualsRGB(current, ColorOf(Code::NextLevelOrange)); //orange
            bool lockedDoor = EqualsRGB(current, ColorOf(Code::LockedDoorAqua)); //CYAN
            bool silverDoor = EqualsRGB(current, ColorOf(Code::SilverDoor)); //Dark Cyan
            bool skeletonDoor = EqualsRGB(current, ColorOf(Code::SkeletonDoor)); //aged ivory
            bool portal = EqualsRGB(current, ColorOf(Code::DoorPortal)); //portal
            bool window = EqualsRGB(current, ColorOf(Code::WindowedWall));
            bool monsterDoor = EqualsRGB(current, ColorOf(Code::MonsterDoor));
            bool eventLocked = EqualsRGB(current, ColorOf(Code::EventLocked)); //spring-green

            if (!isDoor && !isExit && !nextLevel && !lockedDoor && !portal && !eventLocked && !silverDoor 
                && !window && !monsterDoor && !skeletonDoor) continue;

            // Check surrounding walls to determine door orientation
            Color left = dungeonPixels[y * dungeonWidth + (x - 1)];
            Color right = dungeonPixels[y * dungeonWidth + (x + 1)];
            Color up = dungeonPixels[(y - 1) * dungeonWidth + x];
            Color down = dungeonPixels[(y + 1) * dungeonWidth + x];

            //if any neighboring pixel is wood, make the doorway wooden. 
            bool wood = (EqualsRGB(left, ColorOf(Code::woodWall)) || EqualsRGB(right, ColorOf(Code::woodWall)) ||
            EqualsRGB(up, ColorOf(Code::woodWall)) || EqualsRGB(down, ColorOf(Code::woodWall)));

            bool shop = (EqualsRGB(left, ColorOf(Code::shopWall)) ||
                        EqualsRGB(right, ColorOf(Code::shopWall)) ||
                        EqualsRGB(up, ColorOf(Code::shopWall)) ||
                        EqualsRGB(down, ColorOf(Code::shopWall)));

            bool wallLeft = IsWallColor(left);
            bool wallRight = IsWallColor(right);
            bool wallUp = IsWallColor(up);
            bool wallDown = IsWallColor(down);



            float rotationY = 0.0f;
            if (wallLeft && wallRight) {
                rotationY = 90.0f * DEG2RAD;
            } else if (wallUp && wallDown) {
                rotationY = 0.0f;
            } else {
                continue; // not a valid doorway
            }

            Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY);
            DoorwayInstance archway = { pos, rotationY, false, false, false, WHITE };
            archway.tileX = x;
            archway.tileY = y;
            if (window) archway.window = true;
            if (wood || shop) archway.wood = true;
            GenerateSideColliders(pos, rotationY, archway);


            if (portal){
                archway.isPortal = true;
                nextLevel = true; //why not portals to the same level - need another color
            }

            if (isExit) { //teal
                archway.linkedLevelIndex = previousLevelIndex; //go back outside. 
            }else if (nextLevel){ //orange
                archway.linkedLevelIndex = levels[currentLevelIndex].nextLevel; //door to next level
            }else if (lockedDoor){ //GoldKey door = default locked door
                archway.isLocked = true;
                archway.requiredKey = KeyType::Gold; 

            }else if (silverDoor){ //Dark CYAN
                archway.isLocked = true;
                archway.requiredKey = KeyType::Silver; 

            }else if (skeletonDoor) {
                archway.isLocked = true;
                archway.requiredKey = KeyType::Skeleton;

            } else if (eventLocked) {
                archway.eventLocked = true; //unlock on giant spider death ect..
                archway.requiredKey = KeyType::Event;
            }else if (monsterDoor){
                archway.isLocked = true;
                archway.monster = true;

            } else { //purple
                archway.linkedLevelIndex = -1; //regular door
            }
        
            doorways.push_back(archway);
        }
    }

    GenerateDoorsFromArchways();
}

void UpdateBoxes(float deltaTime){
    for (Box& box : boxes)
    {
        box.UpdateGravity(deltaTime);
    }
}

void UpdateMonsterDoors(float deltaTime){
    //update monster door timer
    for (Door& door : doors){

        if (door.isOpen) continue;

        if (door.monsterTriggered){
            door.monsterTimer -= deltaTime;

            if (door.monsterTimer <= 0.0f){
                door.isOpen = true;
                door.isLocked = false;
                door.monsterTimer = 0.0f;
            }
        }


    }
}


void GenerateDoorsFromArchways() {
    doors.clear();
    auto& levels = GetActiveLevels();

    float halfWidth = 200.0f;   // Half of the 400-unit wide doorway
    float height = 365.0f;
    float depth = 20.0f;        // Thickness into the doorway (forward axis)

    for (DoorwayInstance& dw : doorways) {
        if (dw.isOpen) continue; // skip if this archway should remain open
        if (dw.window){
            //rotate the bounding box by 90
            BoundingBox bb = MakeDoorBoundingBox(dw.position, dw.rotationY + DEG2RAD * 90.0f, halfWidth, height, depth);
            WindowCollider wc = {dw.position, dw.rotationY, bb};
            windowColliders.push_back(wc);
            Door door{}; //dummy door to give side colliders to windows 
            door.sideColliders = dw.sideColliders;
            door.isOpen = false; //side colliders are only active if the door is open. 
            doors.push_back(door);
            
            continue; 
        }
        // Match position/rotation of archway
        Door door{};
        door.position = dw.position;
        door.rotationY = dw.rotationY + DEG2RAD * 90.0f; //offset why? 
        door.isOpen = false;
        door.isPortal = dw.isPortal;
        door.eventLocked = dw.eventLocked;
        door.isLocked = dw.isLocked;
        door.requiredKey = dw.requiredKey;
        door.window = dw.window;
        door.doorTexture = R.GetTexture("doorTexture");
        door.scale = {300, 365, 1}; //stretch it taller
        door.tileX = dw.tileX;
        door.tileY = dw.tileY;
        door.sideColliders = dw.sideColliders; //side colliders for when door is open


        door.collider = MakeDoorBoundingBox(door.position, door.rotationY, halfWidth, height, depth); //covers the whole archway

        if (dw.linkedLevelIndex == previousLevelIndex) {
            door.doorType = DoorType::ExitToPrevious;
        } else if (dw.linkedLevelIndex == levels[levelIndex].nextLevel) {
            door.doorType = DoorType::GoToNext;
            
        }else if (dw.monster){
            door.doorType = DoorType::Monster;
        } else {
            door.doorType = DoorType::Normal;
}

        door.linkedLevelIndex = dw.linkedLevelIndex; //get the level index from the archway

        doors.push_back(door);

    }
}

static constexpr float WALL_MODEL_H        = 320.0f;   // your mesh height
static constexpr float EDGE_LEN            = 200.0f;   // tile size
static constexpr float SKIRT_VIS_THICKNESS = 50.0f;    // used for mesh placement/scaling
static constexpr float SKIRT_COLL_THICKNESS = 1.0f;   // thinner collider
static constexpr float PUSH_OUT_FACTOR     = 0.5f;     // out of pit

BoundingBox MakeAABBFromSkirt(const WallInstance& s, int dir)
{
    // sizes
    const float halfLen    = EDGE_LEN * 0.5f;
    const float halfCollTh = SKIRT_COLL_THICKNESS * 0.5f;
    const float halfY      = (s.scale.y * WALL_MODEL_H) * 0.6f;

    // center (push fully into pit so it never straddles the rim)
    Vector3 outward = (dir==0)? Vector3{-1,0,0}
                    : (dir==1)? Vector3{+1,0,0}
                    : (dir==2)? Vector3{ 0,0,-1}
                               : Vector3{ 0,0,+1};

    // still use the *visual* thickness to decide how far into the pit it sits
    Vector3 c = Vector3Add(s.position, Vector3Scale(outward, SKIRT_VIS_THICKNESS * PUSH_OUT_FACTOR));

    // decide which axis is the long edge from s.rotationY
    float r = fmodf(fabsf(s.rotationY), 180.0f);
    bool longAlongX = (r < 45.0f || r > 135.0f);   // 0°/180° → along X, 90° → along Z

    BoundingBox bb;
    bb.min.y = c.y - halfY;
    bb.max.y = c.y + halfY;

    // flipped this to make it work.
    if (!longAlongX) {               // length on X, thickness on Z
        bb.min.x = c.x - halfLen;    bb.max.x = c.x + halfLen;
        bb.min.z = c.z - halfCollTh; bb.max.z = c.z + halfCollTh;
    } else {                         // length on Z, thickness on X
        bb.min.x = c.x - halfCollTh; bb.max.x = c.x + halfCollTh;
        bb.min.z = c.z - halfLen;    bb.max.z = c.z + halfLen;
    }

    return bb;
}



// Make one vertical liner on edge between (x,y) and its neighbor in DIR
// dir: 0=+X (east), 1=-X (west), 2=+Z (south), 3=-Z (north)
void AddLavaSkirtEdge(int x, int y, int dir, float baseY) {
    // endpoints on the floor plane at the edge between two tiles
    Vector3 a, b;

    switch (dir) {
        case 0: // east edge: (x,y) -> (x+1,y)
            a = GetDungeonWorldPos(x,     y, tileSize, baseY); a.x +=  tileSize*0.5f; a.z -= tileSize*0.5f;
            b = GetDungeonWorldPos(x + 1, y, tileSize, baseY); b.x -=  tileSize*0.5f; b.z += tileSize*0.5f;

            break;
        case 1: // west edge: (x-1,y) -> (x,y)
            a = GetDungeonWorldPos(x - 1, y, tileSize, baseY); a.x +=  tileSize*0.5f; a.z += tileSize*0.5f;
            b = GetDungeonWorldPos(x,     y, tileSize, baseY); b.x -=  tileSize*0.5f; b.z -= tileSize*0.5f;
            break;
        case 2: // south edge: (x,y) -> (x,y+1)
            a = GetDungeonWorldPos(x, y,     tileSize, baseY); a.x += tileSize*0.5f; a.z +=  tileSize*0.5f;
            b = GetDungeonWorldPos(x, y + 1, tileSize, baseY); b.x -= tileSize*0.5f; b.z -=  tileSize*0.5f;
            break;
        default: // north edge: (x,y-1) -> (x,y)
            a = GetDungeonWorldPos(x, y - 1, tileSize, baseY); a.x -= tileSize*0.5f; a.z +=  tileSize*0.5f;
            b = GetDungeonWorldPos(x, y,     tileSize, baseY); b.x += tileSize*0.5f; b.z -=  tileSize*0.5f;
            break;
    }

    const float topY   = baseY + 20.0f;
    const float lavaY  = baseY - 420;
    //const float bTop   = baseY - 50;
    const float height = (topY - lavaY);
    const float WALL_MODEL_HEIGHT = 400.0f; // visual height of your wall model

    //const float t = 50.0f;
    if (height <= 0.0f) return;

    // Instance positioned at mid of the segment, centered vertically
    Vector3 mid = Vector3Lerp(a, b, 0.5f);
    mid.y = lavaY + 0.5f * height;

    float rotY = (dir < 2) ? 0.0f : 90.0f;  // x-edges face 90°, z-edges face 0°
    //float rotY = (dir > 2) ? 0.0f : 90.0f; //flip
    WallInstance skirt{};
    
    skirt.rotationY = rotY;
    skirt.tint      = WHITE;
    skirt.scale     = {1.0f, height / WALL_MODEL_HEIGHT, 1.0f}; 

    // --- how much to overlap/shift ---
    const float lipOut    = tileSize * 0.125f;   // push skirt outward toward the floor side (0..100+)
    const float extraThick = tileSize * 0.25f;  // add thickness so it eats the shelf from both sides

    // --- figure outward normal based on the edge dir (lava -> neighbor) ---
    Vector3 outward = {0,0,0};
    switch (dir) {
        case 0: outward = { -1, 0, 0 }; break; // east edge
        case 1: outward = { +1, 0, 0 }; break; // west edge
        case 2: outward = {  0, 0,-1 }; break; // south edge
        default:outward = {  0, 0,+1 }; break; // north edge
    }

    // 1) PUSH the skirt toward the floor side so it sits under the wall base/ledge
    mid = Vector3Add(mid, Vector3Scale(outward, lipOut));

    // 2) THICKEN the skirt so it actually overlaps the shelf (symmetrically)
    const float WALL_MODEL_THICKNESS = 50.0f; // <-- the source mesh’s native thickness in its local "thickness" axis (measure once)
    float thicknessScale = (WALL_MODEL_THICKNESS + extraThick) / WALL_MODEL_THICKNESS;

    // rotY is already set above. If dir < 2, the edge runs along Z, so thickness axis is X; else thickness axis is Z.
    if (dir < 2) {
        // along Z, so expand X
        skirt.scale = { thicknessScale, height / WALL_MODEL_HEIGHT, 1.0f };
    } else {
        // along X, so expand Z
        skirt.scale = { 1.0f, height / WALL_MODEL_HEIGHT, thicknessScale };
    }

    skirt.position  = mid;

    //wallInstances.push_back(skirt);
    AddWallInstanceSource(skirt);
    BoundingBox bb = MakeAABBFromSkirt(skirt, dir);

    // Store it (rotY not needed for AABB)
    wallRunColliders.push_back({ /*start*/skirt.position, /*end*/skirt.position, 0.0f, bb }); //add colliders to skirts. 
    
}

bool IsShipWall(int x, int y)
{
    if (!InBounds(x, y, dungeonWidth, dungeonHeight)) return false;
    return shipWallMask[Idx(x, y)] != 0;
}

void AddShipSkirtEdge(int x, int y, int dir, float baseY)
{
    Vector3 a, b;

    switch (dir)
    {
        case 0: // solid ship tile is to the east of this void tile
            a = GetDungeonWorldPos(x,     y, tileSize, baseY);
            a.x += tileSize * 0.5f;
            a.z -= tileSize * 0.5f;

            b = GetDungeonWorldPos(x + 1, y, tileSize, baseY);
            b.x -= tileSize * 0.5f;
            b.z += tileSize * 0.5f;
            break;

        case 1: // solid ship tile is to the west
            a = GetDungeonWorldPos(x - 1, y, tileSize, baseY);
            a.x += tileSize * 0.5f;
            a.z += tileSize * 0.5f;

            b = GetDungeonWorldPos(x,     y, tileSize, baseY);
            b.x -= tileSize * 0.5f;
            b.z -= tileSize * 0.5f;
            break;

        case 2: // solid ship tile is to the south
            a = GetDungeonWorldPos(x, y,     tileSize, baseY);
            a.x += tileSize * 0.5f;
            a.z += tileSize * 0.5f;

            b = GetDungeonWorldPos(x, y + 1, tileSize, baseY);
            b.x -= tileSize * 0.5f;
            b.z -= tileSize * 0.5f;
            break;

        default: // solid ship tile is to the north
            a = GetDungeonWorldPos(x, y - 1, tileSize, baseY);
            a.x -= tileSize * 0.5f;
            a.z += tileSize * 0.5f;

            b = GetDungeonWorldPos(x, y,     tileSize, baseY);
            b.x += tileSize * 0.5f;
            b.z -= tileSize * 0.5f;
            break;
    }

    const float topY = baseY + 20.0f;
    const float waterY = baseY - 260.0f;
    const float height = topY - waterY;
    const float WALL_MODEL_HEIGHT = 400.0f;

    if (height <= 0.0f) return;

    Vector3 mid = Vector3Lerp(a, b, 0.5f);
    mid.y = waterY + 0.5f * height;

    float rotY = (dir < 2) ? 0.0f : 90.0f;

    WallInstance skirt{};
    skirt.rotationY = rotY;
    skirt.tint = WHITE;

    const float lipTowardShip = tileSize * 0.10f;
    const float extraThick = tileSize * 0.20f;
    const float WALL_MODEL_THICKNESS = 50.0f;

    // direction from void toward ship
    Vector3 towardShip = {0, 0, 0};
    switch (dir)
    {
        case 0: towardShip = { +1, 0,  0 }; break; // ship is east
        case 1: towardShip = { -1, 0,  0 }; break; // ship is west
        case 2: towardShip = {  0, 0, +1 }; break; // ship is south
        default:towardShip = {  0, 0, -1 }; break; // ship is north
    }

    mid = Vector3Add(mid, Vector3Scale(towardShip, lipTowardShip));

    float thicknessScale = (WALL_MODEL_THICKNESS + extraThick) / WALL_MODEL_THICKNESS;

    if (dir < 2)
    {
        // edge runs along Z, so thickness is X
        skirt.scale = { thicknessScale, height / WALL_MODEL_HEIGHT, 1.0f };
    }
    else
    {
        // edge runs along X, so thickness is Z
        skirt.scale = { 1.0f, height / WALL_MODEL_HEIGHT, thicknessScale };
    }

    skirt.position = mid;
    skirt.type = WallType::Wood;
    //wallInstances.push_back(skirt);
    AddWallInstanceSource(skirt);

    //No collision with skirts. 
    // BoundingBox bb = MakeAABBFromSkirt(skirt, dir);
    // wallRunColliders.push_back({ skirt.position, skirt.position, 0.0f, bb });
}

void GenerateShipSkirtsFromVoidMask(float baseY)
{
    for (int y = 0; y < dungeonHeight; ++y)
    {
        for (int x = 0; x < dungeonWidth; ++x)
        {
            if (!IsVoid(x, y)) continue; // only build outward from void/water tiles

            // East: void tile has solid ship tile to the right
            if (InBounds(x + 1, y, dungeonWidth, dungeonHeight) && !IsVoid(x + 1, y))
                AddShipSkirtEdge(x, y, 0, baseY);

            // West: void tile has solid ship tile to the left
            if (InBounds(x - 1, y, dungeonWidth, dungeonHeight) && !IsVoid(x - 1, y))
                AddShipSkirtEdge(x, y, 1, baseY);

            // South: void tile has solid ship tile below
            if (InBounds(x, y + 1, dungeonWidth, dungeonHeight) && !IsVoid(x, y + 1))
                AddShipSkirtEdge(x, y, 2, baseY);

            // North: void tile has solid ship tile above
            if (InBounds(x, y - 1, dungeonWidth, dungeonHeight) && !IsVoid(x, y - 1))
                AddShipSkirtEdge(x, y, 3, baseY);
        }
    }
}



// --- main pass: walk mask edges and place skirts ---
// lavaMask[y*w + x] == 1 means lava there (you already fill this)
void GenerateLavaSkirtsFromMask(float baseY) {
    for (int y = 0; y < dungeonHeight; ++y) {
        for (int x = 0; x < dungeonWidth; ++x) {
            if (lavaMask[Idx(x,y)] == 0) continue; // only build from lava cells outward

            // For each of 4 neighbors: if neighbor is NOT lava (i.e., floor/solid), add an edge skirt.
            // This guarantees we create one skirt per boundary edge (no duplicates).
            // East
            if (InBounds(x+1, y, dungeonWidth, dungeonHeight) && lavaMask[Idx(x+1,y)] == 0)
                AddLavaSkirtEdge(x, y, 0, baseY);
            // West
            if (InBounds(x-1, y, dungeonWidth, dungeonHeight) && lavaMask[Idx(x-1,y)] == 0)
                AddLavaSkirtEdge(x, y, 1, baseY);
            // South
            if (InBounds(x, y+1, dungeonWidth, dungeonHeight) && lavaMask[Idx(x,y+1)] == 0)
                AddLavaSkirtEdge(x, y, 2, baseY);
            // North
            if (InBounds(x, y-1, dungeonWidth, dungeonHeight) && lavaMask[Idx(x,y-1)] == 0)
                AddLavaSkirtEdge(x, y, 3, baseY);
        }
    }
}


bool IsDoorOpenAt(int x, int y) {
    for (const Door& door : doors) {
        if (door.tileX == x && door.tileY == y) {
            return door.isOpen;
        }
    }
    return true; // If no door is found, assume it's open (or not a real door)
}





void GenerateSpiderWebs(float baseY)
{
    
    spiderWebs.clear();

    for (int y = 1; y < dungeonHeight - 1; y++) {
        for (int x = 1; x < dungeonWidth - 1; x++) {

            Color current = dungeonPixels[y * dungeonWidth + x];
            bool isWeb = (EqualsRGB(current, ColorOf(Code::SpiderWebLightGray)));  // light gray

            if (!isWeb) continue;

            // Check surrounding walls to determine orientation
            Color left = dungeonPixels[y * dungeonWidth + (x - 1)];
            Color right = dungeonPixels[y * dungeonWidth + (x + 1)];
            Color up = dungeonPixels[(y - 1) * dungeonWidth + x];
            Color down = dungeonPixels[(y + 1) * dungeonWidth + x];

            bool wallLeft  = (left.r == 0 && left.g == 0 && left.b == 0);
            bool wallRight = (right.r == 0 && right.g == 0 && right.b == 0);
            bool wallUp    = (up.r == 0 && up.g == 0 && up.b == 0);
            bool wallDown  = (down.r == 0 && down.g == 0 && down.b == 0);

            float rotationY = 0.0f;
            if (wallLeft && wallRight) {
                rotationY = 0;
            } 
            else if (wallUp && wallDown) {
                rotationY = 90.0f;
            } 
            else {
                continue;  // not valid web position
            }

            // World position (treat as center of the web)
            Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY);

            // Center it vertically where you want the web midline to be.
            // Example: raise it a bit off the floor but keep it centered.
            pos.y += 200.0f; // tweak to taste

            // Oriented bounding box approximated by an axis-aligned box using half-extents
            const float width      = 150.0f;
            const float thickness  = 40.0f;
            const float height     = 200.0f;

            const float hw = width * 0.5f;
            const float ht = thickness * 0.5f;
            const float hh = height * 0.5f;

            // rotationY: 0 -> facing Z, 90deg -> facing X (your existing logic is fine)
            BoundingBox box;
            if (rotationY == 0.0f) {
                // plane spans X (wide) and Y (tall), thin in Z
                box.min = { pos.x - hw, pos.y - hh, pos.z - ht };
                box.max = { pos.x + hw, pos.y + hh, pos.z + ht };
            } else {
                // plane spans Z (wide) and Y (tall), thin in X
                box.min = { pos.x - ht, pos.y - hh, pos.z - hw };
                box.max = { pos.x + ht, pos.y + hh, pos.z + hw };
            }   

            float darkness = CalculateDarknessFactor(pos, dungeonLights);
            Color webTint = TintFromDarkness(darkness);
            SpiderWebInstance web;
            web.position = pos;
            web.tint = webTint;
            web.bounds = box;
            web.destroyed = false;
            web.rotationY = rotationY;

            spiderWebs.push_back(web);

        }
    }
}



void GenerateLaunchers(float baseY) {
    launchers.clear();
    //fireball launchers are a 3 pixel line. A launcher pixel (vermilion) a direction pixel (yellowish) and a timing pixel (one of 3 medium oranges)
    //The launcher pixel is in the middle, the direction pixel faces the direction the launcher fires, the timing pixel is always opposit the direction.
    //create the launcher and determine the timing and the direction. 

    // Offsets for 4-neighbor (cardinal) directions: left, right, up, down
    const int dx[4] = { -1, 1, 0, 0 };
    const int dy[4] = {  0, 0,-1, 1 };

    for (int y = 0; y < dungeonHeight; ++y) {
        for (int x = 0; x < dungeonWidth; ++x) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            // Vermilion trap pixel
            //if (!(current.r == 255 && current.g == 66 && current.b == 52)) continue; //if not vermillion try again. 

            TrapType trapType;
    
            if (EqualsRGB(current, ColorOf(Code::LauncherTrapVermillion))) {
                trapType = TrapType::fireball;
            }//(173, 216, 230)
            else if (EqualsRGB(current, ColorOf(Code::IceLauncher))) {
                trapType = TrapType::iceball;
            }
            else {
                continue;
            }
            
            float fireIntervalSec = 3.0f; // default interval
            Vector3 fireDir = {0, 0, 1}; // default forward

            // Find the yellow direction pixel among the 4 neighbors
            for (int i = 0; i < 4; ++i) {
                int nx = x + dx[i], ny = y + dy[i];
                if (nx < 0 || nx >= dungeonWidth || ny < 0 || ny >= dungeonHeight) continue;

                Color neighbor = dungeonPixels[ny * dungeonWidth + nx];
                if (!IsDirPixel(neighbor)) continue;

                // Compute direction in world space directly
                Vector3 trapWorld = GetDungeonWorldPos(x,  y,  tileSize, baseY);
                Vector3 dirWorld  = GetDungeonWorldPos(nx, ny, tileSize, baseY);
                fireDir = Vector3Normalize({
                    dirWorld.x - trapWorld.x,
                    0.0f,  // ignore vertical difference
                    dirWorld.z - trapWorld.z
                });

                // Timing pixel is on the *opposite* side: (x - dx[i], y - dy[i])
                int tx = x - dx[i], ty = y - dy[i];
                if (tx >= 0 && tx < dungeonWidth && ty >= 0 && ty < dungeonHeight) {
                    Color timing = dungeonPixels[ty * dungeonWidth + tx];
                    if (IsTimingPixel(timing)) {
                        fireIntervalSec = TimingFromPixel(timing);
                    }
                }


                break;
            }

            // Build trap
            Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY);

            float halfSize = 100.0f;
            BoundingBox box;
            box.min = { pos.x - halfSize, pos.y,          pos.z - halfSize };
            box.max = { pos.x + halfSize, pos.y + 100.0f, pos.z + halfSize };

            launchers.push_back({ trapType, pos, fireDir, fireIntervalSec, 0.0f, box });
        }
    }
}

void GenerateShipProps(float baseY) {
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];  
            if (EqualsRGB(current, ColorOf(Code::shipMast))){
                ShipMast mast;
                mast.position = GetDungeonWorldPos(x, y, tileSize, baseY);
                masts.push_back(mast);

            }
        }
    }
}

void GenerateSpawners(float baseY){
    int spawnerCount = 0;
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];  
            if (EqualsRGB(current, ColorOf(Code::spawner))){

                Spawner spawner;
                spawner.position = GetDungeonWorldPos(x, y, tileSize, baseY);
                spawner.type = (spawnerCount % 2 == 0) ? SpawnerType::Pirate : SpawnerType::Skeleton;
                SpawnManager::spawners.push_back(spawner);

                spawnerCount++;
            }
        }
    }

}

Vector2 GetDungeonCornerOffset(int tileX, int tileY, float inset)
{
    auto GetPixelSafe = [&](int x, int y) -> Color
    {
        if (x < 0 || y < 0 || x >= dungeonWidth || y >= dungeonHeight)
            return Color{ 0, 0, 0, 0 };

        return dungeonPixels[y * dungeonWidth + x];
    };

    auto IsSolidWall = [&](Color c)
    {
        if (c.a == 0) return false;
        if (!IsWallColor(c)) return false;
        if (IsBarrelColor(c)) return false;

        return true;
    };

    bool north = IsSolidWall(GetPixelSafe(tileX,     tileY - 1));
    bool south = IsSolidWall(GetPixelSafe(tileX,     tileY + 1));
    bool west  = IsSolidWall(GetPixelSafe(tileX - 1, tileY));
    bool east  = IsSolidWall(GetPixelSafe(tileX + 1, tileY));

    bool nw = IsSolidWall(GetPixelSafe(tileX - 1, tileY - 1));
    bool ne = IsSolidWall(GetPixelSafe(tileX + 1, tileY - 1));
    bool sw = IsSolidWall(GetPixelSafe(tileX - 1, tileY + 1));
    bool se = IsSolidWall(GetPixelSafe(tileX + 1, tileY + 1));

    // These signs match your existing corner-prop placement.
    if (north && west && nw)
        return Vector2{ inset, inset };

    if (north && east && ne)
        return Vector2{ -inset, inset };

    if (south && west && sw)
        return Vector2{ inset, -inset };

    if (south && east && se)
        return Vector2{ -inset, -inset };

    // Not in a corner.
    return Vector2{ 0.0f, 0.0f };
}



void GenerateBarrels(float baseY) {
    barrelInstances.clear();

    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            if (EqualsRGB(current, ColorOf(Code::Barrel))) { // Blue = Barrel
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY);

                Vector2 cornerOffset = GetDungeonCornerOffset(x, y, 100.0f); //push toward corner half a tile.
                pos.x += cornerOffset.x;
                pos.z += cornerOffset.y;

                // Define bounding box as 100x100x100 cube centered on pos, tileSize is 200 so half tile size centered. 
                float halfSize = 50.0f;
                BoundingBox box;
                box.min = {
                    pos.x - halfSize,
                    pos.y,
                    pos.z - halfSize
                };
                box.max = {
                    pos.x + halfSize,
                    pos.y + 200.0f,
                    pos.z + halfSize
                };

                // Decide what the barrel will drop.
                int roll = GetRandomValue(0, 99);

                bool willContainPotion = false;
                bool willContainMana = false;
                bool willContainGold = false;

                // Barrels only drop one thing at a time.
                if (roll < 25) {
                    willContainPotion = true;     // 0-24  → 25%
                } else if (roll < 32) {
                    willContainMana = true;       // 25-31 → 7%
                } else if (roll < 90) {
                    willContainGold = true;       // 32-89 → 58%
                }
                // 90-99 → 10% chance barrel contains nothing
                
                barrelInstances.push_back({
                    pos,
                    WHITE,
                    box,
                    false,
                    willContainPotion,
                    willContainGold,
                    willContainMana,
                    
                });
                
            }
        }
    }
}

ChestTreasure GetChestTreasure(int levelIndex, int chestIndex)
{
    (void)levelIndex;
    (void)chestIndex;

    // Future special treasure assignments go here.

    return ChestTreasure::Gold;
}

void DropChestTreasure(const ChestInstance& chest)
{
    Vector3 pos = {
        chest.position.x,
        chest.position.y + 100.0f,
        chest.position.z
    };

    switch (chest.treasure)
    {

        case ChestTreasure::Gold:
        {
            DropGold(pos, 16, 2);
            break;
        }

        case ChestTreasure::GoldKey:
        {
            collectables.emplace_back(
                CollectableType::GoldKey,
                pos,
                R.GetTexture("keyTexture"),
                100
            );
            break;
        }

        case ChestTreasure::Harpoon:
        {
            JournalData::Progress::DiscoverJournalEntry(JournalData::JournalEntryID::FoundHarpoon);
            hasHarpoon = true;
            journalUI.Toggle(); //bring up the journal automatically. 
            break;
        }

        case ChestTreasure::DoubleShot:
        {
            JournalData::Progress::DiscoverJournalEntry(JournalData::JournalEntryID::DoubleShot);
            hasDoubleShot = true;
            journalUI.Toggle();
            break;
        }

        case ChestTreasure::HealthPotion:
        {
            collectables.emplace_back(
                CollectableType::HealthPotion,
                pos,
                R.GetTexture("healthPotion"),
                100
            );
            break;
        }
        case ChestTreasure::IceMagic:
        {
            JournalData::Progress::DiscoverJournalEntry(JournalData::JournalEntryID::FoundIce);
            hasIce = true;
            journalUI.Toggle(); 
            break;         
        }

        case ChestTreasure::MagicMissile:
        {
            JournalData::Progress::DiscoverJournalEntry(JournalData::JournalEntryID::FoundMissile);
            hasMissile = true;
            journalUI.Toggle();  
            break;        
        }

        // Remaining cases...
    }
}



void GenerateChests(float baseY) {
    chestInstances.clear();
    int chestID = 0;
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            if (EqualsRGB(current, ColorOf(Code::ChestSkyBlue))) { // SkyBlue = chest
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY);

                // Define bounding box as 100x100x100 cube centered on pos
                float halfSize = 10.0f;
                BoundingBox box;
                box.min = {
                    pos.x - halfSize,
                    pos.y,
                    pos.z - halfSize
                };
                box.max = {
                    pos.x + halfSize,
                    pos.y + 100.0f,
                    pos.z + halfSize
                };

                float rotation = 0.0f;
                if (levelIndex == 7)
                {
                    rotation = 90.0f;
                }

                const int currentChestID = chestID++;
                std::string key = "chestModel#" + std::to_string(currentChestID);

                // load a _separate_ model for this chest
                // (this reads the same GLB but gives you independent skeleton data)
                R.LoadModel(key, "assets/Models/chest.glb");
                Model& model = R.GetModel(key);

                int animCount = 0;
                ModelAnimation *anims = LoadModelAnimations("assets/Models/chest.glb", &animCount);

                ChestInstance chest = {
                    model,
                    anims,
                    animCount,
                    pos,
                    WHITE,
                    box,
                    false, // open
                    false, // animPlaying
                    0.0f,  // animFrame
                    true,  // canDrop
                    GetChestTreasure(levelIndex, currentChestID),
                    rotation
                };

                chestInstances.push_back(chest);
                
            }
        }
    }
}

void GenerateHarpoon(float baseY){
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            if (EqualsRGB(current, ColorOf(Code::Harpoon))) { // gun metal
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY + 50); // raised slightly off floor
                Collectable p = {CollectableType::Harpoon, pos, R.GetTexture("harpoon"), 80};
                collectables.push_back(p);
            }
        }
    }

}

static BoundingBox MakeBoxCentered(Vector3 p, Vector3 half)
{
    BoundingBox b;
    b.min = (Vector3){ p.x - half.x, p.y - half.y, p.z - half.z };
    b.max = (Vector3){ p.x + half.x, p.y + half.y, p.z + half.z };
    return b;
}

void GenerateGrapplePoints(float baseY)
{
    grapplePoints.clear();

    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {

            Color current = dungeonPixels[y * dungeonWidth + x];

            if (EqualsRGB(current, ColorOf(Code::GrapplePoint))) { // steel blue

                Vector3 half = { 30.0f, 30.0f, 30.0f }; // tweak this (width/height/depth)
                Vector3 pos = GetDungeonWorldPos(
                    x,
                    y,
                    tileSize,
                    baseY + 50.0f   // anchor height offset
                );

                GrapplePoint gp;
                gp.position     = pos;
                gp.box          = MakeBoxCentered(pos, half);
                gp.tex          = R.GetTexture("grapplePoint");
                gp.snapRadius   = 120.0f;
                gp.maxRange     = 4000.0f; 
                gp.stopDistance = 100.0f;
                gp.pullSpeed    = 6000.0f;
                gp.enabled      = true;
                gp.scale        = 50.0f;
                grapplePoints.push_back(gp);
            }
        }
    }
}



void GeneratePotions(float baseY) {
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            if (EqualsRGB(current, ColorOf(Code::HealthPotPink))) { // pink for potions
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY + 50); // raised slightly off floor
                Collectable p = {CollectableType::HealthPotion, pos, R.GetTexture("healthPotTexture"), 40};
                collectables.push_back(p);
            }

            if (EqualsRGB(current, ColorOf(Code::ManaPotion))) { // dark blue for mana potions
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY + 50); // raised slightly off floor
                Collectable p = {CollectableType::ManaPotion, pos, R.GetTexture("manaPotion"), 40};
                collectables.push_back(p);
            }

        }
    }
}

void GenerateKeys(float baseY) {
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];
            float keyY = baseY + 100.0f;
            if (EqualsRGB(current, ColorOf(Code::KeyGold))) { // Gold for keys
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, keyY); // raised slightly off floor
                Collectable key = {CollectableType::GoldKey, pos, R.GetTexture("keyTexture"), 100.0f};
                key.baseY = keyY;
                collectables.push_back(key);
            }

            if (EqualsRGB(current, ColorOf(Code::SilverKey))) { // Cool Silver for silver keys
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, keyY); // raised slightly off floor
                Collectable key = {CollectableType::SilverKey, pos, R.GetTexture("silverKey"), 100.0f};
                key.baseY = keyY;
                collectables.push_back(key);
            }

            if (EqualsRGB(current, ColorOf(Code::SkeletonKey))) { // aged ivory for bone key
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, keyY); // raised slightly off floor
                Collectable key = {CollectableType::SkeletonKey, pos, R.GetTexture("skeletonKey"), 100.0f};
                key.baseY = keyY;
                collectables.push_back(key);
            }           
        }
    }
}


void GenerateBatsFromImage(float baseY) {
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

 
            if (EqualsRGB(current, ColorOf(Code::Bat)) || EqualsRGB(current, ColorOf(Code::bloatBat))) {
                Vector3 spawnPos = GetDungeonWorldPos(x, y, tileSize, baseY);

                Character bat(
                    spawnPos,
                    R.GetTexture("batSheet"), 
                    200, 200,         // frame width, height
                    1,                // max frames
                    0.5f, 0.4f,       // speed, scale 
                    0,                // initial animation frame
                    CharacterType::Bat
                );

                ConfigureElite(
                    bat,
                    75,                // normal health
                    300,                // elite health
                    0.4, // normal scale
                    1.2f,               // elite scale
                    levelIndex > 7      // elites allowed
                );

                bat.id = gEnemyCounter++;
                bat.bobPhase = Rand01() * 2.0f * PI; //random starting offset
                if (EqualsRGB(current, ColorOf(Code::bloatBat))){
                    bat.bloatBat = true; //exploding bats (110, 0, 110)
                }

                enemies.push_back(bat);
                enemyPtrs.push_back(&enemies.back()); 
            }
        }
    }

}


void GenerateSpiderFromImage(float baseY) {
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            // Look for pure red pixels (255, 0, 0) → Skeleton spawn
            if (EqualsRGB(current, ColorOf(Code::SpiderDarkGray))) {
                Vector3 spawnPos = GetDungeonWorldPos(x, y, tileSize, baseY);

                Character spider(
                    spawnPos,
                    R.GetTexture("spiderSheet"), 
                    200, 200,         // frame width, height
                    1,                // max frames
                    0.5f, 0.5f,       // scale, speed
                    0,                // initial animation frame
                    CharacterType::Spider
                );

                ConfigureElite(
                    spider,
                    100,                // normal health
                    300,                // elite health
                    spider.baseScale, // normal scale
                    1.0f,               // elite scale
                    levelIndex > 7      // elites allowed
                );

                spider.id = gEnemyCounter++;
                enemies.push_back(spider);
                enemyPtrs.push_back(&enemies.back());
                
            }
        }
    }

}

void SpawnSpiderFromEgg(Vector3 spawnPos){
    Character spider(
        spawnPos,
        R.GetTexture("spiderSheet"), 
        200, 200,         // frame width, height
        1,                // max frames
        0.5f, 0.5f,       // scale, speed
        0,                // initial animation frame
        CharacterType::Spider
    );
    spider.maxHealth = 100;
    spider.currentHealth = 100; //2 sword attacks
    
    enemies.push_back(spider);
    enemyPtrs.push_back(&enemies.back()); 

}

void GenerateSpiderEggFromImage(float baseY) {
    for (int y = 0; y < dungeonHeight; ++y) {
        for (int x = 0; x < dungeonWidth; ++x) {

            Color c = dungeonPixels[y * dungeonWidth + x];

            bool isEgg = (c.r == 128 && c.g == 255 && c.b == 0); // Slime Green

            if (isEgg) {
                Vector3 worldPos = GetDungeonWorldPos(x, y, tileSize, baseY-24);
                Texture2D& eggTex = R.GetTexture("spiderEggSheet");

                // These numbers depend on how you lay out the sprite sheet
                int frameW       = 256;
                int frameH       = 256;
                int framesPerRow = 3;
                float scale      = 0.25f;

                SpiderEgg& egg = SpawnSpiderEgg(worldPos, eggTex, frameW, frameH, framesPerRow, scale);

                // Optional tuning per-egg:

                egg.maxHealth    = 100.0f;
                egg.health       = egg.maxHealth;

            }
        }
    }

}

void GenerateGhostsFromImage(float baseY) {
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            if (current.a == 0) continue;
            
            if (EqualsRGB(current, ColorOf(Code::GhostVeryLightGray))) { //very light gray = ghost. 
                Vector3 spawnPos = GetDungeonWorldPos(x, y, tileSize, baseY);

                Character ghost(
                    spawnPos,
                    R.GetTexture("ghostSheet"), 
                    200, 200,         // frame width, height
                    1,                // max frames
                    0.8f, 0.5f,       // scale, speed
                    0,                // initial animation frame
                    CharacterType::Ghost
                );
                ghost.maxHealth = 200;
                ghost.currentHealth = 200; 

                enemies.push_back(ghost);
                enemyPtrs.push_back(&enemies.back()); 

            }
        }
    }


}

void GenerateGiantSpiderFromImage(float baseY) {

    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            // Look for pure red pixels (255, 0, 0) → Giant Spider
            if (EqualsRGB(current, ColorOf(Code::GiantSpider))) {
                Vector3 spawnPos = GetDungeonWorldPos(x, y, tileSize, baseY);

                Character giantSpider(
                    spawnPos,
                    R.GetTexture("GiantSpiderSheet"), 
                    512, 512,         // frame width, height //any bigger he would clip walls on 1x1 hallways
                    5,                // max frames
                    1.0f, 0.5f,       // speed, scale //scalling to anything other than 0.5 makes the animation not line up for mysterious reasons. 
                    0,                // initial animation frame
                    CharacterType::GiantSpider
                );
                giantSpider.maxHealth = 2000; //3k was to much, try 2k
                giantSpider.currentHealth = giantSpider.maxHealth; 
                giantSpider.id = gEnemyCounter++;
                giantSpider.RefreshAnimation();
                enemies.push_back(giantSpider);
                enemyPtrs.push_back(&enemies.back()); 
            }
        }
    }


}

void UpdateDungeonEvents(){
    static bool startCutScene = true;
    if (CurrentLevelIs("Dungeon7")){ //spider cutscene. 
        if (doors[5].isOpen && startCutScene ){
            startCutScene = false;
            //Cutscenes::StartSpiderScene();  //improve or discard. 

        }
    }
}


void ConfigureHermitForLevel(NPC& hermit, bool isDungeonLevel)
{

    if (CurrentLevelIs("Ship"))
    {
        gHermitIntroDone = false;
        gHermitFollowing = false;

        hermit.canFollow = false;
        hermit.isInteractable = true;
        hermit.dialogId = "hermit_4";

        return;
    }

    if (CurrentLevelIs("Dungeon3"))
    {
        gHermitIntroDone = hasHarpoon;
        gHermitFollowing = false;

        hermit.canFollow = false;
        hermit.isInteractable = true;
        hermit.dialogId = hasHarpoon ? "hermit_wait" : "hermit_harpoon";

        return;
    }

    if (isDungeonLevel)
    {
        // In dungeons: no intro dialog, just follow immediately
        gHermitIntroDone = true;

        hermit.canFollow = true;
        gHermitFollowing = true;

        hermit.hermitBrain = HermitBrain::Follow;   // optional: force immediate
        hermit.followState = HermitFollowState::Move;

        // don't allow interacting / dialog in dungeon (for now)
        hermit.isInteractable = true;
        hermit.dialogId.clear();

        // reset nav so follow reacts immediately
        hermit.navHasPath = false;
        hermit.navPathIndex = -1;
        hermit.navPath.clear();
        hermit.navRepathTimer = hermit.navRepathCooldown;
    }
    else
    {
        // Overworld: if intro already done, don't talk again
        if (gHermitIntroDone)
        {
            hermit.isInteractable = false;   // or leave interactable if you want other lines later
            // hermit.dialogId = "";         // optional
        }
        else
        {
            hermit.isInteractable = true;    // allow first meeting dialog
        }
    }
}

void GenerateShopKeeper(){
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            if (EqualsRGB(current, ColorOf(Code::ShopKeeper))){
                Vector3 spawnPos = GetDungeonWorldPos(x, y, tileSize, 225.0f);

                NPC shopKeeper;
                shopKeeper.type = NPCType::ShopKeeper;
                shopKeeper.position = spawnPos;
                shopKeeper.dialogId = "shopkeeper_1";
                shopKeeper.tint = WHITE;
                shopKeeper.rotationY = 180.0f;

                shopKeeper.Init(
                    R.GetTexture("shopKeeperSheet"),
                    400,
                    400,
                    0.5,
                    180.0f
                );

                gNPCs.push_back(shopKeeper);
            }


        }
    }
}


void GenerateHermitFromImage(float baseY) {
    (void)baseY;

    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            if (EqualsRGB(current, ColorOf(Code::Hermit))) {
                Vector3 spawnPos = GetDungeonWorldPos(x, y, tileSize, 250.0f);
                NPC hermit;
                hermit.type = NPCType::Hermit;
                hermit.position = spawnPos;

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
                //hermit.dialogId = unlockEntrances ? "hermit_2" : "hermit_intro"; 

                //Make a switch. func determine hermitDialog.

                hermit.tint = { 220, 220, 220, 255 }; //darker when not interacting.
                hermit.isInteractable = true;
                //hermit.position.y = dungeonEnemyHeight;//hermit.GetFeetPosY() + (hermit.frameHeight/2) * hermit.scale;
                ConfigureHermitForLevel(hermit, isDungeon);
                gNPCs.push_back(hermit);                   

            }
        }
    }
}

void GenerateZombiesFromImage(float baseY) {
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            if (EqualsRGB(current, ColorOf(Code::Zombie))) {
                Vector3 spawnPos = GetDungeonWorldPos(x, y, tileSize, baseY);
                
                Character zombie(
                    spawnPos,
                    R.GetTexture("zombieSheet"), 
                    200, 200,         // frame width, height
                    1,                // max frames
                    0.4f, 0.7f,       // speed, scale
                    0,                // initial animation frame
                    CharacterType::Zombie
                );

                ConfigureElite(
                    zombie,
                    100,                // normal health
                    400,                // elite health
                    zombie.baseScale, // normal scale
                    1.2f,               // elite scale
                    levelIndex > 7      // elites allowed
                );

                zombie.id = gEnemyCounter++;
                
                enemies.push_back(zombie);
                enemyPtrs.push_back(&enemies.back()); 
            
            }
        }

    }
    ShopPortals::OnDungeon3ZombiesSpawned(); //zombies spawned. 

    TraceLog(LOG_INFO, "D3: Zombie generation finished, enemyPtrs size=%zu",
         enemyPtrs.size());

}

void GenerateBugs(){
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];
            float bugHeight = 230.0f;
            if (EqualsRGB(current, ColorOf(Code::bug))) {
                Vector3 spawnPos = GetDungeonWorldPos(x, y, tileSize, bugHeight);

                Character Bug(
                    spawnPos,
                    R.GetTexture("waspSheet"), 
                    256, 256,         // frame width, height
                    1,                // max frames
                    2.0f, 0.125f,       // speed, scale
                    0,                // initial animation frame
                    CharacterType::Bug
                );

                Bug.id = gEnemyCounter++;

                Bug.bugWeavePhase = GetRandomValue(0, 359) * DEG2RAD;
                Bug.bugHoverY = Bug.position.y;
                Bug.bugBobPhase = GetRandomValue(0, 359) * DEG2RAD;

                Bug.maxHealth = 50;
                Bug.currentHealth = Bug.maxHealth;

                enemies.push_back(Bug);
                enemyPtrs.push_back(&enemies.back()); 

            }
        }
    }
}

void GenerateSkeletonsFromImage(float baseY) {
    
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            // Look for pure red pixels (255, 0, 0) → Skeleton spawn
            if (EqualsRGB(current, ColorOf(Code::Skeleton))) {

                Vector3 spawnPos = GetDungeonWorldPos(x, y, tileSize, baseY);
                
                Character skeleton(
                    spawnPos,
                    R.GetTexture("skeletonSheet"), 
                    200, 200,         // frame width, height
                    1,                // max frames
                    0.8f, 0.5f,       // speed, scale
                    0,                // initial animation frame
                    CharacterType::Skeleton
                );

                ConfigureElite(
                    skeleton,
                    200,                // normal health
                    500,                // elite health
                    skeleton.baseScale, // normal scale
                    1.2f,               // elite scale
                    levelIndex > 7      // elites allowed
                );

                skeleton.id = gEnemyCounter++;
                
                enemies.push_back(skeleton);
                enemyPtrs.push_back(&enemies.back()); 
            }
        }
    }
}

void GeneratePiratesFromImage(float baseY) {


    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            // Look for magenta pixels (255, 0, 255) → Pirate spawn
            if (EqualsRGB(current, ColorOf(Code::PirateMagenta))) {
                Vector3 spawnPos = GetDungeonWorldPos(x, y, tileSize, baseY);

                Character pirate(
                    spawnPos,
                    R.GetTexture("pirateSheet"), 
                    200, 200,         // frame width, height 
                    1,                // max frames, set when setting animations
                    0.5f, 0.5f,       // scale, speed
                    0,                // initial animation frame
                    CharacterType::Pirate
                );

                ConfigureElite(
                    pirate,
                    400,                // normal health
                    800,                // elite health
                    pirate.baseScale, // normal scale
                    1.0f,               // elite scale
                    levelIndex > 7      // elites allowed
                );
    
                pirate.id = gEnemyCounter++;
                enemies.push_back(pirate);
                enemyPtrs.push_back(&enemies.back()); 

            }

            if (EqualsRGB(current, ColorOf(Code::captain))){
                Vector3 spawnPos = GetDungeonWorldPos(x, y, tileSize, baseY);

                Character captain(
                    spawnPos,
                    R.GetTexture("pirateSheet"), 
                    200, 200,         // frame width, height 
                    1,                // max frames, set when setting animations
                    0.5f, 1.0f,       // scale, speed
                    0,                // initial animation frame
                    CharacterType::Captain
                );

                captain.maxHealth = 1000.0f;
                captain.currentHealth = 1000.0f;

                captain.id = gEnemyCounter++;
                enemies.push_back(captain);
                enemyPtrs.push_back(&enemies.back()); // is this neseccary when we update the Ptrs every frame?


            }
        }
    }

}

void GenerateWizardsFromImage(float baseY) {

    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];
            bool iceWizard = EqualsRGB(current, ColorOf(Code::iceWizard));
            bool arcaneWizard = EqualsRGB(current, ColorOf(Code::arcaneWizard));
            bool lightningWizard = EqualsRGB(current, ColorOf(Code::lightningWizard));
            
            // Look for magenta pixels (148, 0, 211) → wizard spawn
            if (EqualsRGB(current, ColorOf(Code::Wizard)) || iceWizard || arcaneWizard || lightningWizard) {
                Vector3 spawnPos = GetDungeonWorldPos(x, y, tileSize, baseY);
                spawnPos.y += elevationHeight * elevatedMask[Idx(x,y)]; //elevated wizards


                std::string sheet; //iceWizard ? "IceWizardSheet" : "wizardSheet";

                if (iceWizard){
                    sheet = "IceWizardSheet";
                }else if (arcaneWizard){
                    sheet = "arcaneWizardSheet";
                }else if (lightningWizard){
                    sheet = "IceWizardSheet";

                }else{
                    sheet = "wizardSheet";
                }

                Character wizard(
                    spawnPos,
                    R.GetTexture(sheet), 
                    400, 400,         // frame width, height 
                    1,                // max frames, set when setting animations
                    0.25f, 0.35f,       // speed, scale 
                    0,                // initial animation frame
                    CharacterType::Wizard
                );

                ConfigureElite(
                    wizard,
                    400,                // normal health
                    1000,                // elite health
                    wizard.baseScale, // normal scale
                    0.75f,               // elite scale
                    levelIndex > 7      // elites allowed
                );

                if (iceWizard) wizard.iceWizard = true;
                if (arcaneWizard) wizard.arcaneWizard = true;
                if (lightningWizard) wizard.lightningWizard = true;

                wizard.id = gEnemyCounter++;
                enemies.push_back(wizard);
                enemyPtrs.push_back(&enemies.back()); 

            }
        }
    }

}

void GenerateCannonBallsFromImage(float baseY){
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];
            if (EqualsRGB(current, ColorOf(Code::cannonBalls))){
                CannonballPile pile;
                Vector3 pilePos = GetDungeonWorldPos(x, y, tileSize, baseY);
                pile.Init(pilePos);
                cannonballPiles.push_back(pile);
            }
        }
    }
}

void GenerateCannonFromImage(float baseY){
    int cannonCount = 0;
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];
            if (EqualsRGB(current, ColorOf(Code::cannon))){
                //spawn cannon
                
                Vector3 cannonPos = GetDungeonWorldPos(x, y, tileSize, baseY);
                Cannon cannon;

                float yaw = 0.0f;
                if (cannonCount == 0)
                    yaw = 180.0f;
                else
                    yaw = 0.0f;

                cannon.Init(cannonPos, yaw);
                cannons.push_back(cannon);
                cannonCount++;

               
            }
        }
    }

}

void GenerateKrakenFromImage(float baseY)
{
    int spawnCount = 0;

    for (int y = 0; y < dungeonHeight; y++)
    {
        for (int x = 0; x < dungeonWidth; x++)
        {
            Color current = dungeonPixels[y * dungeonWidth + x];

            if (!EqualsRGB(current, ColorOf(Code::kraken)))
                continue;

            Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY);

            if (spawnCount == 0)
            {
                gKraken.Init(pos, 0.0f, 150.0f);
            }
            else if (spawnCount == 1)
            {
                gKraken.repPos = pos;
            }

            spawnCount++;
        }
    }
}

void GenerateTencalesFromImage(float baseY){
    (void)baseY;
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];
            if (EqualsRGB(current, ColorOf(Code::tentacle))){
                SpawnTentacle(GetDungeonWorldPos(x, y, tileSize, -200.0f), false);
            }

            if (EqualsRGB(current, ColorOf(Code::tentacleRight))){
                SpawnTentacle(GetDungeonWorldPos(x, y, tileSize, -200.0f), true);
                
            }
        }
    }


}

void GenerateInvisibleLightSources(float baseY){
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];
            if (current.a == 0) continue;

            if (EqualsRGB(current, ColorOf(Code::InvisibleLight)) ||
                EqualsRGB(current, ColorOf(Code::InvisibleVoidLight)))
            {
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY);
                LightSource L = MakeStaticTorch(pos);

                dungeonLights.push_back(L);
            }
            
            // Check for FireBrick red
            if (EqualsRGB(current,ColorOf(Code::LavaGlow))){
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY);
                LightSource L = MakeStaticTorch(pos);
                L.colorTint = Vector3 {1, 0, 0}; // 0..1
                L.edgeColor = Vector3 {1, 0, 0};
                L.coreColor = Vector3 {1, 0, 0};
                dungeonLights.push_back(L);
            }

            if (EqualsRGB(current,ColorOf(Code::BlueLight))){
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY);
                LightSource L = MakeStaticTorch(pos);
                //L.colorTint = Vector3 {0, 0.5, 1}; // 0..1
                L.edgeColor = Vector3 {0, 0, 1};
                L.coreColor = Vector3 {0, 0, 1};
                dungeonLights.push_back(L);
            }

            if (EqualsRGB(current,ColorOf(Code::GreenLight))){
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY);
                LightSource L = MakeStaticTorch(pos);
                L.colorTint = Vector3 {0, 1, 0}; // 0..1
                L.edgeColor = Vector3 {0, 1, 0};
                L.coreColor = Vector3 {0, 1, 0};
                dungeonLights.push_back(L);
            }

            if (EqualsRGB(current,ColorOf(Code::YellowLight))){
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY);
                LightSource L = MakeStaticTorch(pos);
                L.colorTint = Vector3 {1, 1, 0}; // 0..1
                L.edgeColor = Vector3 {1, 1, 0};
                L.coreColor = Vector3 {1, 1, 0};
                dungeonLights.push_back(L);
            }

        }
    } 
}

void GeneratePortalLights(float baseY) {
    //portals
   (void)baseY;
    for (Portal& p : portals){
        LightSource L = MakeStaticTorch(p.position);
        L.colorTint = ColorToV3(p.tint);
        L.edgeColor = ColorToV3(p.tint); //portal lights could have a gradiant. 
        L.coreColor = ColorToV3(p.tint);
        L.range = 800.0f; //less range for portal lights
        L.intensity = 0.35;
        dungeonLights.push_back(L);
    }
}

void GenerateLightSources(float baseY) {
    dungeonLights.clear();
    //light pedestals. 
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];
            if (current.a == 0) continue;
            
            // Check for yellow (pure R + G, no B)
            if (EqualsRGB(current, ColorOf(Code::Light))) {
                Vector3 pos = GetDungeonWorldPos(x, y, tileSize, baseY);
                Vector3 lightOffset = {0.0f, 200.0f, 0.0f};
                LightSource L = MakeStaticTorch(pos + lightOffset);
                dungeonLights.push_back(L);

                // Create a 100x100x100 bounding box centered on pos
                BoundingBox box;
                box.min = Vector3Subtract(pos, Vector3{50.0f, 0.0f, 50.0f});
                box.max = Vector3Add(pos, Vector3{50.0f, 200.0f, 50.0f});

                pillars.push_back({ pos, 1.0f, box });
                Vector3 fireTint = Vector3{1.0f, 1.0f, 1.0f};
                if (lightConfig.coreColor == Vector3{ 1.0f, 0.55f, 0.25f }){
                    //regular fires, leave white
                    
                }else{
                    fireTint = L.coreColor;
                }
                Fire newFire;
                newFire.tint = fireTint;
                newFire.fireFrame = GetRandomValue(0, 59);
                fires.push_back(newFire);
            }

        }
    }
    //Invisible light sources
    GenerateInvisibleLightSources(baseY);
    GeneratePortalLights(baseY);

}

void GenerateBoxesFromImage(float baseY) {
    //moveable boxes. 
    for (int y = 0; y < dungeonHeight; y++) {
        for (int x = 0; x < dungeonWidth; x++) {
            Color current = dungeonPixels[y * dungeonWidth + x];

            if (EqualsRGB(current, ColorOf(Code::Box))) {
                Vector3 spawnPos = GetDungeonWorldPos(x, y, tileSize, baseY);
                Box box = {BoxType::WoodenCrate, spawnPos};
                box.startPosition = spawnPos; //remember starting position
                boxes.push_back(box);
            }

        }

    }
}

void GenerateEnemiesFromImage(float dungeonEnemyHeight){
    GenerateSkeletonsFromImage(dungeonEnemyHeight); //165
    GenerateZombiesFromImage(dungeonEnemyHeight);
    GeneratePiratesFromImage(dungeonEnemyHeight);
    GenerateBugs();
    GenerateWizardsFromImage(dungeonEnemyHeight);

    GenerateSpiderFromImage(dungeonEnemyHeight);
    GenerateBatsFromImage(dungeonEnemyHeight);
    GenerateGhostsFromImage(dungeonEnemyHeight);
    GenerateGiantSpiderFromImage(dungeonEnemyHeight);
    GenerateSpiderEggFromImage(dungeonEnemyHeight);

}

void GenerateShipLevel(){
    GenerateTencalesFromImage(0.0f);
    GenerateKrakenFromImage(0.0f);
    GenerateCannonFromImage(180.0f);
    GenerateCannonBallsFromImage(115.0f);
    GenerateSpawners(dungeonEnemyHeight);
    GenerateShipSkirtsFromVoidMask(floorHeight-75);
    GenerateShipProps(floorHeight);

    
}




// Returns true if world point is inside the dungeon bounds.
// world → image grid (with your X/Z flips baked in)
inline bool WorldToGrid(const Vector3& worldPos,
                        GridCoord& out,
                        float tileSize,
                        int dungeonWidth, int dungeonHeight,
                        Vector3 dungeonOrigin = {0,0,0})
{
    // Convert world to local dungeon space
    float localX = worldPos.x - dungeonOrigin.x;
    float localZ = worldPos.z - dungeonOrigin.z;

    // Quick reject (tiny epsilon protects boundary float jitter)
    const float eps = 1e-5f;
    if (localX < -eps || localZ < -eps) return false;

    int gx = (int)floorf(localX / tileSize);  // world-grid (unflipped)
    int gy = (int)floorf(localZ / tileSize);

    if (gx < 0 || gy < 0 || gx >= dungeonWidth || gy >= dungeonHeight) return false;

    // Convert to image-space indices (your Generate uses flippedX/Y)
    out.x = dungeonWidth  - 1 - gx;
    out.y = dungeonHeight - 1 - gy;
    return true;
}


Vector3 GetDungeonWorldPos(int x, int y, float tileSize, float baseY) {
    //returns world position, centered on tile. 
    int flippedY = dungeonHeight - 1 - y;
    int flippedX = dungeonWidth - 1 - x;
    //flip x and y to match world coords. 
    return Vector3{
        flippedX * tileSize + tileSize / 2.0f, //center of the tile
        baseY,
        flippedY * tileSize + tileSize / 2.0f
    };
}

int GetDungeonImageX(float worldX, float tileSize, int dungeonWidth) {
    return dungeonWidth - 1 - (int)(worldX / tileSize);
}

int GetDungeonImageY(float worldZ, float tileSize, int dungeonHeight) {
    return dungeonHeight - 1 - (int)(worldZ / tileSize);
}

static inline bool IsMaskSet(const std::vector<uint8_t>& mask, int x, int y)
{
    if (x < 0 || y < 0 || x >= dungeonWidth || y >= dungeonHeight) return false;
    return mask[y * dungeonWidth + x] != 0;
}

void UpdateDungeonTileFlags(Player& player, float dt)
{
    GridCoord g;
    player.overLava = false;
    player.overVoid = false;

    if (!WorldToGrid(player.position, g, tileSize, dungeonWidth, dungeonHeight))
        return;

    player.overLava = IsMaskSet(lavaMask, g.x, g.y);

    player.overVoid = IsMaskSet(voidMask, g.x, g.y);


    if (lavaMask[g.y * dungeonWidth + g.x]) {
        //player.overLava = true;
        lavaTimer += dt;
        if (lavaTimer > tickDamage && player.grounded && player.position.y < floorHeight){ // only damage if on floor. //floor is lower over lava // a bit fucky
            player.TakeDamage(10);

            lavaTimer = 0.0;

        }
        
        // sfx/vfx here: maybe a fire decal, and a sizzle. 
    }
}


void ApplyEnemyLavaDPS()
{
    GridCoord g;

    for (Character* enemy : enemyPtrs)
    {
        if (!enemy) continue;

        // Flying enemies are unaffected by lava and void
        if (enemy->type == CharacterType::Bat ||
            enemy->type == CharacterType::Bug)
            continue;

        if (!WorldToGrid(enemy->position, g, tileSize,
                         dungeonWidth, dungeonHeight))
            continue;

        if (IsLava(g.x, g.y))
        {
            enemy->overLava = true;
        }

        if (IsVoid(g.x, g.y))
        {
            enemy->overVoid = true;
        }
    }
}

void UpdateLauncherTraps(float dt)
{
    const float SPEED = 900.0f;
    const float LIFE  = 10.0f;
    const float AHEAD = 1500.0f;

    for (LauncherTrap& L : launchers)
    {
        
        if (!gKraken.isDead && CurrentLevelIs("Ship")){ //dont fire boss launcher until kraken is dead. 
            return;
        }
        // Visual timers should update no matter what.
        if (L.recoilTimer > 0.0f)
        {
            L.recoilTimer -= dt;
            if (L.recoilTimer < 0.0f)
                L.recoilTimer = 0.0f;
        }

        // Gameplay cooldown
        L.cooldown -= dt;
        if (L.cooldown > 0.0f)
            continue;

        float muzzleOffset = CurrentLevelIs("Ship") ? 125.0f : 100.0f;

        Vector3 origin = {
            L.position.x,
            L.position.y + muzzleOffset,
            L.position.z
        };

        Vector3 target = Vector3Add(origin, Vector3Scale(L.direction, AHEAD));

        if (L.type == TrapType::fireball)
        {
            if (CurrentLevelIs("Ship"))
            {
                L.recoilTimer = L.recoilDuration;

                FireCannon(origin, target, 3500.0f, 5.0f, true);

                L.cooldown = std::max(0.01f, L.fireIntervalSec);
            }
            else
            {
                FireFireball(origin, target, SPEED, LIFE, true, true, false);

                L.cooldown = std::max(0.01f, L.fireIntervalSec);
            }
        }
        else if (L.type == TrapType::iceball)
        {
            FireIceball(origin, target, SPEED, LIFE, true, true);

            L.cooldown = std::max(0.01f, L.fireIntervalSec);
        }
    }
}


void DrawFlatWeb(Texture2D texture, Vector3 position, float width, float height, float rotationY, Color tint)
{
    // Compute 4 corners of the quad in local space
    Vector3 p1 = {-width/2, -height/2, 0};
    Vector3 p2 = { width/2, -height/2, 0};
    Vector3 p3 = { width/2,  height/2, 0};
    Vector3 p4 = {-width/2,  height/2, 0};

    // Apply Y-axis rotation
    Matrix rot = MatrixRotateY(rotationY * DEG2RAD);
    //Matrix rot = MatrixRotateY(rotationY);
    p1 = Vector3Transform(p1, rot);
    p2 = Vector3Transform(p2, rot);
    p3 = Vector3Transform(p3, rot);
    p4 = Vector3Transform(p4, rot);

    // Translate to world position
    p1 = Vector3Add(p1, position);
    p2 = Vector3Add(p2, position);
    p3 = Vector3Add(p3, position);
    p4 = Vector3Add(p4, position);

    // Draw the textured quad
    rlSetTexture(texture.id);

    rlBegin(RL_QUADS);
        rlColor4ub(tint.r, tint.g, tint.b, tint.a);

        rlTexCoord2f(0, 1); rlVertex3f(p1.x, p1.y, p1.z);
        rlTexCoord2f(1, 1); rlVertex3f(p2.x, p2.y, p2.z);
        rlTexCoord2f(1, 0); rlVertex3f(p3.x, p3.y, p3.z);
        rlTexCoord2f(0, 0); rlVertex3f(p4.x, p4.y, p4.z);

    rlEnd();

    rlSetTexture(0);
}


void DrawLaunchers()
{
    for (const LauncherTrap& launcher : launchers)
    {
        float offsetY = CurrentLevelIs("Ship") ? 75.0f : 20.0f;

        Vector3 offsetPos = {
            launcher.position.x,
            launcher.position.y + offsetY,
            launcher.position.z
        };

        if (CurrentLevelIs("Ship"))
        {
            float yawDeg = DirectionToYawDeg(launcher.direction) + 90.0f;

            Vector3 drawPos = offsetPos;

            if (launcher.recoilTimer > 0.0f)
            {
                float t = launcher.recoilTimer / launcher.recoilDuration;

                // Optional: makes recoil return smoother
                t = t * t;

                float recoilAmount = 30.0f * t;

                // Move cannon backward, opposite of firing direction
                Vector3 recoilOffset = Vector3Scale(launcher.direction, -recoilAmount);
                drawPos = Vector3Add(drawPos, recoilOffset);
            }

            DrawModelEx(
                R.GetModel("cannon"),
                drawPos,
                Vector3{0, 1, 0},
                yawDeg,
                Vector3{25, 25, 25},
                GRAY
            );
        }
        else
        {
            DrawModelEx(
                R.GetModel("stonePillar"),
                offsetPos,
                Vector3{0, 1, 0},
                0.0f,
                Vector3{100, 100, 100},
                WHITE
            );
        }
    }
}


void DrawDungeonBarrels() {
    for (const BarrelInstance& barrel : barrelInstances) {
        Vector3 offsetPos = {barrel.position.x, barrel.position.y + 20, barrel.position.z}; //move the barrel up a bit
        Model modelToDraw = barrel.destroyed ? R.GetModel("brokeBarrel") : R.GetModel("barrelModel");
        DrawModelEx(modelToDraw, offsetPos, Vector3{0, 1, 0}, 0.0f, Vector3{350.0f, 350.0f, 350.0f}, barrel.tint); //scaled half size
        
    }
}

void DrawBoxes(){
    for (const Box& box : boxes){
        Vector3 offsetPos = {box.position.x, box.position.y + 20, box.position.z}; 
        if (box.type == BoxType::CannonBall){
            DrawModelEx(R.GetModel("cannonBall"), offsetPos, Vector3{0,1,0}, 0.0f, Vector3{25, 25, 25}, DARKGRAY);
        }else{
            DrawModelEx(R.GetModel("box"), offsetPos, Vector3{0, 1, 0}, 0.0f, Vector3{40.0f, 40.0f, 40.0f}, WHITE); //scaled half size
        }


    }
}

void DrawDungeonChests()
{
    for (ChestInstance& chest : chestInstances)
    {
        UpdateModelAnimation(
            chest.model,
            chest.animations[0],
            static_cast<int>(chest.animFrame)
        );

        Vector3 offsetPos = {
            chest.position.x,
            chest.position.y + 20.0f,
            chest.position.z
        };

        if (chest.animFrame > 0.0f)
        {
            if (chest.rotation == 90.0f)
            {
                offsetPos.x += 45.0f; // Try -= if it moves the wrong way.
            }
            else
            {
                offsetPos.z -= 45.0f;
            }
        }

        DrawModelEx(
            chest.model,
            offsetPos,
            Vector3{0.0f, 1.0f, 0.0f},
            chest.rotation,
            Vector3{60.0f, 60.0f, 60.0f},
            chest.tint
        );
    }
}



void DebugDrawGrappleBox(){
    for (GrapplePoint& gp : grapplePoints){
        DrawBoundingBox(gp.box, GREEN);
    }
}

void DrawSwitches(){

    for (const SwitchTile& s : switches){
        Vector3 planePos = {s.position.x, s.position.y + 22.0f, s.position.z};
        Vector3 raisedPos = {s.position.x, s.position.y + 20.0f, s.position.z};
        Vector3 pressedPos = {s.position.x, s.position.y + 15.0f, s.position.z};
        Vector3 triggerdPos = s.triggered ? pressedPos : raisedPos;
        switch (s.kind)
        {
        case SwitchKind::FloorPlate:
        {

            DrawPlane(planePos, Vector2{200.0f, 200.0f}, BLACK);
            DrawModelEx(R.GetModel("floorTileGray"), triggerdPos, Vector3{0, 0, 0}, 0.0f, Vector3{350, 350, 350}, RED);
            break;
        }


        case SwitchKind::FireballTarget:
        {
            DrawCube(s.position, 100, 200, 100, RED);
            break;
            
        }

        case SwitchKind::InvisibleTrigger:
        {
            break;
        }

        case SwitchKind::CrystalSwitch:
        {
            DrawModelEx(
                R.GetModel("crystalSwitch"),
                s.position,
                Vector3{0, 1, 0},
                0.0f,
                Vector3{350, 350, 350}, // Scale
                WHITE
            );

            //DrawBoundingBox(s.box, GREEN);

            break;
        }

        default:
        
            break;
        }



    }
}


void DrawDungeonGeometry(Camera& camera, float maxDrawDist){
    const Vector3 baseScale   = {700, 700, 700};

    ViewConeParams vp = MakeViewConeParams(
        camera,
        55.0f,  //narrower cone for dungeons because we can get away with it.     
        maxDrawDist,
        400.0f    
    );


        //instanced floors
    BuildVisibleDungeonInstanceTransforms(camera, GameSettings::maxDrawDist);
    DrawDungeonInstancedFloors();
    DrawDungeonInstancedWalls();
    if (drawCeiling && isDungeon)
    {
        DrawDungeonInstancedCeilings();
    }

    //Doorways
    for (const DoorwayInstance& d : doorways) { 
        //if (!IsInViewCone(vp, d.position)) continue;  //dont cull doorways because of dungeon entrances outside are doorways
        

        if (d.window){
            Vector3 dPos = {d.position.x, d.position.y, d.position.z};
            DrawModelEx(R.GetModel("windowWay"), dPos, {0, 1, 0}, d.rotationY * RAD2DEG, {500, 620, 500}, d.tint);
        }else if (d.wood){

            if (CurrentLevelIs("Shop")){
                Vector3 dPos = {d.position.x, d.position.y + 100, d.position.z};
                DrawModelEx(R.GetModel("shopDoorWay"), dPos, {0, 1, 0}, d.rotationY * RAD2DEG, {490, 595, 476}, d.tint);
            }else{
                Vector3 dPos = {d.position.x, d.position.y + 100, d.position.z};
                DrawModelEx(R.GetModel("woodDoorWay"), dPos, {0, 1, 0}, d.rotationY * RAD2DEG, {490, 595, 476}, d.tint);
            }


        } else{
            Vector3 dPos = {d.position.x, d.position.y + 100, d.position.z};
            DrawModelEx(R.GetModel("doorWayGray"), dPos, {0, 1, 0}, d.rotationY * RAD2DEG, {490, 595, 476}, d.tint);
      
        }

        
    }

    //Lava floor
    for (const FloorTile& lavaTile : lavaTiles){
        if (!IsInViewCone(vp, lavaTile.position) && !debugInfo) continue;

        DrawModelEx(R.GetModel("lavaTile"), lavaTile.position, {0, 1, 0}, 0.0f, baseScale, lavaTile.tint);

    }

    //Ceilings

    // if (drawCeiling)
    //     DrawCeilings();
    //rlEnableBackfaceCulling();
    // float scale = dungeonWidth * tileSize;
    // if (drawCeiling && isDungeon){
    //     DrawModelEx(R.GetModel("ceilingPlane"), Vector3 {scale/2, ceilingHeight, scale/2}, {0,1,0}, 0.0f, Vector3{scale, scale, scale}, WHITE); 
    // }
    
    //Ship
    for (const ShipMast mast : masts) {
        DrawModelEx(R.GetModel("shipMast"), mast.position, Vector3{0, 1, 0}, 90.0f, Vector3{100, 100, 100}, LIGHTGRAY);
    }

    //Switches
    DrawSwitches();

}


void DrawFlatDoor(Texture2D tex,
                  Vector3 hingeBL,     // bottom-left hinge corner
                  float width,
                  float height,
                  float rotYClosed,    // closed yaw (radians)
                  bool isOpen,
                  Color tint)
{
    float w = width;
    float h = height;

    Vector3 up = { 0, 1, 0 };

    // Use CLOSED forward to decide swing direction
    Vector3 forwardClosed = Vector3RotateByAxisAngle({0, 0, 1}, up, rotYClosed);

    bool isVertical = fabsf(forwardClosed.x) > fabsf(forwardClosed.z);

    // Pick which way each family swings
    float openSign = isVertical ? 1.0f : -1.0f;

    float openAngle = isOpen ? (openSign * PI * 0.5f) : 0.0f; // ±90° or 0
    float rotY      = rotYClosed + openAngle;


    // Final basis from FINAL yaw
    Vector3 forward = Vector3RotateByAxisAngle({0, 0, 1}, up, rotY);
    Vector3 right   = Vector3CrossProduct(up, forward);


    // Optional: small fudge so open door looks less "slid"
    Vector3 openOffset = {0, 0, 0};

    if (isOpen)
    {
        const float base = 75.0f;

        float kRight   = 0.0f;
        float kForward = 0.0f;

        // Decide facing based on CLOSED forward
        if (forwardClosed.z > 0.5f) {
            // Facing +Z
            kRight   =  base;
            kForward = -base;
        }
        else if (forwardClosed.z < -0.5f) {
            // Facing -Z
            kRight   = -base;
            kForward = -base;
        }
        else if (forwardClosed.x > 0.5f) {
            // Facing +X  (vertical door #1)
            kRight   = -base;
            kForward =  base;   // <-- try +base here
        }
        else if (forwardClosed.x < -0.5f) {
            // Facing -X  (vertical door #2)
            kRight   =  base;
            kForward =  base;   // <-- and +base here
        }

        openOffset = Vector3Add(
            Vector3Scale(right,   kRight),
            Vector3Scale(forward, kForward)
        );
    }

    // Build quad from hinge corner + openOffset
    Vector3 bottomLeft  = Vector3Add(hingeBL, openOffset);
    Vector3 bottomRight = Vector3Add(bottomLeft, Vector3Scale(right, w));
    Vector3 topLeft     = Vector3Add(bottomLeft, (Vector3){0, h, 0});
    Vector3 topRight    = Vector3Add(bottomRight,(Vector3){0, h, 0});


    BeginBlendMode(BLEND_ALPHA);
    if (!isDungeon) BeginShaderMode(R.GetShader("treeShader"));

    rlEnableDepthTest();
    rlDisableDepthMask();

    rlSetTexture(tex.id);
    rlBegin(RL_QUADS);
        rlColor4ub(tint.r, tint.g, tint.b, tint.a);

        rlTexCoord2f(0, 1); rlVertex3f(bottomLeft.x,  bottomLeft.y,  bottomLeft.z);
        rlTexCoord2f(1, 1); rlVertex3f(bottomRight.x, bottomRight.y, bottomRight.z);
        rlTexCoord2f(1, 0); rlVertex3f(topRight.x,    topRight.y,    topRight.z);
        rlTexCoord2f(0, 0); rlVertex3f(topLeft.x,     topLeft.y,     topLeft.z);
    rlEnd();

    rlSetTexture(0);
    rlColor4ub(255, 255, 255, 255);
    rlEnableDepthMask();

    EndBlendMode();
    if (!isDungeon) EndShaderMode();
}




void DrawDungeonPillars() {
    //Pillars means Pedestal fire light sources. Light sources are generated separatly and spawn at pillar positions. 
    for (size_t i = 0; i < pillars.size(); ++i) {
        const PillarInstance& pillar = pillars[i];
        
        if (CurrentLevelIs("Shop")){
            Vector3 offset = {0.0f, 25.0f, 0.0f};
            DrawModelEx(R.GetModel("candelabra"), pillar.position + offset, Vector3{0, 1, 0}, pillar.rotation, Vector3{100, 100, 100}, LIGHTGRAY);
        }else{
            // Draw the pedestal model
            DrawModelEx(R.GetModel("lampModel"), pillar.position, Vector3{0, 1, 0}, pillar.rotation, Vector3{350, 350, 350}, LIGHTGRAY);
        }
    }
}

void HandleDungeonTints() {

    UpdateChestTints(player.position);
    UpdateDoorTints(player.position);
}


void UpdateChestTints(Vector3 playerPos) {
    const float maxLightDistance = 4000.0f;
    const float minBrightness = 0.2f;

    Vector3 warmchestColor = {0.9f, 0.7f, 0.6f}; // slightly muted warm tone

    for (ChestInstance& chest : chestInstances) {
        float dist = Vector3Distance(playerPos, chest.position);
        float brightness = Clamp(1.0f - (dist / maxLightDistance), minBrightness, 1.0f);
        Vector3 tinted = Vector3Scale(warmchestColor, brightness);
        chest.tint = ColorFromNormalized((Vector4){ tinted.x, tinted.y, tinted.z, 1.0f });
    }
}


void UpdateBarrelTints(Vector3 playerPos) {
    const float maxLightDistance = 4000.0f;
    const float minBrightness = 0.2f;

    Vector3 warmbarrelColor = {0.9f, 0.7f, 0.6f}; // slightly muted warm tone

    for (BarrelInstance& barrel : barrelInstances) {
        float dist = Vector3Distance(playerPos, barrel.position);
        float brightness = Clamp(1.0f - (dist / maxLightDistance), minBrightness, 1.0f);
        Vector3 tinted = Vector3Scale(warmbarrelColor, brightness);
        barrel.tint = ColorFromNormalized((Vector4){ tinted.x, tinted.y, tinted.z, 1.0f });
    }
}

void UpdateDoorTints(Vector3 playerPos) {
    if (!isDungeon) return;
    const float maxLightDistance = 5000.0f;
    const float minBrightness = 0.2f;

    Vector3 baseDoorColor = {0.8f, 0.6f, 0.4f}; // warm wood tone

    for (Door& door : doors) {
        float dist = Vector3Distance(playerPos, door.position);
        float brightness = Clamp(1.0f - (dist / maxLightDistance), minBrightness, 1.0f);
        Vector3 tinted = Vector3Scale(baseDoorColor, brightness);
        door.tint = ColorFromNormalized((Vector4){ tinted.x, tinted.y, tinted.z, 1.0f });
    }
}


bool IsDungeonFloorTile(int x, int y) {
    if (x < 0 || x >= dungeonWidth || y < 0 || y >= dungeonHeight) return false;
    Color c = dungeonPixels[y * dungeonWidth + x];
    return c.r > 200 && c.g > 200 && c.b > 200;  // close to white
}

BoundingBox MakeEntranceDoorBoundingBox(Vector3 position, float rotationY)
{
    // Smaller than dungeon door collider because angled AABBs get fat.
    float halfWidth = 70.0f;
    float height    = 365.0f;
    float depth     = 20.0f;

    Vector3 forward = Vector3RotateByAxisAngle({0, 0, 1}, {0, 1, 0}, rotationY);
    Vector3 right = Vector3CrossProduct({0, 1, 0}, forward);

    Vector3 halfExtents = Vector3Add(
        Vector3Scale(right, halfWidth),
        Vector3Scale(forward, depth)
    );

    Vector3 boxMin = {
        position.x - fabsf(halfExtents.x),
        position.y,
        position.z - fabsf(halfExtents.z)
    };

    Vector3 boxMax = {
        position.x + fabsf(halfExtents.x),
        position.y + height,
        position.z + fabsf(halfExtents.z)
    };

    return { boxMin, boxMax };
}

BoundingBox MakeDoorBoundingBox(Vector3 position, float rotationY, float halfWidth, float height, float depth) {
    //covers the full archway
    Vector3 forward = Vector3RotateByAxisAngle({0, 0, 1}, {0, 1, 0}, rotationY);
    Vector3 right = Vector3CrossProduct({0, 1, 0}, forward);

    // Calculate combined half extents
    Vector3 halfExtents = Vector3Add(
        Vector3Scale(right, halfWidth),
        Vector3Scale(forward, depth)
    );

    Vector3 boxMin = {
        position.x - fabsf(halfExtents.x),
        position.y,
        position.z - fabsf(halfExtents.z)
    };

    Vector3 boxMax = {
        position.x + fabsf(halfExtents.x),
        position.y + height,
        position.z + fabsf(halfExtents.z)
    };

    return { boxMin, boxMax };
}

void ClearDungeon() {
    wallRunColliders.clear();
    //floorTiles.clear();
    wallInstances.clear();
    ceilingTiles.clear();
    pillars.clear();
    barrelInstances.clear();
    dungeonLights.clear();
    doors.clear();
    doorways.clear();
    collectables.clear();
    decals.clear();
    eggs.clear();
    frameLights.clear();
    fires.clear();
    lavaMask.clear();
    launchers.clear();
    lavaTiles.clear();
    grapplePoints.clear();
    secretWalls.clear();
    invisibleWalls.clear(); //there aren't any invisible walls yet.
    windowColliders.clear(); 
    PortalSystem::Clear();
    switches.clear();
    boxes.clear();


    for (ChestInstance& chest : chestInstances) {
        UnloadModelAnimations(chest.animations, chest.animCount);
    }
    chestInstances.clear();
   
}

