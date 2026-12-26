#include "rpc_manager.h"

#include <discord_rpc.h>

#include <ctime>
#include <cstring>
#include <string>

namespace {

// Replace with your Discord Developer Portal Application Client ID
constexpr const char* kDiscordClientId = "1586064483414183979";

bool        g_initialized   = false;
std::string g_lastDetails;
std::string g_lastState;
std::string g_lastSmallKey;
std::string g_lastSmallText;
GameModeKind g_lastMode     = GameModeKind::Unknown;
std::string g_lastEvent;
int64_t     g_startTime     = 0;

void FormatPresence(const GameSnapshot& snap,
                    std::string& details,
                    std::string& state,
                    std::string& smallKey,
                    std::string& smallText)
{
    switch (snap.mode) {
    case GameModeKind::Safehouse:
        details = "In Safehouse";
        state = snap.vehicleName.empty() ? "Managing Career" : snap.vehicleName;
        smallKey = "mode_safehouse";
        smallText = "Safehouse";
        break;

    case GameModeKind::MyCars:
        details = "In My Cars";
        state = snap.vehicleName.empty() ? "Browsing My Cars" : snap.vehicleName;
        smallKey = "mode_mycars";
        smallText = "My Cars";
        break;

    case GameModeKind::CarLot:
        details = "In Car Lot";
        state = snap.vehicleName.empty() ? "Browsing Car Lot" : snap.vehicleName;
        smallKey = "mode_carlot";
        smallText = "Car Lot";
        break;

    case GameModeKind::CarSelect:
        details = "In Car Select";
        state = snap.vehicleName.empty() ? "Selecting Vehicle" : snap.vehicleName;
        smallKey = "mode_race";
        smallText = "Car Select";
        break;

    case GameModeKind::CustomizationShop:
        details = "In Customization Shop";
        state = snap.vehicleName.empty() ? "Customizing Vehicle" : snap.vehicleName;
        smallKey = snap.isCareer ? "mode_customizeshop" : "mode_mycars";
        smallText = "Customization Shop";
        break;

    case GameModeKind::Backroom:
        details = "In Backroom";
        state = snap.vehicleName.empty() ? "Customizing Vehicle" : snap.vehicleName;
        smallKey = snap.isCareer ? "mode_customizeshop" : "mode_mycars";
        smallText = "Backroom";
        break;

    case GameModeKind::ChallengeSeriesMenu:
        details = "In Challenge Series";
        state = snap.vehicleName.empty() ? "Selecting Challenge" : snap.vehicleName;
        smallKey = "mode_challenge";
        smallText = "Challenge Series";
        break;

    case GameModeKind::QuickRaceMenu:
        details = "In Quick Race";
        state = snap.vehicleName.empty() ? "Selecting Mode" : snap.vehicleName;
        smallKey = "mode_race";
        smallText = "Quick Race";
        break;

    case GameModeKind::QuickPlayMenu:
        details = "In Quick Play";
        state = snap.vehicleName.empty() ? "Preparing Race" : snap.vehicleName;
        smallKey = "mode_race";
        smallText = "Quick Play";
        break;

    case GameModeKind::CustomRaceMenu:
        details = "In Custom Race";
        state = snap.vehicleName.empty() ? "Selecting Event" : snap.vehicleName;
        smallKey = "mode_race";
        smallText = "Custom Race";
        break;

    case GameModeKind::WorldMap:
        details = "Viewing World Map";
        state = snap.vehicleName.empty() ? "Rockport" : snap.vehicleName;
        smallKey = "mode_freeroam";
        smallText = "World Map";
        break;

    case GameModeKind::FreeRoam:
        details = snap.districtName.empty()
            ? "Free Roam - Rockport"
            : ("Free Roam - " + snap.districtName);
        state = snap.vehicleName.empty() ? "Cruising" : snap.vehicleName;
        smallKey = "mode_freeroam";
        smallText = "Free Roam";
        break;

    case GameModeKind::Pursuit: {
        const int displayHeat = snap.heatLevel > 0 ? snap.heatLevel : 1;
        details = "In Pursuit - Heat Level " + std::to_string(displayHeat);
        if (!snap.districtName.empty())
            details += " (" + snap.districtName + ")";
        state = snap.vehicleName.empty() ? "Evading Police" : snap.vehicleName;
        smallKey = (displayHeat <= 10) ? ("heat_" + std::to_string(displayHeat)) : "heat_max";
        smallText = "Heat Level " + std::to_string(displayHeat);
        break;
    }

    case GameModeKind::Race:
        details = snap.eventType;
        if (!snap.eventName.empty())
            details += ": " + snap.eventName;
        state = snap.vehicleName.empty() ? "Need for Speed: Most Wanted" : snap.vehicleName;
        if (snap.totalLaps > 1 && snap.currentLap > 0)
            state += " | Lap " + std::to_string(snap.currentLap) + "/" + std::to_string(snap.totalLaps);
        if (snap.eventType == "Drag")
            smallKey = "race_drag";
        else if (snap.eventType == "Lap Knockout")
            smallKey = "race_knockout";
        else if (snap.eventType == "Sprint")
            smallKey = "race_sprint";
        else if (snap.eventType == "Circuit")
            smallKey = "race_circuit";
        else if (snap.eventType == "Tollbooth")
            smallKey = "race_tollbooth";
        else if (snap.eventType == "Speedtrap")
            smallKey = "race_speedtrap";
        else
            smallKey = "mode_race";
        smallText = snap.eventType;
        break;

    case GameModeKind::ChallengeSeries:
        details = "Challenge Series";
        if (!snap.eventName.empty())
            details += ": " + snap.eventName;
        state = snap.vehicleName.empty() ? "Need for Speed: Most Wanted" : snap.vehicleName;
        smallKey = "mode_challenge";
        smallText = "Challenge Series";
        break;

    case GameModeKind::Paused:
        details = "Game Paused";
        state = snap.vehicleName.empty() ? "Need for Speed: Most Wanted" : snap.vehicleName;
        smallKey = "mode_paused";
        smallText = "Paused";
        break;

    case GameModeKind::MainMenu:
    default:
        details = "In Main Menu";
        state = snap.vehicleName.empty() ? "Need for Speed: Most Wanted" : snap.vehicleName;
        smallKey = "main_menu";
        smallText = "Main Menu";
        break;
    }
}

} // namespace

namespace RpcManager {

void Init()
{
    if (g_initialized)
        return;

    DiscordEventHandlers handlers{};
    Discord_Initialize(kDiscordClientId, &handlers, 1, nullptr);
    g_startTime = static_cast<int64_t>(std::time(nullptr));
    g_initialized = true;
}

void Update(const GameSnapshot& snap)
{
    if (!g_initialized)
        return;

    std::string details;
    std::string state;
    std::string smallKey;
    std::string smallText;
    FormatPresence(snap, details, state, smallKey, smallText);

    if (snap.mode != g_lastMode || snap.eventName != g_lastEvent) {
        g_startTime = static_cast<int64_t>(std::time(nullptr));
        g_lastMode = snap.mode;
        g_lastEvent = snap.eventName;
    }

    if (details == g_lastDetails &&
        state == g_lastState &&
        smallKey == g_lastSmallKey &&
        smallText == g_lastSmallText) {
        return;
    }

    g_lastDetails = details;
    g_lastState = state;
    g_lastSmallKey = smallKey;
    g_lastSmallText = smallText;

    DiscordRichPresence presence{};
    presence.details = g_lastDetails.c_str();
    presence.state = g_lastState.c_str();
    presence.startTimestamp = g_startTime;
    presence.largeImageKey = "nfsmw_logo";
    presence.largeImageText = "Need for Speed: Most Wanted (2005)";
    if (!g_lastSmallKey.empty()) {
        presence.smallImageKey = g_lastSmallKey.c_str();
        presence.smallImageText = g_lastSmallText.c_str();
    }

    Discord_UpdatePresence(&presence);
}

void Tick()
{
    if (g_initialized)
        Discord_RunCallbacks();
}

void Shutdown()
{
    if (!g_initialized)
        return;

    Discord_ClearPresence();
    Discord_Shutdown();
    g_initialized = false;
}

} // namespace RpcManager
