#pragma once

#include <vector>
#include <string>
class Character;

namespace ShopPortals
{
    void SetShopExitLevel(int destinationLevelIndex);
    int GetShopExitLevel();
    void ResetForLevelLoad();
    void OnDungeon3ZombiesSpawned();
    void Update(const std::vector<Character*>& enemyPtrs);
}