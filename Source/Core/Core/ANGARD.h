
// Copyright 2026 ANGARD contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <functional>
#include <utility>
#include <vector>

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

namespace ANGARD_SCRATCH
{
using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;

// Global emergency stop.
inline std::atomic<bool> g_emergency_stop{false};

// Reserve the Wii low-memory system area.
// This protects system structures, but does not guarantee
// that all game-specific crash-prone addresses are excluded.
inline constexpr u32 SAFE_MEMORY_START = 0x3100;

inline void SetEngineEmergencyStop(bool stopped)
{
  g_emergency_stop.store(stopped);
}

inline bool IsEngineEmergencyStopped()
{
  return g_emergency_stop.load();
}

struct Memory
{
  u32 size = 0;
  std::function<bool(u32, u32&)> read32;
  std::function<bool(u32, u32)> write32;

  bool Valid(u32 address) const
  {
    return size >= SAFE_MEMORY_START + 4 &&
           address >= SAFE_MEMORY_START &&
           address <= size - 4;
  }
};

enum class Engine
{
  Vector,
  Pipe,
  Nightmare,
  Hellgenie
};

enum class VectorList
{
  Giga,
  NOP,
  FloatMath,
  FloatDivide,
  One,
  Two,
  Extended
};

struct Unit
{
  u32 source = 0;
  u32 target = 0;
  u32 value = 0;
};

struct Settings
{
  Engine engine = Engine::Vector;
  VectorList limiter = VectorList::Extended;
  VectorList value = VectorList::Extended;
  u32 intensity = 10;
  u32 max_units = 128;
};

class Corruptor
{
public:
  explicit Corruptor(u64 seed = 0xA61A4DULL)
      : m_seed(seed)
  {
  }

  void SetSettings(const Settings& settings)
  {
    m_settings = settings;
    m_settings.intensity =
        std::min(m_settings.intensity, 20000U);
    m_settings.max_units =
        std::min(m_settings.max_units, 4096U);
  }

  void SetList(VectorList type, std::vector<u32> values)
  {
    switch (type)
    {
    case VectorList::Giga:
      m_giga = std::move(values);
      break;
    case VectorList::NOP:
      m_nop = std::move(values);
      break;
    case VectorList::FloatMath:
      m_float_math = std::move(values);
      break;
    case VectorList::FloatDivide:
      m_float_divide = std::move(values);
      break;
    case VectorList::One:
      m_one = std::move(values);
      break;
    case VectorList::Two:
      m_two = std::move(values);
      break;
    case VectorList::Extended:
      m_extended = std::move(values);
      break;
    }
  }

  void ClearUnits()
  {
    m_units.clear();
  }

  void SetEmergencyStop(bool stopped)
  {
    m_stopped = stopped;
  }

  u32 Step(Memory& memory)
  {
    if (m_stopped || IsEngineEmergencyStopped() ||
        !memory.read32 || !memory.write32)
      return 0;

    switch (m_settings.engine)
    {
    case Engine::Vector:
      return VectorBlast(memory);

    case Engine::Nightmare:
      return NightmareBlast(memory);

    case Engine::Hellgenie:
      return HellgenieStep(memory);

    case Engine::Pipe:
      return PipeStep(memory);
    }

    return 0;
  }

private:
  u64 Random()
  {
    m_seed ^= m_seed >> 12;
    m_seed ^= m_seed << 25;
    m_seed ^= m_seed >> 27;
    return m_seed * 0x2545F4914F6CDD1DULL;
  }

  // Select only addresses outside the reserved low-memory area.
  u32 RandomAddress(const Memory& memory)
  {
    if (memory.size <= SAFE_MEMORY_START + 4)
      return 0;

    const u32 usable = memory.size - SAFE_MEMORY_START - 3;

    return SAFE_MEMORY_START +
           static_cast<u32>(Random() % usable);
  }

  // Shared byte-level corruption and verification helper.
  // Protected addresses are rejected before any memory access.
  bool WriteDifferent(Memory& memory, u32 address, u32 replacement)
  {
    if (!memory.Valid(address))
      return false;

    constexpr u32 MAX_WRITE_ATTEMPTS = 8;

    for (u32 attempt = 0; attempt < MAX_WRITE_ATTEMPTS; ++attempt)
    {
      if (m_stopped || IsEngineEmergencyStopped())
        return false;

      u32 original = 0;

      if (!memory.read32(address, original))
        return false;

      u8 original_bytes[4];
      u8 replacement_bytes[4];

      std::memcpy(original_bytes, &original, sizeof(original_bytes));
      std::memcpy(replacement_bytes, &replacement, sizeof(replacement_bytes));

      for (u32 i = 0; i < 4; ++i)
      {
        if (replacement_bytes[i] == original_bytes[i])
          replacement_bytes[i] ^= 0x01;
      }

      u32 final_value = 0;
      std::memcpy(&final_value, replacement_bytes, sizeof(final_value));

      if (!memory.write32(address, final_value))
        continue;

      u32 verified = 0;

      if (!memory.read32(address, verified))
        continue;

      u8 verified_bytes[4];
      std::memcpy(verified_bytes, &verified, sizeof(verified_bytes));

      bool all_bytes_changed = true;

      for (u32 i = 0; i < 4; ++i)
      {
        if (verified_bytes[i] == original_bytes[i])
        {
          all_bytes_changed = false;
          break;
        }
      }

      if (all_bytes_changed)
        return true;
    }

    return false;
  }

  const std::vector<u32>& GetList(VectorList type) const
  {
    switch (type)
    {
    case VectorList::Giga:
      return m_giga;

    case VectorList::NOP:
      return m_nop;

    case VectorList::FloatMath:
      return m_float_math;

    case VectorList::FloatDivide:
      return m_float_divide;

    case VectorList::One:
      return m_one;

    case VectorList::Two:
      return m_two;

    case VectorList::Extended:
      return m_extended;
    }

    return m_extended;
  }

  bool PickValue(VectorList type, u32& result)
  {
    const auto& list = GetList(type);

    if (list.empty())
      return false;

    result = list[Random() % list.size()];
    return true;
  }

  u32 VectorBlast(Memory& memory)
  {
    const auto& limiter = GetList(m_settings.limiter);

    if (limiter.empty() || GetList(m_settings.value).empty())
      return 0;

    u32 changed = 0;

    for (u32 i = 0; i < m_settings.intensity; ++i)
    {
      if (m_stopped || IsEngineEmergencyStopped())
        break;

      const u32 address = RandomAddress(memory);
      u32 current = 0;

      if (!memory.Valid(address) ||
          !memory.read32(address, current))
        continue;

      if (std::find(limiter.begin(), limiter.end(), current) ==
          limiter.end())
        continue;

      u32 replacement = 0;

      if (!PickValue(m_settings.value, replacement))
        continue;

      if (WriteDifferent(memory, address, replacement))
        ++changed;
    }

    return changed;
  }

  u32 NightmareBlast(Memory& memory)
  {
    u32 changed = 0;

    for (u32 i = 0; i < m_settings.intensity; ++i)
    {
      if (m_stopped || IsEngineEmergencyStopped())
        break;

      const u32 address = RandomAddress(memory);

      if (!memory.Valid(address))
        continue;

      const u32 replacement = static_cast<u32>(Random());

      if (WriteDifferent(memory, address, replacement))
        ++changed;
    }

    return changed;
  }

  u32 HellgenieStep(Memory& memory)
  {
    while (m_units.size() < m_settings.max_units &&
           m_units.size() < m_settings.intensity)
    {
      if (m_stopped || IsEngineEmergencyStopped())
        return 0;

      Unit unit;
      unit.target = RandomAddress(memory);
      unit.value = static_cast<u32>(Random());

      if (memory.Valid(unit.target))
        m_units.push_back(unit);
    }

    u32 changed = 0;

    for (const Unit& unit : m_units)
    {
      if (m_stopped || IsEngineEmergencyStopped())
        break;

      if (WriteDifferent(memory, unit.target, unit.value))
        ++changed;
    }

    return changed;
  }

  u32 PipeStep(Memory& memory)
  {
    while (m_units.size() < m_settings.max_units &&
           m_units.size() < m_settings.intensity)
    {
      if (m_stopped || IsEngineEmergencyStopped())
        return 0;

      Unit unit;
      unit.source = RandomAddress(memory);
      unit.target = RandomAddress(memory);

      if (memory.Valid(unit.source) &&
          memory.Valid(unit.target))
        m_units.push_back(unit);
    }

    u32 changed = 0;

    for (const Unit& unit : m_units)
    {
      if (m_stopped || IsEngineEmergencyStopped())
        break;

      u32 source_value = 0;

      if (!memory.Valid(unit.source) ||
          !memory.Valid(unit.target))
        continue;

      if (!memory.read32(unit.source, source_value))
        continue;

      if (WriteDifferent(memory, unit.target, source_value))
        ++changed;
    }

    return changed;
  }

  Settings m_settings;
  u64 m_seed;

  bool m_stopped = false;

  std::vector<Unit> m_units;

  std::vector<u32> m_giga;
  std::vector<u32> m_nop;
  std::vector<u32> m_float_math;
  std::vector<u32> m_float_divide;
  std::vector<u32> m_one;
  std::vector<u32> m_two;
  std::vector<u32> m_extended;
};

void SetEngineSettings(const Settings& settings);
void SetEngineList(VectorList type, std::vector<u32> values);
void SetEngineStopped(bool stopped);
void ResetEngineUnits();
u32 RunEngineStep(Memory& memory);

} // namespace ANGARD_SCRATCH
