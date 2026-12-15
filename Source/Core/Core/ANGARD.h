// Copyright 2026 ANGARD contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "Common/CommonTypes.h"

namespace Core
{
class System;
}

namespace ANGARD
{
// First native ANGARD operation. Call only from Dolphin's emulation CPU thread.
// Intensity is clamped to [1, 1000] and controls the maximum number of byte mutations.
u32 ManualBlast(Core::System& system, u32 intensity, u64 seed, u32 target);
}
