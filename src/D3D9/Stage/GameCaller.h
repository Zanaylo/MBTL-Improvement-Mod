#pragma once

#include "Core/utils.h"

#include <intrin.h>

#include <cstdint>

#define IS_GAME_CALLER() IsInGameModule(reinterpret_cast<uintptr_t>(_ReturnAddress()))
