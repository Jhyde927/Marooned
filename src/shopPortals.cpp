#include "shopPortals.h"

#include "character.h"
#include "portal.h"
#include "world.h"


namespace
{
    bool dungeon3ZombiesSpawned = false;
    bool dungeon3ShopPortalSpawned = false;

    int shopExitLevelIndex = 0; // Middle Island
}

namespace ShopPortals
{

    void SetShopExitLevel(int destinationLevelIndex)
    {
        shopExitLevelIndex = destinationLevelIndex;
    }

    int GetShopExitLevel()
    {
        return shopExitLevelIndex;
    }

    void ResetForLevelLoad()
    {
        dungeon3ZombiesSpawned = false;
        dungeon3ShopPortalSpawned = false;
    }

    void OnDungeon3ZombiesSpawned()
    {
        dungeon3ZombiesSpawned = true;
    }

    void Update(const std::vector<Character*>& enemyPtrs)
    {
        if (!CurrentLevelIs("Dungeon3") || !dungeon3ZombiesSpawned || dungeon3ShopPortalSpawned) //return if not dungeon3. put other portals above this.
        {
            return;
        }

        for (const Character* enemy : enemyPtrs)
        {
            if (enemy && enemy->type == CharacterType::Zombie && !enemy->isDead)
            {
                return;
            }
        }

        PortalSystem::AddExitPortal("Dungeon3");
        dungeon3ShopPortalSpawned = true;

    }
}