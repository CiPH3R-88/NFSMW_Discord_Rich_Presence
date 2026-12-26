#pragma once

#include <windows.h>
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

inline std::mutex                                g_vltMutex;
inline std::unordered_map<std::uint32_t, std::string> g_vltDict;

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

/// Resolves the localized display name from a CarTypeInfo* entry:
///   1. Racer vehicles: CARNAME_<ManufacturerName>_<CarTypeName> (or BaseModelName) from Languages\English.bin
///   2. Fallback (cops/traffic/etc.): CAR_NAME_<CarTypeName> -> CarTypeName
inline const char* ResolveFromCarTypeInfo(const char* carTypeInfo)
{
    if (!carTypeInfo)
        return nullptr;

    const char* carTypeName = carTypeInfo;                 // +0x00 char[16]
    const char* baseModelName = carTypeInfo + 0x10;        // +0x10 char[16]
    const char* manufacturerName = carTypeInfo + 0x40;     // +0x40 char[16]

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
