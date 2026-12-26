#pragma once

#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace VehicleNames {

inline constexpr std::uintptr_t kAddr_CarTypeInfoArray       = 0x9B09D8;
inline constexpr std::size_t    kCarTypeInfoSize             = 208;
inline constexpr std::size_t    kMaxCarTypes                 = 1024;
inline constexpr std::uintptr_t kAddr_GetCarTypeInfoFromHash = 0x739940;
inline constexpr std::uintptr_t kAddr_FEHashUpper            = 0x5AF1C0;
inline constexpr std::uintptr_t kAddr_DoesStringExist        = 0x56BC00;
inline constexpr std::uintptr_t kAddr_GetLocalizedString     = 0x56BC10;
inline constexpr std::uintptr_t kAddr_FECarRecordGetNameHash = 0x591160;
inline constexpr unsigned int   kDefaultStringErrorHash      = 0x9BB9CCC3u;

inline constexpr std::uintptr_t kAddr_AttribDatabase         = 0x0090DCBC;
inline constexpr std::uintptr_t kAddr_AttribGetClass         = 0x00455BC0;
inline constexpr std::uintptr_t kAddr_AttribGetFirstColl     = 0x00456B00;
inline constexpr std::uintptr_t kAddr_AttribGetNextColl      = 0x00456B20;
inline constexpr std::uintptr_t kAddr_AttribGetColl          = 0x00455960;
inline constexpr std::uintptr_t kAddr_AttribGetAttrPtr       = 0x00454810;
inline constexpr std::uint32_t  kClassKey_Frontend           = 0x85885722u;
inline constexpr std::uint32_t  kClassKey_PVehicle           = 0x4A97EC8Fu;
inline constexpr std::uint32_t  kFieldHash_Frontend          = 0x85885722u;
inline constexpr std::uint32_t  kFieldHash_Manufacturer      = 0xBAF4AB4Cu;

inline std::mutex                                    g_vltMutex;
inline std::unordered_map<std::uint32_t, std::string> g_vltDict;
inline std::unordered_map<std::uint32_t, std::string> g_frontendCarNames;
inline bool                                          g_frontendMapBuilt = false;

/// Black Box engine VLT32 string hash.
inline std::uint32_t VltHash32(const std::string& s)
{
    if (s.empty())
        return 0;

    const auto* arr = reinterpret_cast<const std::uint8_t*>(s.data());
    const std::size_t length = s.length();

    std::uint32_t a = 0x9E3779B9;
    std::uint32_t b = 0x9E3779B9;
    std::uint32_t c = 0xABCDEF00;

    std::size_t v1 = 0;
    std::size_t v2 = length;

    while (v2 >= 12) {
        a += *reinterpret_cast<const std::uint32_t*>(arr + v1);
        b += *reinterpret_cast<const std::uint32_t*>(arr + v1 + 4);
        c += *reinterpret_cast<const std::uint32_t*>(arr + v1 + 8);

        a = (c >> 13) ^ (a - b - c);
        b = (a << 8) ^ (b - c - a);
        c = (b >> 13) ^ (c - a - b);
        a = (c >> 12) ^ (a - b - c);
        b = (a << 16) ^ (b - c - a);
        c = (b >> 5) ^ (c - a - b);
        a = (c >> 3) ^ (a - b - c);
        b = (a << 10) ^ (b - c - a);
        c = (b >> 15) ^ (c - a - b);

        v1 += 12;
        v2 -= 12;
    }

    c += static_cast<std::uint32_t>(length);

    switch (v2) {
    case 11: c += static_cast<std::uint32_t>(arr[v1 + 10]) << 24; [[fallthrough]];
    case 10: c += static_cast<std::uint32_t>(arr[v1 + 9]) << 16;  [[fallthrough]];
    case 9:  c += static_cast<std::uint32_t>(arr[v1 + 8]) << 8;   [[fallthrough]];
    case 8:  b += static_cast<std::uint32_t>(arr[v1 + 7]) << 24;  [[fallthrough]];
    case 7:  b += static_cast<std::uint32_t>(arr[v1 + 6]) << 16;  [[fallthrough]];
    case 6:  b += static_cast<std::uint32_t>(arr[v1 + 5]) << 8;   [[fallthrough]];
    case 5:  b += arr[v1 + 4];                                    [[fallthrough]];
    case 4:  a += static_cast<std::uint32_t>(arr[v1 + 3]) << 24;  [[fallthrough]];
    case 3:  a += static_cast<std::uint32_t>(arr[v1 + 2]) << 16;  [[fallthrough]];
    case 2:  a += static_cast<std::uint32_t>(arr[v1 + 1]) << 8;   [[fallthrough]];
    case 1:  a += arr[v1];
    }

    a = (c >> 13) ^ (a - b - c);
    b = (a << 8) ^ (b - c - a);
    c = (b >> 13) ^ (c - a - b);
    a = (c >> 12) ^ (a - b - c);
    b = (a << 16) ^ (b - c - a);
    c = (b >> 5) ^ (c - a - b);
    a = (c >> 3) ^ (a - b - c);
    b = (a << 10) ^ (b - c - a);
    c = (b >> 15) ^ (c - a - b);

    return c;
}

inline void ScanBinaryStrings(const std::filesystem::path& binPath)
{
    std::error_code ec;
    if (!std::filesystem::exists(binPath, ec))
        return;

    std::ifstream in(binPath, std::ios::binary | std::ios::ate);
    if (!in.is_open())
        return;

    const std::streamsize sz = in.tellg();
    if (sz <= 0 || sz > 64 * 1024 * 1024)
        return;
    in.seekg(0, std::ios::beg);

    std::string data(static_cast<std::size_t>(sz), '\0');
    if (!in.read(&data[0], sz))
        return;

    auto isIdentChar = [](unsigned char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
               (ch >= '0' && ch <= '9') || ch == '_';
    };

    std::vector<std::pair<std::uint32_t, std::string>> entries;
    const std::size_t n = data.size();
    std::size_t i = 0;
    while (i < n) {
        if (isIdentChar(static_cast<unsigned char>(data[i])) && (i == 0 || data[i - 1] == '\0')) {
            const std::size_t start = i;
            bool hasAlpha = false;
            while (i < n && isIdentChar(static_cast<unsigned char>(data[i])) && (i - start) < 64) {
                const auto ch = static_cast<unsigned char>(data[i]);
                if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'))
                    hasAlpha = true;
                ++i;
            }
            const std::size_t len = i - start;
            if (hasAlpha && len >= 3 && len < 64 && i < n && data[i] == '\0') {
                std::string s = data.substr(start, len);
                entries.emplace_back(VltHash32(s), std::move(s));
            }
        } else {
            ++i;
        }
    }

    if (!entries.empty()) {
        std::lock_guard<std::mutex> lock(g_vltMutex);
        for (auto& kv : entries)
            g_vltDict.emplace(kv.first, std::move(kv.second));
    }
}

/// Scans GLOBAL\attributes.bin and GLOBAL\fe_attrib.bin for VLT string keys.
inline void LoadGlobalAttribBins()
{
    wchar_t exeBuf[MAX_PATH]{};
    if (!GetModuleFileNameW(nullptr, exeBuf, MAX_PATH))
        return;

    const std::filesystem::path globalDir = std::filesystem::path(exeBuf).parent_path() / L"GLOBAL";
    ScanBinaryStrings(globalDir / L"attributes.bin");
    ScanBinaryStrings(globalDir / L"fe_attrib.bin");
}

inline std::string ResolveByVltHash(std::uint32_t hash)
{
    if (!hash)
        return {};

    std::lock_guard<std::mutex> lock(g_vltMutex);
    const auto it = g_vltDict.find(hash);
    return (it != g_vltDict.end()) ? it->second : std::string{};
}

inline const char* TryLocalizedKey(const char* key)
{
    if (!key || !key[0])
        return nullptr;

    using FEHashUpper_t = unsigned int(__cdecl*)(const char*);
    using DoesStringExist_t = bool(__cdecl*)(unsigned int);
    using GetLocalizedString_t = const char*(__cdecl*)(unsigned int);

    const auto hash = reinterpret_cast<FEHashUpper_t>(kAddr_FEHashUpper)(key);
    if (!reinterpret_cast<DoesStringExist_t>(kAddr_DoesStringExist)(hash))
        return nullptr;

    const char* localized = reinterpret_cast<GetLocalizedString_t>(kAddr_GetLocalizedString)(hash);
    return (localized && localized[0]) ? localized : nullptr;
}

inline std::string ResolveFrontendCollection(void* frontendCls, std::uint32_t feCollKey,
                                             std::uint32_t* outDefaultCarKey = nullptr,
                                             std::string* outModelLower = nullptr)
{
    if (!frontendCls || !feCollKey || feCollKey == 0xDEFA017u)
        return {};

    using GetColl_t = void*(__thiscall*)(void*, std::uint32_t);
    void* col = reinterpret_cast<GetColl_t>(kAddr_AttribGetColl)(frontendCls, feCollKey);
    if (!col)
        return {};

    const auto* bytes = static_cast<const std::uint8_t*>(col);
    const auto* parent = *reinterpret_cast<const std::uint8_t* const*>(bytes + 0x10);
    const auto* layout = *reinterpret_cast<const std::uint8_t* const*>(bytes + 0x18);
    if (!layout)
        return {};

    if (outDefaultCarKey)
        *outDefaultCarKey = *reinterpret_cast<const std::uint32_t*>(layout + 0x10);

    const char* collName = *reinterpret_cast<const char* const*>(layout + 0x18);
    std::uint32_t mfgHash = *reinterpret_cast<const std::uint32_t*>(layout + 0x40);

    // Walk mParent for inherited manufacturer attribute if not set on the leaf
    if (!mfgHash) {
        using GetAttrPtr_t = void*(__thiscall*)(void*, std::uint32_t, int);
        void* walk = col;
        while (walk) {
            const auto* wBytes = static_cast<const std::uint8_t*>(walk);
            void* wParent = *reinterpret_cast<void* const*>(wBytes + 0x10);
            void* wLayout = *reinterpret_cast<void* const*>(wBytes + 0x18);
            struct FakeAttribInst { void* owner; void* collection; void* layoutPtr; };
            FakeAttribInst inst{ nullptr, walk, wLayout };
            if (const auto* val = static_cast<const std::uint32_t*>(
                    reinterpret_cast<GetAttrPtr_t>(kAddr_AttribGetAttrPtr)(&inst, kFieldHash_Manufacturer, 0))) {
                if (*val) {
                    mfgHash = *val;
                    break;
                }
            }
            walk = wParent;
        }
    }

    std::string mfg;
    if (mfgHash)
        mfg = ResolveByVltHash(mfgHash);
    if (mfg.empty() && parent) {
        const auto* parentLayout = *reinterpret_cast<const std::uint8_t* const*>(parent + 0x18);
        if (parentLayout) {
            const char* parentName = *reinterpret_cast<const char* const*>(parentLayout + 0x18);
            if (parentName && parentName[0])
                mfg = parentName;
        }
    }

    if (!collName || !collName[0] || mfg.empty())
        return {};

    std::string mfgUpper = mfg;
    std::string modelUpper = collName;
    std::transform(mfgUpper.begin(), mfgUpper.end(), mfgUpper.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    std::transform(modelUpper.begin(), modelUpper.end(), modelUpper.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });

    if (outModelLower) {
        *outModelLower = collName;
        std::transform(outModelLower->begin(), outModelLower->end(), outModelLower->begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    }

    char keyBuf[128]{};
    std::snprintf(keyBuf, sizeof(keyBuf), "CARNAME_%s_%s", mfgUpper.c_str(), modelUpper.c_str());
    if (const char* loc = TryLocalizedKey(keyBuf))
        return loc;

    // Retry with underscores stripped from manufacturer (e.g., ASTON_MARTIN -> ASTONMARTIN)
    if (mfgUpper.find('_') != std::string::npos) {
        std::string mfgCompact = mfgUpper;
        mfgCompact.erase(std::remove(mfgCompact.begin(), mfgCompact.end(), '_'), mfgCompact.end());
        std::snprintf(keyBuf, sizeof(keyBuf), "CARNAME_%s_%s", mfgCompact.c_str(), modelUpper.c_str());
        if (const char* loc = TryLocalizedKey(keyBuf))
            return loc;
    }

    return {};
}

/// Builds pvehicleKey -> localized English.bin name map via pvehicle->frontend and frontend->default_car.
inline void EnsureFrontendVehicleMap()
{
    if (g_frontendMapBuilt)
        return;

    void* db = *reinterpret_cast<void**>(kAddr_AttribDatabase);
    if (!db)
        return;

    using GetClass_t = void*(__thiscall*)(void*, std::uint32_t);
    using GetFirstColl_t = std::uint32_t(__thiscall*)(void*);
    using GetNextColl_t = std::uint32_t(__thiscall*)(void*, std::uint32_t);
    using GetColl_t = void*(__thiscall*)(void*, std::uint32_t);
    using GetAttrPtr_t = void*(__thiscall*)(void*, std::uint32_t, int);

    void* frontendCls = reinterpret_cast<GetClass_t>(kAddr_AttribGetClass)(db, kClassKey_Frontend);
    if (!frontendCls)
        return;

    // Pass 1 (Primary): pvehicle (0x4A97EC8F) -> frontend (0x85885722) -> English.bin
    if (void* pvehCls = reinterpret_cast<GetClass_t>(kAddr_AttribGetClass)(db, kClassKey_PVehicle)) {
        std::uint32_t pvKey = reinterpret_cast<GetFirstColl_t>(kAddr_AttribGetFirstColl)(pvehCls);
        while (pvKey) {
            void* col = reinterpret_cast<GetColl_t>(kAddr_AttribGetColl)(pvehCls, pvKey);
            while (col) {
                const auto* bytes = static_cast<const std::uint8_t*>(col);
                void* parent = *reinterpret_cast<void* const*>(bytes + 0x10);
                void* layout = *reinterpret_cast<void* const*>(bytes + 0x18);

                struct FakeAttribInst { void* owner; void* collection; void* layoutPtr; };
                FakeAttribInst inst{ nullptr, col, layout };
                if (const auto* ref = static_cast<const std::uint32_t*>(
                        reinterpret_cast<GetAttrPtr_t>(kAddr_AttribGetAttrPtr)(&inst, kFieldHash_Frontend, 0))) {
                    const std::uint32_t feCollKey = ref[1];
                    const std::string name = ResolveFrontendCollection(frontendCls, feCollKey);
                    if (!name.empty())
                        g_frontendCarNames.emplace(pvKey, name);
                    break;
                }
                col = parent;
            }
            pvKey = reinterpret_cast<GetNextColl_t>(kAddr_AttribGetNextColl)(pvehCls, pvKey);
        }
    }

    // Pass 2 (Fallback): frontend -> default_car -> English.bin
    std::uint32_t key = reinterpret_cast<GetFirstColl_t>(kAddr_AttribGetFirstColl)(frontendCls);
    while (key) {
        std::uint32_t defaultCarKey = 0;
        std::string modelLower;
        const std::string name = ResolveFrontendCollection(frontendCls, key, &defaultCarKey, &modelLower);
        if (!name.empty()) {
            if (defaultCarKey && defaultCarKey != 0xDEFA017u)
                g_frontendCarNames.emplace(defaultCarKey, name);
            if (!modelLower.empty())
                g_frontendCarNames.emplace(VltHash32(modelLower), name);
        }
        key = reinterpret_cast<GetNextColl_t>(kAddr_AttribGetNextColl)(frontendCls, key);
    }

    if (!g_frontendCarNames.empty())
        g_frontendMapBuilt = true;
}

/// Resolves a vehicle display name directly from its pvehicle VLT key.
inline std::string ResolveByVehicleKey(std::uint32_t vehicleKey)
{
    if (!vehicleKey)
        return {};

    EnsureFrontendVehicleMap();
    const auto it = g_frontendCarNames.find(vehicleKey);
    if (it != g_frontendCarNames.end())
        return it->second;

    return {};
}

/// Resolves the localized display name from a CarTypeInfo* entry:
///   1. Attrib::Gen::frontend map via lowercase CarTypeName VLT hash
///   2. Racer vehicles: CARNAME_<ManufacturerName>_<CarTypeName> (or BaseModelName) from Languages\English.bin
///   3. Fallback (cops/traffic/etc.): CAR_NAME_<CarTypeName> -> CarTypeName
inline const char* ResolveFromCarTypeInfo(const char* carTypeInfo)
{
    if (!carTypeInfo)
        return nullptr;

    const char* carTypeName = carTypeInfo;                 // +0x00 char[16]
    const char* baseModelName = carTypeInfo + 0x10;        // +0x10 char[16]
    const char* manufacturerName = carTypeInfo + 0x40;     // +0x40 char[16]

    if (carTypeName[0]) {
        std::string lower(carTypeName);
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        EnsureFrontendVehicleMap();
        const auto it = g_frontendCarNames.find(VltHash32(lower));
        if (it != g_frontendCarNames.end())
            return it->second.c_str();
    }

    if (manufacturerName[0]) {
        char keyBuf[64]{};
        if (carTypeName[0]) {
            std::snprintf(keyBuf, sizeof(keyBuf), "CARNAME_%s_%s", manufacturerName, carTypeName);
            if (const char* loc = TryLocalizedKey(keyBuf))
                return loc;
        }
        if (baseModelName[0] && std::strcmp(baseModelName, carTypeName) != 0) {
            std::snprintf(keyBuf, sizeof(keyBuf), "CARNAME_%s_%s", manufacturerName, baseModelName);
            if (const char* loc = TryLocalizedKey(keyBuf))
                return loc;
        }
    }

    if (!carTypeName[0])
        return nullptr;

    char fallbackBuf[48]{};
    std::snprintf(fallbackBuf, sizeof(fallbackBuf), "CAR_NAME_%s", carTypeName);
    if (const char* loc = TryLocalizedKey(fallbackBuf))
        return loc;

    return carTypeName;
}

/// Resolves the localized display name from a raw name string (e.g. from GLOBAL\*.bin).
inline const char* ResolveLocalizedName(const char* carTypeName)
{
    if (!carTypeName || !carTypeName[0])
        return nullptr;

    char keyBuf[48]{};
    std::snprintf(keyBuf, sizeof(keyBuf), "CAR_NAME_%s", carTypeName);
    if (const char* loc = TryLocalizedKey(keyBuf))
        return loc;

    return carTypeName;
}

/// Looks up CarTypeInfo from an integer CarType index in CarTypeInfoArray.
inline const char* ResolveByCarTypeIndex(int carType)
{
    if (carType < 0 || static_cast<std::size_t>(carType) >= kMaxCarTypes)
        return nullptr;

    const auto* base = *reinterpret_cast<const char* const*>(kAddr_CarTypeInfoArray);
    if (!base)
        return nullptr;

    const char* carTypeInfo = base + static_cast<std::size_t>(carType) * kCarTypeInfoSize;
    return ResolveFromCarTypeInfo(carTypeInfo);
}

/// Looks up vehicle name from FEKey hash (via CarTypeInfoArray) or VLT hash (via GLOBAL\*.bin).
inline std::string ResolveByCarTypeHash(unsigned int feKeyHash, unsigned int vehicleKeyHash = 0)
{
    if (feKeyHash) {
        using GetCarTypeInfoFromHash_t = const char*(__cdecl*)(unsigned int);
        if (const char* info = reinterpret_cast<GetCarTypeInfoFromHash_t>(kAddr_GetCarTypeInfoFromHash)(feKeyHash)) {
            if (const char* name = ResolveFromCarTypeInfo(info))
                return name;
        }
    }

    if (vehicleKeyHash) {
        std::string vltName = ResolveByVltHash(vehicleKeyHash);
        if (!vltName.empty()) {
            if (const char* loc = ResolveLocalizedName(vltName.c_str()))
                return loc;
            return vltName;
        }
    }

    if (feKeyHash) {
        std::string vltName = ResolveByVltHash(feKeyHash);
        if (!vltName.empty()) {
            if (const char* loc = ResolveLocalizedName(vltName.c_str()))
                return loc;
            return vltName;
        }
    }

    return {};
}

} // namespace VehicleNames
