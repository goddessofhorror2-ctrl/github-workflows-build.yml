
// Copyright 2026 ANGARD contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Core/ANGARD.h"

#include <algorithm>
#include <atomic>

#include "Core/HW/Memmap.h"

namespace
{
std::atomic<bool> s_emergency_stopped{false};
std::atomic<u32> s_audio_intensity{0};
std::atomic<u32> s_corruption_mask{0};

u64 NextRandom(u64& state)
{
  if (state == 0)
    state = 0x9E3779B97F4A7C15ULL;

  state ^= state >> 12;
  state ^= state << 25;
  state ^= state >> 27;

  return state * 0x2545F4914F6CDD1DULL;
}

u32 BlastRegion(u8* memory, u32 size, s32 intensity, u64& seed)
{
  if (!memory || size <= 0x1000 || intensity == 0)
    return 0;

  const u32 usable = size - 0x1000;
  const u32 operations =
      static_cast<u32>(intensity < 0 ? -intensity : intensity);

  u32 changed = 0;

  for (u32 i = 0; i < operations; ++i)
  {
    if (s_emergency_stopped.load())
      break;

    const u32 offset =
        0x1000 + static_cast<u32>(NextRandom(seed) % usable);

    const u8 bit =
        static_cast<u8>(1U << (NextRandom(seed) & 7));

    const u8 old_value = memory[offset];

    if (intensity > 0)
      memory[offset] |= bit;
    else
      memory[offset] &= static_cast<u8>(~bit);

    if (memory[offset] != old_value)
      ++changed;
  }

  return changed;
}
}

// Persistent ANGARD engine controller.
namespace
{
ANGARD_SCRATCH::Corruptor s_engine_corruptor;
ANGARD_SCRATCH::Settings s_engine_settings;
std::atomic<bool> s_engine_stopped{false};
}

namespace ANGARD
{
void SetAudioCorruptionIntensity(u32 intensity)
{
  s_audio_intensity.store(std::min(intensity, 20000U));
}

u32 GetAudioCorruptionIntensity()
{
  return s_audio_intensity.load();
}

void SetCorruptionEnabled(AudioCorruption corruption, bool enabled)
{
  const u32 index = static_cast<u32>(corruption);

  if (index >= 4)
    return;

  const u32 mask = 1U << index;

  if (enabled)
    s_corruption_mask.fetch_or(mask);
  else
    s_corruption_mask.fetch_and(~mask);
}

bool IsCorruptionEnabled(AudioCorruption corruption)
{
  const u32 index = static_cast<u32>(corruption);

  if (index >= 4)
    return false;

  return (s_corruption_mask.load() & (1U << index)) != 0;
}

void SetEmergencyStop(bool stopped)
{
  s_emergency_stopped.store(stopped);

  // Connect the existing emergency stop to the engine header.
  ANGARD_SCRATCH::SetEngineEmergencyStop(stopped);

  s_engine_stopped.store(stopped);
  s_engine_corruptor.SetEmergencyStop(stopped);
}

bool IsEmergencyStopped()
{
  return s_emergency_stopped.load();
}

u32 ManualBlast(Core::System&, u32 intensity, u64 seed, u32 target)
{
  if (IsEmergencyStopped() || !Memory::IsInitialized())
    return 0;

  // Preserve the signed value passed through the existing JNI u32 interface.
  const s32 signed_intensity = static_cast<s32>(intensity);

  if (signed_intensity == 0)
    return 0;

  // Keep manual corruption within the requested -250 to +250 range.
  const s32 safe_intensity =
      std::clamp(signed_intensity, -250, 250);

  u32 changed = 0;

  if (target == 0 || target == 2)
  {
    changed += BlastRegion(
        Memory::m_pRAM, Memory::GetRamSize(), safe_intensity, seed);
  }

  if (target == 1 || target == 2)
  {
    changed += BlastRegion(
        Memory::m_pEXRAM, Memory::GetExRamSize(), safe_intensity, seed);
  }

  return changed;
}
}

// Engine controller functions.
namespace ANGARD_SCRATCH
{
void SetEngineSettings(const Settings& settings)
{
  s_engine_settings = settings;
  s_engine_corruptor.SetSettings(s_engine_settings);
}

void SetEngineList(VectorList type, std::vector<u32> values)
{
  s_engine_corruptor.SetList(type, std::move(values));
}

void SetEngineStopped(bool stopped)
{
  s_engine_stopped.store(stopped);
  s_engine_corruptor.SetEmergencyStop(stopped);
}

void ResetEngineUnits()
{
  s_engine_corruptor.ClearUnits();
}

u32 RunEngineStep(Memory& memory)
{
  if (s_engine_stopped.load() ||
      s_emergency_stopped.load() ||
      IsEngineEmergencyStopped())
  {
    return 0;
  }

  return s_engine_corruptor.Step(memory);
}
}
