#include "pathfinding.h"
#include <queue>
#include <unordered_map>
#include "raymath.h"
#include <algorithm>
#include "dungeonGeneration.h"
#include "world.h"
#include "character.h"
#include "utilities.h"
#include "dungeonColors.h"
#include <cmath>
#include <limits>
#include "lighting.h"

using namespace dungeonColors;
std::vector<std::vector<bool>> walkable; //grid of bools that mark walkabe/unwalkable tiles. 
std::vector<std::vector<bool>> walkableBat; //bats can fly over lava tiles. We make a separate walkable grid just for bats, that includes lava tiles.

std::vector<Vector2> FindPath(std::vector<std::vector<bool>>& grid, Vector2 start, Vector2 goal)
{
    const int width = (int)grid.size();      // X dimension (cols)
    if (width == 0) return {};
    const int height = (int)grid[0].size();  // Y dimension (rows)

    auto inBounds = [&](int x, int y){
        return x >= 0 && y >= 0 && x < width && y < height;
    };
    auto toIndex = [&](int x, int y){
        return y * width + x;
    };

    const int sx = (int)start.x, sy = (int)start.y;
    const int gx = (int)goal.x,  gy = (int)goal.y;

    if (!inBounds(sx, sy) || !inBounds(gx, gy)) return {};
    if (!grid[sx][sy]) return {};
    if (!grid[gx][gy]) return {};

    std::queue<Vector2> frontier;
    frontier.push({ (float)sx, (float)sy });

    std::unordered_map<int, Vector2> cameFrom;
    cameFrom[toIndex(sx, sy)] = { -1, -1 };

    static const int dx[4] = { 1, -1,  0,  0 };
    static const int dy[4] = { 0,  0,  1, -1 };

    bool reached = false;

    while (!frontier.empty()) {
        Vector2 cur = frontier.front(); frontier.pop();
        const int cx = (int)cur.x, cy = (int)cur.y;

        if (cx == gx && cy == gy) { reached = true; break; }

        for (int i = 0; i < 4; ++i) {
            const int nx = cx + dx[i];
            const int ny = cy + dy[i];
            if (!inBounds(nx, ny)) continue;
            if (!grid[nx][ny]) continue;

            const int idx = toIndex(nx, ny);
            if (cameFrom.count(idx) == 0) {
                cameFrom[idx] = cur;
                frontier.push({ (float)nx, (float)ny });
            }
        }
    }

    if (!reached) return {};

    std::vector<Vector2> path;
    Vector2 cur = { (float)gx, (float)gy };
    while (!(cur.x == -1 && cur.y == -1)) {
        path.push_back(cur);
        cur = cameFrom[toIndex((int)cur.x, (int)cur.y)];
    }
    std::reverse(path.begin(), path.end());
    return path;
}


std::vector<Vector2> FindPath(Vector2 start, Vector2 goal)
{

    return FindPath(walkable, start, goal);
}



void ConvertImageToWalkableGrid(const Image& dungeonMap) {
    //set initial walkable state of tiles.
    walkable.clear();
    walkableBat.clear();
    walkable.resize(dungeonMap.width, std::vector<bool>(dungeonMap.height, false));
    walkableBat.resize(dungeonMap.width, std::vector<bool>(dungeonMap.height, false));

    for (int x = 0; x < dungeonMap.width; ++x) {
        for (int y = 0; y < dungeonMap.height; ++y) {
            Color c = GetImageColor(dungeonMap, x, y);

            if (c.a == 0) {
                walkable[x][y] = false;
                walkableBat[x][y] = true;  //bats can cross void tiles
                continue;
            }

            bool black   = (EqualsRGB(c, ColorOf(Code::Wall)));      // walls
           //bool blue    = (EqualsRGB(c, ColorOf(Code::Barrel)));    // barrels
            bool yellow  = (EqualsRGB(c, ColorOf(Code::Light)));  // light pedestals
            bool skyBlue = (EqualsRGB(c, ColorOf(Code::ChestSkyBlue)));  // chests
            bool purple  = (EqualsRGB(c, ColorOf(Code::Doorway)));  // closed doors
            bool window   = (EqualsRGB(c, ColorOf(Code::WindowedWall)));  //closed window
            bool lava     = (EqualsRGB(c, ColorOf(Code::LavaTile)));    // lava pit
            bool aqua    = (EqualsRGB(c, ColorOf(Code::LockedDoorAqua)));  // gold key locked doors
            bool silver = (EqualsRGB(c, ColorOf(Code::SilverDoor)));   //silver key doors
            bool skeleton = (EqualsRGB(c, ColorOf(Code::SkeletonDoor))); //skeleton doors
            bool eventLocked = (EqualsRGB(c, ColorOf(Code::EventLocked))); //event locked doors
            bool boxes = (EqualsRGB(c, ColorOf(Code::Box)));
            bool woodWalls = (EqualsRGB(c, ColorOf(Code::woodWall))); //wood walls.
            bool woodWallHalf = (EqualsRGB(c, ColorOf(Code::woodWallHalf))); //wood walls.  
            bool nextLevelDoor = (EqualsRGB(c, ColorOf(Code::NextLevelOrange))); //next level doors

            bool bridge = EqualsRGB(c, ColorOf(Code::BridgeTile));
            bool bridgeStart = EqualsRGB(c, ColorOf(Code::BridgeStart));
            //secret walls? 

            //OMITTING BLUE BARRELS FROM WALKABLE TEST////

            walkable[x][y] = !(black || yellow || skyBlue || purple || aqua || lava || window ||
                 silver || skeleton || eventLocked || boxes || woodWalls || woodWallHalf || nextLevelDoor || bridge || bridgeStart);

            walkableBat[x][y] = !(black || purple || aqua || window ||
                 silver || skeleton || eventLocked || yellow || woodWalls || woodWallHalf || nextLevelDoor); //bats cant fly over barrels for reasons
        }   //bats can fly through windows? no, why not? 
    }
}

bool IsEndpointNearTile(
    Vector2 endpoint,
    int tileX,
    int tileY,
    float epsilonTiles)
{
    // Find the closest point inside this tile to the endpoint.
    const float closestX = std::clamp(
        endpoint.x,
        static_cast<float>(tileX),
        static_cast<float>(tileX + 1)
    );

    const float closestY = std::clamp(
        endpoint.y,
        static_cast<float>(tileY),
        static_cast<float>(tileY + 1)
    );

    const float dx = endpoint.x - closestX;
    const float dy = endpoint.y - closestY;

    return dx * dx + dy * dy <=
           epsilonTiles * epsilonTiles;
}

void CheckContinuousConversion(Vector3 worldPos)
{
    const Vector2 oldCoords =
        WorldToImageCoords(worldPos);

    const Vector2 continuousCoords =
        WorldToImageCoordsContinuous(worldPos);

    const int continuousX =
        static_cast<int>(floorf(continuousCoords.x));

    const int continuousY =
        static_cast<int>(floorf(continuousCoords.y));

    if (continuousX != static_cast<int>(oldCoords.x) ||
        continuousY != static_cast<int>(oldCoords.y))
    {
        TraceLog(
            LOG_WARNING,
            "Coordinate mismatch: "
            "world=(%.1f, %.1f) "
            "old=(%.0f, %.0f) "
            "continuous=(%.3f, %.3f) floor=(%d, %d)",
            worldPos.x,
            worldPos.z,
            oldCoords.x,
            oldCoords.y,
            continuousCoords.x,
            continuousCoords.y,
            continuousX,
            continuousY
        );
    }
}


Vector2 WorldToImageCoordsContinuous(Vector3 worldPos)
{
    if (!isDungeon || dungeonWidth <= 0 || dungeonHeight <= 0)
    {
        return { -1.0f, -1.0f };
    }

    // Continuous coordinates in the world-tile grid.
    const float worldTileX =
        (worldPos.x - gDynamic.minX) / tileSize;

    const float worldTileY =
        (worldPos.z - gDynamic.minZ) / tileSize;

    // Your image axes are reversed relative to the world grid.
    // Do not subtract another 0.5 here.
    const float imageX =
        static_cast<float>(dungeonWidth) - worldTileX;

    const float imageY =
        static_cast<float>(dungeonHeight) - worldTileY;

    if (imageX < 0.0f ||
        imageX >= static_cast<float>(dungeonWidth) ||
        imageY < 0.0f ||
        imageY >= static_cast<float>(dungeonHeight))
    {
        return { -1.0f, -1.0f };
    }

    return { imageX, imageY };
}



Vector2 WorldToImageCoords(Vector3 worldPos)
{
    if (!isDungeon)
    {
        return { -1.0f, -1.0f };
    }

    if (dungeonWidth <= 0 || dungeonHeight <= 0)
    {
        return { -1.0f, -1.0f };
    }

    int x = (int)(worldPos.x / tileSize);
    int y = (int)(worldPos.z / tileSize);

    x = dungeonWidth - 1 - x;
    y = dungeonHeight - 1 - y;

    if (x < 0 || x >= dungeonWidth || y < 0 || y >= dungeonHeight)
    {
        return { -1.0f, -1.0f };
    }

    return { (float)x, (float)y };
}


bool FindFirstWalkableNeighbor(int tileX, int tileY, Vector2& outTile)
{
    // Cardinal directions first.
    // This checks right, left, down, up.
    const int offsets[4][2] =
    {
        {  1,  0 },
        { -1,  0 },
        {  0,  1 },
        {  0, -1 }
    };

    for (int i = 0; i < 4; ++i)
    {
        int checkX = tileX + offsets[i][0];
        int checkY = tileY + offsets[i][1];

        if (IsWalkable(checkX, checkY, dungeonImg))
        {
            outTile = { (float)checkX, (float)checkY };
            return true;
        }
    }

    return false;
}

bool IsSeeThroughForLOS(int x, int y)
{

    //for tile based LOS

    // Out of bounds = blocks LOS
    if (x < 0 || x >= (int)walkable.size())  return false;
    if (y < 0 || y >= (int)walkable[0].size()) return false;

    Color current = dungeonPixels[y * dungeonWidth + x];
    if (EqualsRGB(current, ColorOf(Code::Light))){
        return true;
    }
    if (EqualsRGB(current, ColorOf(Code::Barrel))){
        return true;
    }

    if (EqualsRGB(current, ColorOf(Code::Box))){
        return true;
    }

    if (EqualsRGB(current, ColorOf(Code::WindowedWall))){
        return true;
    }

    if (EqualsRGB(current, ColorOf(Code::ChestSkyBlue))){
        return true;
    }

    // Normal case: walkable = see-through
    if (walkable[x][y]) return true;

    // Special case: lava is NOT walkable but still see-through for vision
    if (IsLavaTile(x, y)) return true;

    if (IsVoid(x, y)) return true; //same for void

    // Everything else (walls, closed doors, etc) blocks LOS
    return false;


}

bool IsWalkable(int x, int y, const Image& dungeonMap) {
    if (x < 0 || x >= dungeonMap.width || y < 0 || y >= dungeonMap.height)
        return false;

    Color c = GetImageColor(dungeonMap, x, y);

    // Transparent = void, not walkable, but see through for LOS algorithm
    if (c.a == 0)
        return false;

    // Match walkability rules from ConvertImageToWalkableGrid
    bool black        = (EqualsRGB(c, ColorOf(Code::Wall)));;       // walls
    bool blue         = (EqualsRGB(c, ColorOf(Code::Barrel)));    // barrels
    bool yellow       = (EqualsRGB(c, ColorOf(Code::Light)));;   // light pedestals
    bool skyBlue      = (EqualsRGB(c, ColorOf(Code::ChestSkyBlue)));;   // chests 
    bool purple       = (EqualsRGB(c, ColorOf(Code::Doorway)));   // closed doors
    bool window       = (EqualsRGB(c, ColorOf(Code::WindowedWall)));  //closed window
    bool lava         = (EqualsRGB(c, ColorOf(Code::LavaTile)));     // lava
    bool aqua         = (EqualsRGB(c, ColorOf(Code::LockedDoorAqua)));   // locked doors
    bool silver       = (EqualsRGB(c, ColorOf(Code::SilverDoor)));   //silver key doors
    bool skeleton     = (EqualsRGB(c, ColorOf(Code::SkeletonDoor))); //skeleton key door
    bool event        = (EqualsRGB(c, ColorOf(Code::EventLocked))); //event locked door
    bool boxes        = (EqualsRGB(c, ColorOf(Code::Box)));
    bool woodWalls    = (EqualsRGB(c, ColorOf(Code::woodWall))); //wood walls. 
    bool woodWallHalf = (EqualsRGB(c, ColorOf(Code::woodWallHalf))); //wood walls. 

    return !(black || blue || yellow || skyBlue || purple || aqua || lava || window || silver
         || skeleton || event || boxes || woodWalls || woodWallHalf);
}

void SetTileWalkable(int x, int y, bool batAlso)
{
    if (!InBounds(x, y, dungeonWidth, dungeonHeight)) return;

    walkable[x][y] = true;

    if (batAlso)
        walkableBat[x][y] = true;
}

void SetTileUnwalkable(int x, int y, bool batAlso)
{
    if (!InBounds(x, y, dungeonWidth, dungeonHeight)) return;

    walkable[x][y] = false;

    if (batAlso)
        walkableBat[x][y] = false;
}


bool CanSeeDoorTile(int x0, int y0, int x1, int y1)
{
    int dx = abs(x1 - x0);
    int dy = abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;

    int err = dx - dy;

    // Start tile should be walkable / see-through
    if (!IsSeeThroughForLOS(x0, y0)) return false;

    while (!(x0 == x1 && y0 == y1))
    {
        int e2 = err * 2;

        int prevX = x0;
        int prevY = y0;

        bool stepX = false;
        bool stepY = false;

        if (e2 > -dy) { err -= dy; x0 += sx; stepX = true; }
        if (e2 <  dx) { err += dx; y0 += sy; stepY = true; }

        // Supercover: prevent cutting corners through walls
        if (stepX && stepY)
        {
            if (!IsSeeThroughForLOS(prevX + sx, prevY))   return false;
            if (!IsSeeThroughForLOS(prevX,       prevY + sy)) return false;
        }

        // If we've reached the door tile, we allow it even if *it* is blocking.
        if (x0 == x1 && y0 == y1)
        {
            return true;
        }

        // Intervening tiles must be see-through
        if (!IsSeeThroughForLOS(x0, y0)) return false;
    }

    return true; // should hit return above, but safe default
}




bool IsTileOccupied(int x, int y,const Character* self) {
    for (const Character* s : enemyPtrs) {
        if (s == self || s->state == CharacterState::Death) continue; 

        Vector2 tile = WorldToImageCoords(s->position);
        if ((int)tile.x == x && (int)tile.y == y) {
            return true;
        }
    }
    return false;
}

Character* GetTileOccupier(int x, int y, const std::vector<Character*>& skeletons, const Character* self) {
    //skeles can't occupy the same tile while stoped. 
    for (Character* s : skeletons) {
        if (s == self || s->state == CharacterState::Death) continue;

        Vector2 tile = WorldToImageCoords(s->position);
        if ((int)tile.x == x && (int)tile.y == y) {
            return s; // first one we find
        }
    }
    return nullptr;
}

// Biases the target angle away from the player, otherwise identical to GetRetreatTile
static Vector2 GetRetreatTileAwayFrom(
    const Vector2& start,
    const Vector2& playerTile,
    const Character* self,
    float targetDistance,
    float tolerance,
    int maxAttempts)
{
    for (int i = 0; i < maxAttempts; ++i)
    {
        // Base direction = away from player
        float baseAngle = atan2f(start.y - playerTile.y, start.x - playerTile.x);
        // Add a little randomness so it isn't perfectly straight
        float angle = baseAngle + (GetRandomValue(-45, 45) * DEG2RAD);

        float dist = targetDistance + GetRandomValue((int)-tolerance, (int)tolerance);

        int rx = (int)(start.x + cosf(angle) * dist);
        int ry = (int)(start.y + sinf(angle) * dist);

        if (rx < 0 || ry < 0 || rx >= dungeonWidth || ry >= dungeonHeight) continue;
        if (!walkable[rx][ry]) continue;
        if (IsTileOccupied(rx, ry, self)) continue;

        return { (float)rx, (float)ry };
    }
    return { -1, -1 };
}

// Simple ring sampler (no LOS) 
static Vector2 GetRetreatTile(
    const Vector2& start,
    const Character* self,
    float targetDistance,
    float tolerance,
    int maxAttempts)
{
    for (int i = 0; i < maxAttempts; ++i)
    {
        float angle = GetRandomValue(0, 359) * DEG2RAD;
        float dist  = targetDistance + GetRandomValue((int)-tolerance, (int)tolerance);

        int rx = (int)(start.x + cosf(angle) * dist);
        int ry = (int)(start.y + sinf(angle) * dist);

        if (rx < 0 || ry < 0 || rx >= dungeonWidth || ry >= dungeonHeight) continue;
        if (!walkable[rx][ry]) continue;
        if (IsTileOccupied(rx, ry, self)) continue;

        return { (float)rx, (float)ry };
    }
    return { -1, -1 };
}


// Try to build a RETREAT path with a cap on path length.
// Returns false if no acceptable path is found.
bool TrySetRetreatPath(
    const Vector2& startTile,
    const Vector2& playerTile,
    Character* self,
    std::vector<Vector3>& outPath,
    float targetDistance,     // e.g. 12
    float tolerance,          // e.g. 3
    int   maxAttempts,        // e.g. 100
    int   maxPathLen,         // e.g. 30   <-- HARD CAP
    int   maxShrinkSteps      // fallback: shrink distance band a bit
)
{
    if (isLoadingLevel) return false;

    auto tryPickAndBuild = [&](float dist)->bool { //lambda
        // 1) try biased-away
        Vector2 candidate = GetRetreatTileAwayFrom(startTile, playerTile, self, dist, tolerance, maxAttempts);
        if (candidate.x < 0) {
            // 2) fallback ring
            candidate = GetRetreatTile(startTile, self, dist, tolerance, maxAttempts);
        }
        if (candidate.x < 0) return false;

        if (!IsWalkable((int)candidate.x, (int)candidate.y, dungeonImg)) return false;

        std::vector<Vector2> tilePath = FindPath(startTile, candidate);
        if (tilePath.empty()) return false;

        // ❗ Cap the corridor distance (tiles along the path)
        if ((int)tilePath.size() > maxPathLen) return false;

        // Convert to world path
        outPath.clear();
        outPath.reserve(tilePath.size());
        for (const Vector2& t : tilePath) {
            Vector3 wp = GetDungeonWorldPos((int)t.x, (int)t.y, tileSize, dungeonPlayerHeight);
            wp.y += 80.0f; // your per-type offsets
            if (self && self->type == CharacterType::Pirate) wp.y = 160.0f; //remove this and adjust in SetCharacterYOffset
            outPath.push_back(wp);
        }
        return !outPath.empty();
    };

    // Try ideal distance first
    if (tryPickAndBuild(targetDistance)) return true;

    // Gently shrink target distance if space is tight, each time respecting maxPathLen
    float dist = targetDistance;
    for (int i = 0; i < maxShrinkSteps; ++i) {
        dist = std::max(2.0f, dist * 0.75f);
        if (tryPickAndBuild(dist)) return true;
    }

    return false;
}




Vector2 GetRandomReachableTile(const Vector2& start, const Character* self, int maxAttempts) {
    int patrolRadius = 3;
    for (int i = 0; i < maxAttempts; ++i) {
        int rx = (int)start.x + GetRandomValue(-patrolRadius, patrolRadius);
        int ry = (int)start.y + GetRandomValue(-patrolRadius, patrolRadius);

        if (rx < 0 || ry < 0 || rx >= dungeonWidth || ry >= dungeonHeight)
            continue;

        if (!walkable[rx][ry]) continue;
        if (IsTileOccupied(rx, ry, self)) continue;

        // Don't choose barrels as patrol destinations
        if (EqualsRGB(dungeonPixels[ry * dungeonWidth + rx],
                    ColorOf(Code::Barrel))) continue;

        Vector2 target = {(float)rx, (float)ry};
        if (!LineOfSightRaycast(start, target, dungeonImg, 100, 0.0f)) continue;
        
        return target;
    }

    // Return invalid coords if nothing found
    return {-1, -1};
}

bool TrySetRandomPatrolPath(const Vector2& start, Character* self, std::vector<Vector3>& outPath) {
    if (isLoadingLevel) return false;
    Vector2 randomTile = GetRandomReachableTile(start, self);

    if (!IsWalkable(randomTile.x, randomTile.y, dungeonImg)) return false;

    std::vector<Vector2> tilePath = FindPath(start, randomTile);
    if (tilePath.empty()) return false;

    outPath.clear();
    for (const Vector2& tile : tilePath) {
        Vector3 worldPos = GetDungeonWorldPos(tile.x, tile.y, tileSize, dungeonEnemyHeight);
        worldPos.y = dungeonEnemyHeight; 
        outPath.push_back(worldPos);
    }

    return !outPath.empty();
}

Vector2 GetRandomDropTile(const Vector2& start, int radius, int maxAttempts)
{
    for (int i = 0; i < maxAttempts; ++i)
    {
        int rx = (int)start.x + GetRandomValue(-radius, radius);
        int ry = (int)start.y + GetRandomValue(-radius, radius);

        if (rx < 0 || ry < 0 ||
            rx >= dungeonWidth || ry >= dungeonHeight)
        {
            continue;
        }

        if (!walkable[rx][ry])
        {
            continue;
        }

        Vector2 target = {(float)rx, (float)ry};

        if (!DDAHasLineOfSight(start, target))
        {
            continue;
        }

        return target;
    }

    return start;
}



bool HasWorldLineOfSight(Vector3 from, Vector3 to, float epsilonFraction, LOSMode mode)
{
    Ray ray = { from, Vector3Normalize(Vector3Subtract(to, from)) };
    float maxDistance = Vector3Distance(from, to);
    float epsilon = epsilonFraction * maxDistance;

    // Walls always block
    for (const WallRun& wall : wallRunColliders) {
        RayCollision hit = GetRayCollisionBox(ray, wall.bounds);
        if (hit.hit && hit.distance + epsilon < maxDistance) return false;
    }

    //windows block enemy LOS. So they don't target player with out having a valid path. 
    for (const WindowCollider& wc : windowColliders){
        RayCollision hit = GetRayCollisionBox(ray, wc.bounds);
        if (hit.hit && hit.distance + epsilon < maxDistance) return false;
    }

    if (mode == LOSMode::AI) {
        // For AI vision, a CLOSED door panel blocks. (Open doors do not.)
        for (const Door& door : doors) {
            if (!door.isOpen || door.window) { 
                RayCollision hit = GetRayCollisionBox(ray, door.collider);
                if (hit.hit && hit.distance + epsilon < maxDistance) return false;
            }
        }
        //also block by door side colliders for AI 
        for (const DoorwayInstance& dw : doorways) {
            for (const BoundingBox& sc : dw.sideColliders) {
                RayCollision hit = GetRayCollisionBox(ray, sc);
                if (hit.hit && hit.distance + epsilon < maxDistance) return false;
            }
        }
    } else { // LOSMode::Lighting
        // For lighting, let light leak through the middle of the doorway but block the sides.
        for (const DoorwayInstance& dw : doorways) {
            for (const BoundingBox& sc : dw.sideColliders) {
                RayCollision hit = GetRayCollisionBox(ray, sc);
                if (hit.hit && hit.distance + epsilon < maxDistance) return false;
            }
        }
        // NOTE: We intentionally do NOT test door panels here, so closed doors don't kill the glow. Doors leak light through so we
        //can have cool light through open door effect. Looks dumb with closed doors but that is the price we pay. Because recalculating
        //lights on door open isn't doable. 
    }

    return true;
}


Vector2 TileToWorldCenter(Vector2 tile) {
    return {
        tile.x + 0.5f * tileSize,
        tile.y + 0.5f * tileSize
    };
}

bool IsLavaTile(int x, int y)
{
    if (x < 0 || x >= dungeonWidth ||
        y < 0 || y >= dungeonHeight)
        return false;

    Color c = dungeonPixels[y * dungeonWidth + x];

    // Your lava color from the PNG
    return (c.a != 0 &&
            c.r == 200 &&
            c.g == 0 &&
            c.b == 0);
}



bool DDAHasLineOfSightWorld(Vector3 start, Vector3 end)
{
    const Vector2 startImage = WorldToImageCoordsContinuous(start);
    const Vector2 endImage   = WorldToImageCoordsContinuous(end);

    if (startImage.x < 0.0f || startImage.y < 0.0f ||
        endImage.x < 0.0f || endImage.y < 0.0f)
    {
        return false;
    }

    return DDAHasLineOfSight(startImage, endImage);
}

bool DDAHasLineOfSight(Vector2 start, Vector2 end)
{
    int tileX = static_cast<int>(floorf(start.x));
    int tileY = static_cast<int>(floorf(start.y));

    const int endTileX = static_cast<int>(floorf(end.x));
    const int endTileY = static_cast<int>(floorf(end.y));

    const float rayX = end.x - start.x;
    const float rayY = end.y - start.y;

    // Start and end are effectively the same point.
    if (fabsf(rayX) < 0.000001f &&
        fabsf(rayY) < 0.000001f)
    {
        return true;
    }

    const int stepX = (rayX > 0.0f) ? 1 : -1;
    const int stepY = (rayY > 0.0f) ? 1 : -1;

    const float infinity = std::numeric_limits<float>::infinity();

    // How far along the ray we must travel to cross one entire tile
    // horizontally or vertically.
    const float deltaX =
        (fabsf(rayX) > 0.000001f) ? fabsf(1.0f / rayX) : infinity;

    const float deltaY =
        (fabsf(rayY) > 0.000001f) ? fabsf(1.0f / rayY) : infinity;

    // Distance along the ray to the first X tile boundary.
    float sideX;

    if (rayX > 0.0f)
        sideX = (static_cast<float>(tileX + 1) - start.x) * deltaX;
    else if (rayX < 0.0f)
        sideX = (start.x - static_cast<float>(tileX)) * deltaX;
    else
        sideX = infinity;

    // Distance along the ray to the first Y tile boundary.
    float sideY;

    if (rayY > 0.0f)
        sideY = (static_cast<float>(tileY + 1) - start.y) * deltaY;
    else if (rayY < 0.0f)
        sideY = (start.y - static_cast<float>(tileY)) * deltaY;
    else
        sideY = infinity;

    while (tileX != endTileX || tileY != endTileY)
    {
        if (sideX < sideY)
        {
            sideX += deltaX;
            tileX += stepX;
        }
        else if (sideY < sideX)
        {
            sideY += deltaY;
            tileY += stepY;
        }
        else
        {
            // Permit light through an exact tile corner.
            sideX += deltaX;
            sideY += deltaY;

            tileX += stepX;
            tileY += stepY;
        }

        // Reaching the destination tile is allowed even if it is opaque.
        if (tileX == endTileX && tileY == endTileY)
        {
            return IsSeeThroughForLOS(tileX, tileY);
        }

        if (!IsSeeThroughForLOS(tileX, tileY))
        {
            // Equivalent to the old 3D endpoint epsilon:
            // if this blocker is extremely close to the receiving point,
            // assume it is the receiving wall itself.
            constexpr float ENDPOINT_EPSILON_TILES = 0.01f;

            if (IsEndpointNearTile(
                    end,
                    tileX,
                    tileY,
                    ENDPOINT_EPSILON_TILES))
            {
                return true;
            }

            return false;
        }
    }

    return true;
}


bool LineOfSightRaycast(Vector2 start, Vector2 end, const Image& dungeonMap, int maxSteps, float epsilon) {
    //raymarch the PNG map, do we use this? 
    const int numRays = 5;
    const float spread = 0.1f; // widen fan

    Vector2 dir = Vector2Normalize(Vector2Subtract(end, start));
    float distance = Vector2Length(Vector2Subtract(end, start));
    if (distance == 0) return true; 

    Vector2 perp = { -dir.y, dir.x };

    int blockedCount = 0;
    const int maxBlocked = 3;

    for (int i = 0; i < numRays; ++i) {
        
        float offset = ((float)i - numRays / 2) * (spread / (float)numRays);
        Vector2 offsetStart = Vector2Add(start, Vector2Scale(perp, offset));

        
        if (SingleRayBlocked(offsetStart, end, dungeonMap, maxSteps, epsilon)) {
            blockedCount++;
            if (blockedCount > maxBlocked) return false;
        }
    }

    return true;
}

bool SingleRayBlocked(Vector2 start, Vector2 end, const Image& dungeonMap, int maxSteps, float epsilon) {
    float dx = end.x - start.x;
    float dy = end.y - start.y;
    float distance = sqrtf(dx*dx + dy*dy);
    if (distance == 0) return false;

    float stepX = dx / distance;
    float stepY = dy / distance;

    float x = start.x;
    float y = start.y;



    for (int i = 0; i < distance && i < maxSteps; ++i) {
        int tileX = (int)x;
        int tileY = (int)y;

        if (tileX < 0 || tileX >= dungeonMap.width || tileY < 0 || tileY >= dungeonMap.height)
            return true;

        // Early out: if close enough to the end
        if (Vector2Distance((Vector2){x, y}, end) < epsilon) {
            return false;
        }

        Color c = GetImageColor(dungeonMap, tileX, tileY);

        if (c.r == 0 && c.g == 0 && c.b == 0) return true; // wall
        if (c.r == 255 && c.g == 255 && c.b == 0) return true; //light pedestal
        if (c.r == 128 && c.g == 0 && c.b == 128 && !IsDoorOpenAt(tileX, tileY)) return true; //closed door
        if (c.r == 0 && c.g == 255 && c.b == 255 && !IsDoorOpenAt(tileX, tileY)) return true; //locked closed door
        if (EqualsRGB(c, ColorOf(Code::SilverDoor))) return true; //silver locked door
        if (c.a == 0) return true; //void
        
        

        x += stepX;
        y += stepY;
    }

    return false;
}


// Supercover Bresenham LOS.

// Uses runtime walkable grid via IsSeeThroughForLOS
bool TileLineOfSight(Vector2 start, Vector2 end)
{
    int x0 = (int)start.x;
    int y0 = (int)start.y;
    int x1 = (int)end.x;
    int y1 = (int)end.y;

    int dx = abs(x1 - x0);
    int dy = abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;

    int err = dx - dy;

    // First tile should normally be see-through (player stands on walkable tile).
    // If you ever cast from a non-walkable tile, you can relax this.
    if (!IsSeeThroughForLOS(x0, y0)) return false;

    while (!(x0 == x1 && y0 == y1))
    {
        int e2 = err * 2;

        int prevX = x0;
        int prevY = y0;

        bool stepX = false;
        bool stepY = false;

        if (e2 > -dy) { err -= dy; x0 += sx; stepX = true; }
        if (e2 <  dx) { err += dx; y0 += sy; stepY = true; }

        // Supercover corner handling: when we move diagonally, also check
        // the two orthogonal neighbors to avoid cutting corners through walls.
        if (stepX && stepY)
        {
            if (!IsSeeThroughForLOS(prevX + sx, prevY)) return false;
            if (!IsSeeThroughForLOS(prevX,       prevY + sy)) return false;
        }

        if (!IsSeeThroughForLOS(x0, y0)) return false;
    }

    return true;
}



// Tunables for tile-space smoothing
static constexpr int   kMaxLookaheadTiles = 1;   // how many nodes ahead to consider 
//--canceled out for now and see if it fixes stuck skeletons.
static constexpr int   kMaxLosSteps       = 80;  // ray steps for LOS (>= dungeon max dimension * 4 is fine)
static constexpr float kLosEpsilon        = 0.01f; // small epsilon for your raycast

std::vector<Vector2> SmoothTilePath(const std::vector<Vector2>& tilePath)
{
    std::vector<Vector2> out;
    if (tilePath.empty()) return out;

    const size_t N = tilePath.size();
    size_t i = 0;

    while (i < N)
    {
        // Always keep current tile
        out.push_back(tilePath[i]);

        size_t furthest = i;
        const size_t maxJ = std::min(N - 1, i + (size_t)kMaxLookaheadTiles);

        // Search backwards from farthest candidate to nearest
        for (size_t j = maxJ; j > i; --j)
        {
            // If LOS says yes, we can skip straight there
            if (TileLineOfSight(tilePath[i], tilePath[j]))
            {
                furthest = j;
                break; // take the longest valid skip
            }
        }

        // Advance
        if (furthest == i) ++i;   // couldn't skip
        else i = furthest;        // jump to farthest visible
    }

    // Ensure destination present
    if (out.empty() || out.back().x != tilePath.back().x || out.back().y != tilePath.back().y)
        out.push_back(tilePath.back());

    return out;
}



// Tunables
static constexpr int   kMaxLookahead = 8;       // Try up to 14 nodes ahead
static constexpr float kMaxSkipDist  = 800.0f;  // ~7 tiles worth of distance
static constexpr float kEpsFraction  = 0.02f;    // More robust ray marching

std::vector<Vector3> SmoothWorldPath(const std::vector<Vector3>& worldPath)
{
    std::vector<Vector3> out;
    if (worldPath.empty()) return out;

    size_t i = 0;
    const size_t N = worldPath.size();

    while (i < N) {
        // Always keep the current point
        out.push_back(worldPath[i]);

        // Try to jump ahead greedily
        size_t furthest = i;
        const size_t maxJ = std::min(N - 1, i + static_cast<size_t>(kMaxLookahead));

        for (size_t j = maxJ; j > i + 0; --j) {
            const float dist = Vector3Distance(worldPath[i], worldPath[j]);
            if (dist > kMaxSkipDist) continue;

            if (HasWorldLineOfSight(worldPath[i], worldPath[j], kEpsFraction)) {
                furthest = j;
                break; // take the longest valid skip we found
            }
        }

        if (furthest == i) {
            // Couldn’t skip—advance one to avoid infinite loop
            ++i;
        } else {
            // Jump to the furthest visible point
            i = furthest;
        }
    }

    // Ensure destination is included (in case the loop ended on a mid point)
    if (out.back().x != worldPath.back().x ||
        out.back().y != worldPath.back().y ||
        out.back().z != worldPath.back().z) {
        out.push_back(worldPath.back());
    }

    return out;
}


//Raptor steering behavior
Vector3 SeekXZ(const Vector3& pos, const Vector3& target, float maxSpeed) {
    // Fast “point at it”
    Vector3 dir = NormalizeXZ(Vector3Subtract(target, pos));
    return Vector3Scale(dir, maxSpeed);
}

// Ease in within slowRadius
Vector3 ArriveXZ(const Vector3& pos, const Vector3& target,
                        float maxSpeed, float slowRadius)
{
    Vector3 toT = Vector3Subtract(target, pos); toT.y = 0.0f;
    float d = sqrtf(toT.x*toT.x + toT.z*toT.z);
    if (d < 1e-4f) return {0,0,0};
    float t = fminf(1.0f, d / slowRadius);             // 0..1
    float speed = fmaxf(0.0f, maxSpeed * t);           // ramp down near target
    return Vector3Scale({toT.x/d, 0.0f, toT.z/d}, speed);
}

Vector3 FleeXZ(const Vector3& pos, const Vector3& threat, float maxSpeed) {
    Vector3 dir = NormalizeXZ(Vector3Subtract(pos, threat));
    return Vector3Scale(dir, maxSpeed);
}


// Keep a wanderAngle per-raptor; call each frame.
Vector3 WanderXZ(float& wanderAngle, float wanderTurnRate, float wanderSpeed, float dt) {
    // nudge angle
    wanderAngle += ((float)GetRandomValue(-1000,1000) / 1000.0f) * wanderTurnRate * dt;
    float s = sinf(wanderAngle), c = cosf(wanderAngle);
    return { s * wanderSpeed, 0.0f, c * wanderSpeed };
}

// returns true if movement was blocked by water this frame
bool StopAtWaterEdge(const Vector3& pos,
                            Vector3& desiredVel,     // in/out
                            float waterLevel)
{
    // if we’re not moving, nothing to do
    float v2 = desiredVel.x*desiredVel.x + desiredVel.z*desiredVel.z;
    if (v2 < 1e-4f) return false;

    // Look a short distance ahead in the movement direction (XZ only)
    Vector3 dir = { desiredVel.x, 0.0f, desiredVel.z };
    float  speed = sqrtf(v2);
    float  look  = fmaxf(100.0f, speed * 0.4f); // small peek ahead; tweak

    Vector3 ahead = { pos.x + dir.x / speed * look,
                      pos.y,
                      pos.z + dir.z / speed * look };

    // Sample terrain height at the ahead point
    float hAhead = GetHeightAtWorldPosition(ahead, heightmap, terrainScale);

    if (hAhead <= waterLevel) {
        // hard stop at the shoreline
        desiredVel.x = desiredVel.z = 0.0f;
        return true;
    }
    return false;
}

bool IsWaterAtXZ(float x, float z, float waterLevel) {
    Vector3 waterPos = {x, waterLevel, z};
    return GetHeightAtWorldPosition(waterPos, heightmap, terrainScale) <= waterLevel;
}





