#include "game_state.h"
#include "rpc_manager.h"

#include <windows.h>
#include <atomic>
#include <string>

namespace {

HMODULE            g_module  = nullptr;
HANDLE             g_thread  = nullptr;
std::atomic<bool>  g_running = false;

bool LoadDiscordRpcFromModuleDir()
{
    wchar_t path[MAX_PATH]{};
    const DWORD len = GetModuleFileNameW(g_module, path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH)
        return false;

    std::wstring dllPath(path, len);
    const std::size_t slash = dllPath.find_last_of(L"\\/");
    if (slash == std::wstring::npos)
        return false;

    dllPath.resize(slash + 1);
    dllPath += L"discord-rpc.dll";

    return LoadLibraryW(dllPath.c_str()) != nullptr ||
           LoadLibraryW(L"discord-rpc.dll") != nullptr;
}

DWORD WINAPI RpcWorkerThread(LPVOID /*param*/)
{
    if (!LoadDiscordRpcFromModuleDir())
        return 0;

    GameState::Init();
    RpcManager::Init();

    while (g_running.load(std::memory_order_relaxed)) {
        GameSnapshot snap{};
        GameState::Read(snap);
        RpcManager::Update(snap);
        RpcManager::Tick();
        Sleep(1000);
    }

    RpcManager::Shutdown();
    GameState::Shutdown();
    return 0;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID /*reserved*/)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        g_module = module;
        g_running.store(true, std::memory_order_relaxed);
        g_thread = CreateThread(nullptr, 0, RpcWorkerThread, nullptr, 0, nullptr);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_running.store(false, std::memory_order_relaxed);
        if (g_thread) {
            WaitForSingleObject(g_thread, 1500);
            CloseHandle(g_thread);
            g_thread = nullptr;
        }
    }
    return TRUE;
}
