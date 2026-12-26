#include "game_state.h"
#include "vehicle_names.h"

#include <MinHook.h>
#include <windows.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <initializer_list>

namespace {

// Verified speed.exe v1.3 addresses (see IDA_Findings.md)
constexpr std::uintptr_t kAddr_TheGameFlowManager     = 0x925E90;
constexpr std::uintptr_t kAddr_FEDatabase             = 0x91CF90;
constexpr std::uintptr_t kAddr_cFEng_mInstance        = 0x91CADC;
constexpr std::uintptr_t kAddr_GRaceStatus_fObj       = 0x91E000;
constexpr std::uintptr_t kAddr_LocalPlayerListBegin   = 0x92D87C;
constexpr std::uintptr_t kAddr_LocalPlayerListSize    = 0x92D884;
constexpr std::uintptr_t kAddr_TheTrackPathManager    = 0x9AA540;
constexpr std::uintptr_t kAddr_IVehicle_IHandle       = 0x004040E0;
constexpr std::uintptr_t kAddr_IPerpetrator_GetIHandle = 0x004037E0;

constexpr std::uintptr_t kAddr_IsPackagePushed        = 0x516B50;
constexpr std::uintptr_t kAddr_IsGamePaused         = 0x64B680;
constexpr std::uintptr_t kAddr_CustomizeIsInBackRoom  = 0x575B00;
constexpr std::uintptr_t kAddr_GetCarRecordByHandle   = 0x56ECC0;
constexpr std::uintptr_t kAddr_GarageGetInstance      = 0x7A1FA0;
constexpr std::uintptr_t kAddr_IList_Find             = 0x5D59F0;
constexpr std::uintptr_t kAddr_GetRaceType            = 0x5FAA20;
constexpr std::uintptr_t kAddr_GetNumLaps             = 0x5FBA00;
constexpr std::uintptr_t kAddr_GetEventID             = 0x5FBA70;
constexpr std::uintptr_t kAddr_CalcLanguageHash       = 0x56E560;
constexpr std::uintptr_t kAddr_GetRacerInfo           = 0x5E8B20;
constexpr std::uintptr_t kAddr_GetTranslatedString    = 0x56BC60;
constexpr std::uintptr_t kAddr_UpdateDistrict         = 0x6EE360;

using UpdateDistrict_t = int(__thiscall*)(void*);
UpdateDistrict_t          g_origUpdateDistrict = nullptr;
std::atomic<unsigned int> g_districtHash{ 0 };
bool                      g_hooksInstalled = false;

int __fastcall Hook_UpdateDistrict(void* hud, void* /*edx*/)
{
    const int result = g_origUpdateDistrict(hud);
    if (hud) {
        const unsigned int hash = *reinterpret_cast<unsigned int*>(static_cast<std::uint8_t*>(hud) + 0x70);
        g_districtHash.store(hash, std::memory_order_relaxed);
    }
    return result;
}

constexpr int kGameFlow_FrontEnd = 3;
constexpr int kGameFlow_InGame   = 6;

const char* RaceTypeToString(int raceType)
{
    switch (raceType) {
    case 0:  return "Sprint";
    case 1:  return "Circuit";
    case 2:  return "Drag";
    case 3:  return "Lap Knockout";
    case 4:  return "Tollbooth";
    case 5:  return "Speedtrap";
    case 6:  return "Checkpoint";
    case 7:  return "Cashgrab";
    case 8:  return "Challenge Series";
    case 9:  return "Speedtrap";
    case 10: return "Milestone";
    default: return "Race";
    }
}

bool IsPackagePushed(const char* pkgName)
{
    void* feng = *reinterpret_cast<void**>(kAddr_cFEng_mInstance);
    if (!feng)
        return false;

    using IsPackagePushed_t = bool(__thiscall*)(void*, const char*);
    return reinterpret_cast<IsPackagePushed_t>(kAddr_IsPackagePushed)(feng, pkgName);
}

std::string ReadCareerVehicle()
{
    void* feDb = *reinterpret_cast<void**>(kAddr_FEDatabase);
    if (!feDb)
        return {};

    // CurrentUserProfiles[0] at FEDatabase + 0x10
    auto* profile = *reinterpret_cast<std::uint8_t**>(static_cast<std::uint8_t*>(feDb) + 0x10);
    if (!profile)
        return {};

    // CareerSettings::CurrentCar at profile + 0xA8
    const unsigned int currentCarHandle = *reinterpret_cast<unsigned int*>(profile + 0xA8);
    if (!currentCarHandle)
        return {};

    // FEPlayerCarDB at profile + 0x414
    void* carDb = profile + 0x414;
    using GetCarRecordByHandle_t = std::uint8_t*(__thiscall*)(void*, unsigned int);
    auto* record = reinterpret_cast<GetCarRecordByHandle_t>(kAddr_GetCarRecordByHandle)(carDb, currentCarHandle);
    if (!record)
        return {};

    // Try FECarRecord::GetNameHash() first (reads CARNAME_<Manufacturer>_<Model> from Languages\*.bin)
    using GetNameHash_t = unsigned int(__thiscall*)(void*);
    const unsigned int nameHash = reinterpret_cast<GetNameHash_t>(VehicleNames::kAddr_FECarRecordGetNameHash)(record);
    if (nameHash && nameHash != VehicleNames::kDefaultStringErrorHash) {
        using GetLocalizedString_t = const char*(__cdecl*)(unsigned int);
        const char* loc = reinterpret_cast<GetLocalizedString_t>(VehicleNames::kAddr_GetLocalizedString)(nameHash);
        if (loc && loc[0])
            return std::string(loc);
    }

    // FECarRecord::FEKey at +0x04, FECarRecord::VehicleKey at +0x08
    const unsigned int feKey = *reinterpret_cast<unsigned int*>(record + 0x04);
    const unsigned int vehicleKey = *reinterpret_cast<unsigned int*>(record + 0x08);
    return VehicleNames::ResolveByCarTypeHash(feKey, vehicleKey);
}

void* GetLocalPlayer()
{
    const int count = *reinterpret_cast<int*>(kAddr_LocalPlayerListSize);
    if (count <= 0)
        return nullptr;

    void** listBegin = *reinterpret_cast<void***>(kAddr_LocalPlayerListBegin);
    if (!listBegin)
        return nullptr;

    return *listBegin;
}

std::string ReadDistrictName()
{
    const unsigned int langHash = g_districtHash.load(std::memory_order_relaxed);
    if (!langHash)
        return {};

    using DoesStringExist_t = bool(__cdecl*)(unsigned int);
    using GetTranslatedString_t = const char*(__cdecl*)(unsigned int);
    if (!reinterpret_cast<DoesStringExist_t>(VehicleNames::kAddr_DoesStringExist)(langHash))
        return {};

    const char* name = reinterpret_cast<GetTranslatedString_t>(kAddr_GetTranslatedString)(langHash);
    return (name && name[0]) ? std::string(name) : std::string{};
}

std::string ReadGaragePreviewVehicle()
{
    using GetInstance_t = std::uint8_t*(__cdecl*)();
    auto* garage = reinterpret_cast<GetInstance_t>(kAddr_GarageGetInstance)();
    if (!garage)
        return {};

    // GarageMainScreen::mCarLoader at +0x2C (this[11])
    auto* carLoader = *reinterpret_cast<std::uint8_t**>(garage + 0x2C);
    if (!carLoader || !*(carLoader + 1569))
        return {};

    const int carType = *reinterpret_cast<int*>(carLoader + 784);
    const char* name = VehicleNames::ResolveByCarTypeIndex(carType);
    return name ? std::string(name) : std::string{};
}

bool IsAnyPackagePushed(std::initializer_list<const char*> pkgs)
{
    for (const char* pkg : pkgs) {
        if (IsPackagePushed(pkg))
            return true;
    }
    return false;
}

void ReadInGameSEH(GameSnapshot& out)
{
    void* localPlayer = GetLocalPlayer();
    if (!localPlayer)
        return;

    // IPlayer::GetSimable() is vtable slot 1 (+0x04)
    auto** playerVtbl = *reinterpret_cast<void***>(localPlayer);
    if (!playerVtbl)
        return;

    using GetPlayerSimable_t = void*(__thiscall*)(void*);
    void* simable = reinterpret_cast<GetPlayerSimable_t>(playerVtbl[1])(localPlayer);
    if (!simable)
        return;

    // Query IVehicle* from ISimable's interface list (at +0x04)
    void* ifaceList = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(simable) + 0x04);
    if (ifaceList) {
        using IListFind_t = void*(__thiscall*)(void*, void*);
        void* vehicle = reinterpret_cast<IListFind_t>(kAddr_IList_Find)(
            ifaceList, reinterpret_cast<void*>(kAddr_IVehicle_IHandle));

        if (vehicle) {
            auto** vehVtbl = *reinterpret_cast<void***>(vehicle);

            // Try IVehicle::GetVehicleKey() at vtable slot 20 first (exact pvehicle VLT hash)
            using GetVehicleKey_t = std::uint32_t(__thiscall*)(void*);
            const std::uint32_t vehicleKey = reinterpret_cast<GetVehicleKey_t>(vehVtbl[20])(vehicle);
            out.vehicleName = VehicleNames::ResolveByVehicleKey(vehicleKey);

            // Fall back to IVehicle::GetCarType() at vtable slot 15 (+0x3C) for cops/traffic/etc.
            if (out.vehicleName.empty()) {
                using GetCarType_t = int(__thiscall*)(void*);
                const int carType = reinterpret_cast<GetCarType_t>(vehVtbl[15])(vehicle);
                if (const char* carName = VehicleNames::ResolveByCarTypeIndex(carType))
                    out.vehicleName = carName;
            }

            // IVehicle::GetVehicleAI() at vtable +0xAC (slot 43) -> IVehicleAI::GetPursuit() at slot 40
            using GetVehicleAI_t = void*(__thiscall*)(void*);
            void* vehicleAI = reinterpret_cast<GetVehicleAI_t>(vehVtbl[43])(vehicle);
            if (vehicleAI) {
                auto** aiVtbl = *reinterpret_cast<void***>(vehicleAI);
                using GetPursuit_t = void*(__thiscall*)(void*);
                out.inPursuit = reinterpret_cast<GetPursuit_t>(aiVtbl[40])(vehicleAI) != nullptr;
            }
        }

        // Query IPerpetrator* from ISimable's interface list for GetHeat()
        using GetPerpHandle_t = void*(__cdecl*)();
        void* perpHandle = reinterpret_cast<GetPerpHandle_t>(kAddr_IPerpetrator_GetIHandle)();
        void* perp = perpHandle ? reinterpret_cast<IListFind_t>(kAddr_IList_Find)(ifaceList, perpHandle) : nullptr;
        if (perp) {
            auto** perpVtbl = *reinterpret_cast<void***>(perp);
            using GetHeat_t = float(__thiscall*)(void*);
            const float heat = reinterpret_cast<GetHeat_t>(perpVtbl[1])(perp);
            if (heat >= 1.0f)
                out.heatLevel = static_cast<int>(std::floor(heat));
        }
    }

    using IsGamePaused_t = bool(__cdecl*)();
    if (reinterpret_cast<IsGamePaused_t>(kAddr_IsGamePaused)()) {
        out.mode = GameModeKind::Paused;
        return;
    }

    // Check active race vs Free Roam via GRaceStatus::fObj
    auto* raceStatus = *reinterpret_cast<std::uint8_t**>(kAddr_GRaceStatus_fObj);
    const int isInRace = raceStatus ? *reinterpret_cast<int*>(raceStatus + 0x1960) : 0;
    void* activeRace = raceStatus ? *reinterpret_cast<void**>(raceStatus + 0x1968) : nullptr;

    if (isInRace == 1 && activeRace) {
        using GetRaceType_t = int(__thiscall*)(void*);
        using GetNumLaps_t = int(__thiscall*)(void*);
        using GetEventID_t = const char*(__thiscall*)(void*);
        using CalcLangHash_t = unsigned int(__cdecl*)(const char*, void*);
        using DoesStringExist_t = bool(__cdecl*)(unsigned int);
        using GetLocalizedString_t = const char*(__cdecl*)(unsigned int);

        const int raceType = reinterpret_cast<GetRaceType_t>(kAddr_GetRaceType)(activeRace);
        out.mode = (raceType == 8) ? GameModeKind::ChallengeSeries : GameModeKind::Race;
        out.eventType = RaceTypeToString(raceType);
        out.totalLaps = reinterpret_cast<GetNumLaps_t>(kAddr_GetNumLaps)(activeRace);

        // Try localized track name first, then fall back to EventID
        const unsigned int trackHash = reinterpret_cast<CalcLangHash_t>(kAddr_CalcLanguageHash)("TRACKNAME_", activeRace);
        if (reinterpret_cast<DoesStringExist_t>(VehicleNames::kAddr_DoesStringExist)(trackHash)) {
            const char* localized = reinterpret_cast<GetLocalizedString_t>(VehicleNames::kAddr_GetLocalizedString)(trackHash);
            if (localized && localized[0])
                out.eventName = localized;
        }
        if (out.eventName.empty()) {
            const char* eventId = reinterpret_cast<GetEventID_t>(kAddr_GetEventID)(activeRace);
            if (eventId && eventId[0])
                out.eventName = eventId;
        }

        // Current lap from GRacerInfo (reuse simable from IPlayer::GetSimable)
        using GetRacerInfo_t = std::uint8_t*(__thiscall*)(void*, void*);
        auto* racerInfo = reinterpret_cast<GetRacerInfo_t>(kAddr_GetRacerInfo)(raceStatus, simable);
        if (racerInfo)
            out.currentLap = *reinterpret_cast<int*>(racerInfo + 0x28) + 1;
    } else if (out.inPursuit) {
        out.mode = GameModeKind::Pursuit;
    } else {
        out.mode = GameModeKind::FreeRoam;
        out.districtName = ReadDistrictName();
    }
}

void ReadFrontEndSEH(GameSnapshot& out)
{
    out.vehicleName = ReadGaragePreviewVehicle();
    if (out.vehicleName.empty())
        out.vehicleName = ReadCareerVehicle();

    auto* feDb = *reinterpret_cast<std::uint8_t**>(kAddr_FEDatabase);
    const unsigned int feGameMode = feDb ? *reinterpret_cast<unsigned int*>(feDb + 0x12C) : 0;
    const bool isCareer = (feGameMode & 1u) != 0;
    const bool isQuickRace = (feGameMode & 4u) != 0;
    const bool isMyCars = (feGameMode & 0x20u) != 0;
    const bool isCustomRace = (feGameMode & 0x400u) != 0;
    out.isCareer = isCareer;

    if (IsAnyPackagePushed({
            "CustomizeMain.fng",
            "CustomizeCategory.fng", "CustomizeCategory_BACKROOM.fng",
            "CustomizeParts.fng", "CustomizeParts_BACKROOM.fng",
            "CustomizePerformance.fng", "CustomizePerformance_BACKROOM.fng",
            "Paint.fng", "Paint_BACKROOM.fng",
            "Rims.fng", "Rims_BACKROOM.fng",
            "Spoilers.fng", "Spoilers_BACKROOM.fng",
            "Decals.fng", "Decals_BACKROOM.fng",
            "Numbers.fng", "CustomHUD.fng", "CustomHUDColor.fng",
            "ShoppingCart.fng", "ShoppingCart_BACKROOM.fng",
            "CustomizeGenericTop.fng", "CustomizeGenericTop_BACKROOM.fng" })) {
        using IsInBackRoom_t = bool(__cdecl*)();
        const bool inBackroom = reinterpret_cast<IsInBackRoom_t>(kAddr_CustomizeIsInBackRoom)();
        out.mode = inBackroom ? GameModeKind::Backroom : GameModeKind::CustomizationShop;
    } else if (IsPackagePushed("MyCarsManager.fng")) {
        out.mode = GameModeKind::MyCars;
    } else if (IsPackagePushed("Car_Select.fng")) {
        if (isCareer)
            out.mode = GameModeKind::CarLot;
        else if (isMyCars)
            out.mode = GameModeKind::MyCars;
        else
            out.mode = GameModeKind::CarSelect;
    } else if (IsPackagePushed("ChallengeSeries.fng")) {
        out.mode = GameModeKind::ChallengeSeriesMenu;
    } else if (IsPackagePushed("Quick_Race_Brief.fng")) {
        out.mode = GameModeKind::QuickPlayMenu;
    } else if (IsAnyPackagePushed({ "Track_Select.fng", "Track_Options.fng", "ShoppingCart_QR.fng" }) ||
               (isCustomRace && IsPackagePushed("MainMenu_Sub.fng"))) {
        out.mode = GameModeKind::CustomRaceMenu;
    } else if (isQuickRace && IsPackagePushed("MainMenu_Sub.fng")) {
        out.mode = GameModeKind::QuickRaceMenu;
    } else if (IsPackagePushed("WorldMapMain.fng")) {
        out.mode = GameModeKind::WorldMap;
    } else if (IsAnyPackagePushed({
                   "SafehouseReputationOverview.fng", "SafehouseMarkers.fng",
                   "SafehouseRaceSheet.fng", "SafeHouseRaceSheet.fng",
                   "SafehouseBounty.fng", "SafeHouseBounty.fng",
                   "SafehouseMilestones.fng", "SafeHouseMilestones.fng",
                   "SafehouseRivalBio.fng", "SafeHouseRivalBio.fng",
                   "SafehouseRivalChallenge.fng", "SafeHouseRivalChallenge.fng" }) ||
               (isCareer && IsPackagePushed("MainMenu_Sub.fng"))) {
        out.mode = GameModeKind::Safehouse;
    } else {
        out.mode = GameModeKind::MainMenu;
    }
}

void ReadSafe(GameSnapshot& out)
{
    __try {
        const int gameFlow = *reinterpret_cast<int*>(kAddr_TheGameFlowManager);
        if (gameFlow == kGameFlow_InGame) {
            ReadInGameSEH(out);
        } else if (gameFlow == kGameFlow_FrontEnd) {
            ReadFrontEndSEH(out);
        } else {
            out.mode = GameModeKind::MainMenu;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // Ignore transient pointer states during loading screens or game exit
    }
}

} // namespace

namespace GameState {

void Init()
{
    VehicleNames::LoadGlobalAttribBins();

    if (g_hooksInstalled)
        return;

    if (MH_Initialize() == MH_OK) {
        if (MH_CreateHook(
                reinterpret_cast<void*>(kAddr_UpdateDistrict),
                reinterpret_cast<void*>(&Hook_UpdateDistrict),
                reinterpret_cast<void**>(&g_origUpdateDistrict)) == MH_OK) {
            MH_EnableHook(reinterpret_cast<void*>(kAddr_UpdateDistrict));
        }
        g_hooksInstalled = true;
    }
}

void Shutdown()
{
    if (!g_hooksInstalled)
        return;

    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();
    g_hooksInstalled = false;
}

void Read(GameSnapshot& out)
{
    out = GameSnapshot{};
    ReadSafe(out);
}

} // namespace GameState
