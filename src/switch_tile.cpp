#include "switch_tile.h"
#include "dungeonGeneration.h"
#include "world.h"
#include "camera_system.h"
#include "sound_manager.h"
#include "pathfinding.h"
#include "dungeonColors.h"
#include "elevator.h"

using namespace dungeonColors;

std::vector<SwitchTile> switches;

bool HasOrthogonalNeighborWithColor(
    const Color* pixels,
    int w, int h,
    int x, int y,
    Color target)
{
    auto InBounds = [&](int ix, int iy) -> bool {
        return (ix >= 0 && ix < w && iy >= 0 && iy < h);
    };

    // N
    if (InBounds(x, y - 1)) {
        if (EqualsRGB(pixels[(y - 1) * w + x], target))
            return true;
    }
    // E
    if (InBounds(x + 1, y)) {
        if (EqualsRGB(pixels[y * w + (x + 1)], target))
            return true;
    }
    // S
    if (InBounds(x, y + 1)) {
        if (EqualsRGB(pixels[(y + 1) * w + x], target))
            return true;
    }
    // W
    if (InBounds(x - 1, y)) {
        if (EqualsRGB(pixels[y * w + (x - 1)], target))
            return true;
    }

    return false;
}

// Bridge ID encoding using diagonal neighbors.
//
// Top left     = 2     Top right    = 1
// Bottom left  = 8     Bottom right = 4
//
// Add occupied corner values together.
// 0 = unassigned
// 1-15 = valid bridge IDs
//
// Switches use BridgeID markers.
// Bridge anchors use BridgeIDVoid markers.

int GetBridgeID(
    const Color* pixels,
    int width,
    int height,
    int x,
    int y,
    Color markerColor)
{
    int id = 0;

    auto HasMarker = [&](int nx, int ny)
    {
        if (nx < 0 || nx >= width ||
            ny < 0 || ny >= height)
            return false;

        Color pixel = pixels[ny * width + nx];

        return pixel.a != 0 && EqualsRGB(pixel, markerColor);
    };

    if (HasMarker(x + 1, y - 1)) id += 1; // Top right
    if (HasMarker(x - 1, y - 1)) id += 2; // Top left
    if (HasMarker(x + 1, y + 1)) id += 4; // Bottom right
    if (HasMarker(x - 1, y + 1)) id += 8; // Bottom left

    return id;
}



static int CountOrthogonalNeighborsWithColor(//determine the locktype of the switch. 0 neighbors = gold, 1 = silver, 2 = skeleton 
//3 = event 4 = event. The switch pixel can also have a tomato colored neighbor that means it's a switch activated by fireball. 
    const Color* pixels,
    int w, int h,
    int x, int y,
    Color target)
{
    auto InBounds = [&](int ix, int iy) -> bool {
        return (ix >= 0 && ix < w && iy >= 0 && iy < h);
    };

    int count = 0;

    // N
    if (InBounds(x, y - 1)) {
        Color c = pixels[(y - 1) * w + x];
        if (EqualsRGB(c, target)) count++;
    }
    // E
    if (InBounds(x + 1, y)) {
        Color c = pixels[y * w + (x + 1)];
        if (EqualsRGB(c, target)) count++;
    }
    // S
    if (InBounds(x, y + 1)) {
        Color c = pixels[(y + 1) * w + x];
        if (EqualsRGB(c, target)) count++;
    }
    // W
    if (InBounds(x - 1, y)) {
        Color c = pixels[y * w + (x - 1)];
        if (EqualsRGB(c, target)) count++;
    }

    return count;
}

BoundingBox MakeSwitchBox(const Vector3& pos, SwitchKind kind, float tileSize)
{
    //Make differently shaped bounding box depending on SwitchKind. 
    BoundingBox b{};
    switch (kind)
    {
        case SwitchKind::FloorPlate:
        {
            const float half = tileSize * 0.5f; // 100 if tileSize=200
            b.min = { pos.x - half, pos.y,          pos.z - half };
            b.max = { pos.x + half, pos.y + 25.0f,  pos.z + half };
        } break;

        case SwitchKind::InvisibleTrigger:
        {
            const float half = tileSize * 0.5f;
            b.min = { pos.x - half, pos.y,          pos.z - half };
            b.max = { pos.x + half, pos.y + 200.0f, pos.z + half }; // taller volume
        } break;

        case SwitchKind::FireballTarget:
        {
            // “thin slab” target, centered; you can later orient it based on adjacent wall
            const float halfW = tileSize * 0.25f; // 50 if tileSize=200
            const float halfH = tileSize * 0.35f; // 70 if tileSize=200
            const float halfT = 8.0f;             // thickness

            b.min = { pos.x - halfW, pos.y + 40.0f, pos.z - halfT };
            b.max = { pos.x + halfW, pos.y + 40.0f + 2*halfH, pos.z + halfT };
        } break;

        case SwitchKind::CrystalSwitch:
        {
            const float half = 50.0f;

            b.min = { pos.x - half, pos.y, pos.z - half };
            b.max = { pos.x + half, pos.y + 200.0f, pos.z + half };

            break;
        }
    }

    return b;
}

inline bool HasActivator(uint32_t mask, Activator a) { return (mask & (uint32_t)a) != 0; }

bool IsSwitchPressed(const SwitchTile& st, const Player& player, const std::vector<Box>& boxes)
{
    // Player
    if (HasActivator(st.activators, Act_Player)) {
        if (CheckCollisionBoxSphere(st.box, player.position, player.radius)){
            return true;
        }

    }

    // Boxes
    if (HasActivator(st.activators, Act_Box)) {
        for (const Box& b : boxes) {
            if (CheckCollisionBoxes(st.box, b.bounds)){
                return true;
            }

        }
    }
    //fireballs
    if (HasActivator(st.activators, Act_Fireball)) {
        for (Bullet& b : activeBullets) {
            if (CheckCollisionBoxSphere(st.box, b.position, b.radius) && b.type == BulletType::Fireball){
                Camera& camera = CameraSystem::Get().Active();
                b.Explode(camera);
                return true;
            }

        }
    }


    return false;
}

static KeyType KeyTypeFromLockType(LockType lt)
{
    switch (lt)
    {
        case LockType::Gold:     return KeyType::Gold;
        case LockType::Silver:   return KeyType::Silver;
        case LockType::Skeleton: return KeyType::Skeleton;
        case LockType::Event:    return KeyType::Event;
        default:                 return KeyType::None; // or a sentinel
    }
}


void DeactivateSwitch(const SwitchTile& st)
{
    const KeyType key = KeyTypeFromLockType(st.lockType);

    if (st.controlsElevators)
    {
        elevatorsRaised = false;
        elevatorActivationTimer = elevatorActivationDelay;
        SoundManager::GetInstance().Play("floorSwitchUnpress");
        return;
    }

    if (st.bridgeID > 0)
    {
        for (Bridge& bridge : bridges)
        {
            if (bridge.id == st.bridgeID)
            {
                SetBridgeActivated(bridge, false);
            }
        }

        SoundManager::GetInstance().Play("floorSwitchUnpress");
        return;
    }

    if (key == KeyType::None) return;

    for (int i = 0; i < (int)doors.size(); ++i)
    {
        Door& door = doors[i];
        if (door.requiredKey != key) continue;
        SoundManager::GetInstance().Play("floorSwitchUnpress");
        ScheduleDoorAction(i, false, true); // false for close door, true for relock door. 
    }

}



void ActivateSwitch(const SwitchTile& st)
{
    // Unmarked crystal controls all elevators
    if (st.controlsElevators)
    {
        elevatorsRaised = true;
        elevatorActivationTimer = elevatorActivationDelay;
        SoundManager::GetInstance().Play("floorSwitch");
        return;
    }

    if (st.bridgeID > 0)
    {
        for (Bridge& bridge : bridges)
        {
            if (bridge.id == st.bridgeID)
            {
                SetBridgeActivated(bridge, true);
            }
        }

        SoundManager::GetInstance().Play("floorSwitch");
        return;
    }
    // if (st.bridgeIndex >= 0 &&
    //     st.bridgeIndex < static_cast<int>(bridges.size()))
    // {
    //     SetBridgeActivated(bridges[st.bridgeIndex], true);
    //     SoundManager::GetInstance().Play("floorSwitch");
    //     return;
    // }


    auto UnlockDoors = [&](KeyType key)
    {
        for (int i = 0; i < (int)doors.size(); ++i)
        {
            Door& door = doors[i];
            if (door.requiredKey != key) continue;

        //std::string sn = open ? "floorSwitch" : "floorSwitchUnpress";
        SoundManager::GetInstance().Play("floorSwitch");

            ScheduleDoorAction(i, true);
        }


    };

    switch (st.lockType)
    {
        case LockType::Gold:     UnlockDoors(KeyType::Gold); break;
        case LockType::Silver:   UnlockDoors(KeyType::Silver); break;
        case LockType::Skeleton: UnlockDoors(KeyType::Skeleton); break;
        case LockType::Event:    UnlockDoors(KeyType::Event); break;
        default: break;
    }
}

static LockType LockTypeFromSwitchNeighborCount(int n)
{
    if (n <= 0) return LockType::Gold;
    if (n == 1) return LockType::Silver;
    if (n == 2) return LockType::Skeleton;
    return LockType::Event; // 3 or 4
}

void GenerateSwitches(float baseY)
{
    switches.clear();

    elevatorsRaised = false;
    elevatorsControlledBySwitch = false;
    elevatorActivationTimer = 0.0f;

    const Color cSwitch      = ColorOf(Code::Switch);     // anchor pixel
    const Color cSwitchID    = ColorOf(Code::switchID);   // lock markers
    const Color cSwitchFire  = ColorOf(Code::SwitchFire); // kind marker
    const Color cSwitchInvis = ColorOf(Code::SwitchInvis);// kind marker

    const Color cCrystalSwitch = ColorOf(Code::CrystalSwitch); //Crystal switch marker

    const Color cBridgeID = ColorOf(Code::BridgeID); //bridge marker

    for (int y = 0; y < dungeonHeight; y++)
    {
        for (int x = 0; x < dungeonWidth; x++)
        {
            Color current = dungeonPixels[y * dungeonWidth + x];
            //if (!EqualsRGB(current, cSwitch)) continue;
            bool isCrystal = EqualsRGB(current, cCrystalSwitch);

            if (!EqualsRGB(current, cSwitch) && !isCrystal){
                continue;
            }

            const int bridgeID = GetBridgeID(
                dungeonPixels, dungeonWidth, dungeonHeight, x, y, cBridgeID
            );


            // const int bridgeCount = CountOrthogonalNeighborsWithColor(
            //     dungeonPixels, dungeonWidth, dungeonHeight, x, y, cBridgeID
            // );

            // ---- decode lock routing ----
            const int idCount = CountOrthogonalNeighborsWithColor(
                dungeonPixels, dungeonWidth, dungeonHeight, x, y, cSwitchID
            );

            // ---- decode kind (default FloorPlate) ----

            SwitchKind kind = SwitchKind::FloorPlate;

            if (isCrystal)
                kind = SwitchKind::CrystalSwitch;
            else if (HasOrthogonalNeighborWithColor(
                dungeonPixels, dungeonWidth, dungeonHeight, x, y, cSwitchFire))
                kind = SwitchKind::FireballTarget;
            else if (HasOrthogonalNeighborWithColor(
                dungeonPixels, dungeonWidth, dungeonHeight, x, y, cSwitchInvis))
                kind = SwitchKind::InvisibleTrigger;


            SwitchTile st = {};
            st.position = GetDungeonWorldPos(x, y, tileSize, baseY);

            if (bridgeID > 0)
            {
                st.bridgeID = bridgeID;
                st.bridgeIndex = -1;
                st.lockType = LockType::None;
            }
            else if (isCrystal && idCount == 0)
            {
                // Unmarked crystal controls all elevators
                st.controlsElevators = true;
                st.bridgeID = 0;
                st.bridgeIndex = -1;
                st.lockType = LockType::None;

                elevatorsControlledBySwitch = true;
            }
            else
            {
                st.bridgeID = 0;
                st.bridgeIndex = -1;
                st.lockType = LockTypeFromSwitchNeighborCount(idCount);
            }

            st.kind = kind;


            // ---- per-kind defaults ----
            switch (st.kind)
            {
                case SwitchKind::FloorPlate:
                    st.mode       = TriggerMode::WhileHeld;
                    st.activators = Act_Player | Act_Box;
                    st.triggered  = false;
                    st.isPressed  = false;
                    break;

                case SwitchKind::InvisibleTrigger:
                    st.mode       = TriggerMode::OnEnter;
                    st.activators = Act_Player;      // match your old invisible switch behavior
                    st.triggered  = false;
                    st.isPressed  = false;
                    break;

                case SwitchKind::FireballTarget:
                    st.mode       = TriggerMode::OnEnter; // almost always what you want
                    st.activators = Act_Fireball;
                    st.triggered  = false;
                    st.isPressed  = false;
                    break;

                // Add this one
                case SwitchKind::CrystalSwitch:
                    st.mode       = TriggerMode::OnEnter;
                    st.activators = Act_Lightning;
                    st.triggered  = false;
                    st.isPressed  = false;
                    break;
            }

            // ---- collider shape depends on kind ----
            st.box = MakeSwitchBox(st.position, st.kind, tileSize);

            TraceLog(LOG_INFO,
                "Switch at (%i, %i) | Bridge ID: %i | Kind: %i",
                x, y,
                st.bridgeID,
                static_cast<int>(st.kind));

            switches.push_back(st);
        }
    }
}