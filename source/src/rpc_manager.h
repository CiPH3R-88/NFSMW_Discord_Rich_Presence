#pragma once

#include "game_state.h"

namespace RpcManager {

void Init();
void Update(const GameSnapshot& snapshot);
void Tick();
void Shutdown();

} // namespace RpcManager
