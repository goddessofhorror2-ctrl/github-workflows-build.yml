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
void SetEmergencyStop(bool stopped);
bool IsEmergencyStopped();

void SetAudioCorruptionIntensity(u32 intensity);
u32 GetAudioCorruptionIntensity();

u32 ManualBlast(Core::System& system, u32 intensity, u64 seed, u32 target);
}
