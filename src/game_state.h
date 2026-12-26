#pragma once

#include <string>

enum class GameModeKind {
    Unknown,
    MainMenu,
    Safehouse,
    MyCars,
    CarLot,
    CarSelect,
    CustomizationShop,
    Backroom,
    ChallengeSeriesMenu,
    QuickRaceMenu,
    QuickPlayMenu,
    CustomRaceMenu,
    WorldMap,
    FreeRoam,
    Pursuit,
    Race,
    ChallengeSeries,
    Paused
};

struct GameSnapshot {
    GameModeKind mode = GameModeKind::Unknown;
    std::string  eventType;
    std::string  eventName;
    std::string  districtName;
    std::string  vehicleName;
    int          currentLap = 0;
    int          totalLaps = 0;
    int          heatLevel = 0;
    bool         inPursuit = false;
    bool         isCareer = false;
};

namespace GameState {

void Init();
void Shutdown();

/// Reads the current NFS Most Wanted (2005) v1.3 state into `out`.
void Read(GameSnapshot& out);

} // namespace GameState
