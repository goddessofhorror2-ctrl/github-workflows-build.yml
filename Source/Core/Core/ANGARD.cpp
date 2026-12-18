
// Copyright 2026 ANGARD contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Core/ANGARD.h"

#include <algorithm>
#include <atomic>
#include <vector>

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

// Corrupt only bytes inside ranges identified by the active-byte tracker.
u32 BlastActiveRAM(u8* memory, u32 size, u32 intensity, u64& seed)
{
  if (!memory || size <= ANGARD_SCRATCH::SAFE_MEMORY_START)
    return 0;

  const auto active_ranges = ANGARD_SCRATCH::g_active_bytes.Snapshot();

  if (active_ranges.empty())
    return 0;

  const u32 byte_budget = intensity / 10;

  if (byte_budget == 0)
    return 0;

  std::vector<u32> changed_offsets;
  changed_offsets.reserve(byte_budget);

  u32 changed = 0;

  for (u32 i = 0; i < byte_budget; ++i)
  {
    if (s_emergency_stopped.load())
      break;

    bool found_byte = false;

    // Bounded retries prevent an endless loop when ranges are invalid
    // or contain too few unique bytes.
    for (u32 attempt = 0; attempt < 32; ++attempt)
    {
      if (s_emergency_stopped.load())
        break;

      const auto& range =
          active_ranges[NextRandom(seed) % active_ranges.size()];

      const u32 start =
          std::max(range.start, ANGARD_SCRATCH::SAFE_MEMORY_START);

      const u64 range_end =
          static_cast<u64>(range.start) + range.size;

      const u64 usable_end = std::min<u64>(range_end, size);

      if (usable_end <= start)
        continue;

      const u32 usable_size =
          static_cast<u32>(usable_end - start);

      const u32 offset =
          start + static_cast<u32>(NextRandom(seed) % usable_size);

      if (std::find(changed_offsets.begin(),
                    changed_offsets.end(), offset) !=
          changed_offsets.end())
      {
        continue;
      }

      // XOR guarantees a different byte value when this write succeeds.
      const u8 bit =
          static_cast<u8>(1U << (NextRandom(seed) & 7));

      memory[offset] ^= bit;

      changed_offsets.push_back(offset);
      ++changed;
      found_byte = true;
      break;
    }

    if (!found_byte)
      break;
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
  s_audio_intensity.store(std::clamp(intensity, 50U, 1700U));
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

  const u32 safe_intensity = std::clamp(intensity, 50U, 1700U);

  // Target 1 is EXRAM-only, which is not tracked yet.
  if (target == 1)
    return 0;

  // Target 0 is RAM; target 2 includes RAM and EXRAM.
  // Until EXRAM tracking exists, target 2 safely affects tracked RAM only.
  if (target != 0 && target != 2)
    return 0;

  return BlastActiveRAM(
      Memory::m_pRAM,
      Memory::GetRamSizeReal(),
      safe_intensity,
      seed);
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
