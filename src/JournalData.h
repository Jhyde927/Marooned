#pragma once

#include <string>
#include <vector>
#include "raylib.h"

namespace JournalData
{

    enum class JournalEntryID
    {
        WashedAshore     = 0,
        MetHermit        = 1,
        FoundRuins       = 2,
        FoundBlunderbuss = 3,
        DeeperStill      = 4,
        FoundHarpoon     = 5, //unlocked in shop
        ShopLevel        = 6,
        Resurface        = 7, //found raft body
        DoubleShot       = 8,
        RaftMast         = 9,
        River            = 10,
        FoundStaff       = 11,
        FoundIce         = 12,
        FoundMissile     = 13, 
        RaftSail         = 14,
    

        Count            = 15
    };

    enum class CreatureEntryID
    {
        Raptor      = 0,
        Skeleton    = 1,
        Pirate      = 2,
        Bat         = 3,
        Zombie      = 4,
        BloatBat    = 5,
        Spider      = 6,
        GiantSpider = 7,
        Wizard      = 8,
        Bug         = 9,
        Dactyl      = 10,
        Trex        = 11,
        bossMob     = 12,
        kraken      = 13, 

        Count       = 14
    };

    struct JournalEntry
    {
        JournalEntryID id;
        std::string title;
        std::string body;
    };

    struct CreatureEntry
    {
        CreatureEntryID id;

        std::string name;
        std::string description;
        std::string behavior;

        // ResourceManager texture name or path.
        std::string textureName;

        int frameWidth;
        int frameHeight;

        float imageScale = 1.0f;

    };


    std::vector<const CreatureEntry*> GetDiscoveredCreatureEntries();
    std::vector<const JournalEntry*> GetDiscoveredJournalEntries();

    const std::vector<JournalEntry>& GetJournalEntries();
    const std::vector<CreatureEntry>& GetCreatureEntries();

    const JournalEntry* GetJournalEntry(JournalEntryID id);
    const CreatureEntry* GetCreatureEntry(CreatureEntryID id);

    

    namespace Progress
    {
        void Clear();
        bool HasNewEntry();
        void MarkEntriesSeen();

        void UnlockAll();
        bool DiscoverJournalEntry(JournalEntryID id);
        bool IsJournalEntryDiscovered(JournalEntryID id);

        bool DiscoverCreature(CreatureEntryID id);
        bool IsCreatureDiscovered(CreatureEntryID id);
        const CreatureEntry* GetLastDiscoveredCreature();


  
    }

    
}