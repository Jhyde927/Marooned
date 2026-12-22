#include "collectableWeapon.h"
#include "player.h"
#include "world.h"
#include "sound_manager.h"

CollectableWeapon::CollectableWeapon(WeaponType type, Vector3 position, Model model)
    : type(type), position(position), model(model), rotationY(0.0f), isCollected(false) {}

void CollectableWeapon::Update(float deltaTime) {
    rotationY += 45.0f * deltaTime;
    if (rotationY >= 360.0f) rotationY -= 360.0f;
}

void CollectableWeapon::Draw() {
    if (isCollected) return;
    Vector3 scale = {1, 1, 1};
    if (type == WeaponType::Blunderbuss) scale = {2, 2, 2};
        
    Vector3 drawPos = position;
    drawPos.y += sin(GetTime() * 2.0f) * 2.0f; // Hover effect
    DrawModelEx(model, drawPos, {0, 1, 0}, rotationY, scale, WHITE);
}

bool CollectableWeapon::CheckPickup(Player& player, float pickupRadius) {
    if (isCollected) return false;
    if (Vector3Distance(player.position, position) < pickupRadius) {
        isCollected = true;
        return true;
    }
    return false;
}

void UpdateCollectableWeapons(float deltaTime){
    for (CollectableWeapon& cw : worldWeapons){
        cw.Update(deltaTime);

        if (cw.CheckPickup(player)) { 

            if (cw.type == WeaponType::MagicStaff)
            {
                hasStaff = true;
                hasLightning = true;

                magicStaff.magicType = MagicType::ChainLightning;
                player.activeWeapon = WeaponType::MagicStaff;
                magicStaff.equipDip = 50;
                SoundManager::GetInstance().Play("lightning");


                JournalData::Progress::DiscoverJournalEntry(
                    JournalData::JournalEntryID::FoundStaff);
            }
            else if (cw.type == WeaponType::Crossbow){
                hasCrossbow = true;
                SoundManager::GetInstance().Play("crossbowReload");

            }else if (cw.type == WeaponType::Blunderbuss){
                hasBlunderbuss = true;
                SoundManager::GetInstance().Play("reload");

                JournalData::Progress::DiscoverJournalEntry(
                    JournalData::JournalEntryID::FoundBlunderbuss
                );
            }

            if (player.activeWeapon == WeaponType::None) {
    
                player.activeWeapon = cw.type;
                player.currentWeaponIndex = 0;
                
            }else{
            
                player.activeWeapon = cw.type;
            }
        }
    }
}

void DrawCollectableWeapons(){
    for (CollectableWeapon& cw : worldWeapons){
        cw.Draw();
    }
}
