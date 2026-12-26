# =============================================================================
#  NFSMW_Discord_RPC - Discord Rich Presence .asi mod for NFS Most Wanted (2005)
#
#  Builds:
#    NFSMW_Discord_RPC.asi  the mod (load with Ultimate ASI Loader)
#    discord-rpc.dll        copied next to NFSMW_Discord_RPC.asi
# =============================================================================
cmake_minimum_required(VERSION 3.24)
project(NFSMW_Discord_RPC LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(WARNING "This is a 64-bit build. 32-bit games need: cmake -A Win32")
endif()

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(GAME_SCRIPTS_DIR "" CACHE PATH "Copy the .asi and discord-rpc.dll here after each build (leave empty to skip)")

set(DISCORD_RPC_DIR "${CMAKE_SOURCE_DIR}/third_party/discord-rpc")

# -----------------------------------------------------------------------------
# NFSMW_Discord_RPC.asi
# -----------------------------------------------------------------------------
add_library(NFSMW_Discord_RPC SHARED
    src/dllmain.cpp
    src/rpc_manager.cpp
    src/rpc_manager.h
    src/game_state.cpp
    src/game_state.h
    src/vehicle_names.h
    MinHook/buffer.c
    MinHook/hook.c
    MinHook/trampoline.c
    MinHook/hde/hde32.c
)

set_target_properties(NFSMW_Discord_RPC PROPERTIES
    SUFFIX ".asi"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/$<CONFIG>"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/$<CONFIG>"
    PDB_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/$<CONFIG>"
)

target_include_directories(NFSMW_Discord_RPC PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${CMAKE_SOURCE_DIR}/MinHook"
    "${DISCORD_RPC_DIR}/include"
)

target_link_libraries(NFSMW_Discord_RPC PRIVATE
    "${DISCORD_RPC_DIR}/lib/discord-rpc.lib"
    delayimp
)

target_link_options(NFSMW_Discord_RPC PRIVATE
    "/DELAYLOAD:discord-rpc.dll"
)

target_compile_definitions(NFSMW_Discord_RPC PRIVATE
    _CRT_SECURE_NO_WARNINGS
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

# Copy discord-rpc.dll next to NFSMW_Discord_RPC.asi
add_custom_command(TARGET NFSMW_Discord_RPC POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${DISCORD_RPC_DIR}/bin/discord-rpc.dll"
        "${CMAKE_SOURCE_DIR}/$<CONFIG>/discord-rpc.dll"
    COMMENT "Copying discord-rpc.dll to $<CONFIG>/"
)

if(GAME_SCRIPTS_DIR)
    add_custom_command(TARGET NFSMW_Discord_RPC POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:NFSMW_Discord_RPC>" "${GAME_SCRIPTS_DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${DISCORD_RPC_DIR}/bin/discord-rpc.dll" "${GAME_SCRIPTS_DIR}"
        COMMENT "Copying NFSMW_Discord_RPC.asi and discord-rpc.dll into ${GAME_SCRIPTS_DIR}"
    )
endif()
