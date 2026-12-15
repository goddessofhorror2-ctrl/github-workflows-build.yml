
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
enum class AudioCorruption : u32
{
  HoePitch,
  FourthViolinMute,
  ChaoticAudio,
  ChaoticPitch19
};

void SetEmergencyStop(bool stopped);
bool IsEmergencyStopped();

void SetAudioCorruptionIntensity(u32 intensity);
u32 GetAudioCorruptionIntensity();

void SetCorruptionEnabled(AudioCorruption corruption, bool enabled);
bool IsCorruptionEnabled(AudioCorruption corruption);

u32 ManualBlast(Core::System& system, u32 intensity, u64 seed, u32 target);
}
