
// Copyright 2026 ANGARD contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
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

// ANGARD engine prototype
namespace ANGARD_SCRATCH
{
using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;

struct Memory
{
  u32 size = 0;
  std::function<bool(u32, u32&)> read32;
  std::function<bool(u32, u32)> write32;

  bool Valid(u32 address) const
  {
    return size >= 4 && address <= size - 4;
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
    if (m_stopped || !memory.read32 || !memory.write32)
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

  u32 RandomAddress(const Memory& memory)
  {
    if (memory.size <= 4)
      return 0;

    return static_cast<u32>(Random() % (memory.size - 3));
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

      if (memory.write32(address, replacement))
        ++changed;
    }

    return changed;
  }

  u32 NightmareBlast(Memory& memory)
  {
    u32 changed = 0;

    for (u32 i = 0; i < m_settings.intensity; ++i)
    {
      const u32 address = RandomAddress(memory);
      u32 old_value = 0;

      if (!memory.Valid(address) ||
          !memory.read32(address, old_value))
        continue;

      const u32 replacement = static_cast<u32>(Random());

      if (memory.write32(address, replacement))
        ++changed;
    }

    return changed;
  }

  u32 HellgenieStep(Memory& memory)
  {
    while (m_units.size() < m_settings.max_units &&
           m_units.size() < m_settings.intensity)
    {
      Unit unit;
      unit.target = RandomAddress(memory);
      unit.value = static_cast<u32>(Random());

      if (memory.Valid(unit.target))
        m_units.push_back(unit);
    }

    u32 changed = 0;

    for (const Unit& unit : m_units)
    {
      if (memory.Valid(unit.target) &&
          memory.write32(unit.target, unit.value))
        ++changed;
    }

    return changed;
  }

  u32 PipeStep(Memory& memory)
  {
    while (m_units.size() < m_settings.max_units &&
           m_units.size() < m_settings.intensity)
    {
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
      u32 source_value = 0;

      if (!memory.Valid(unit.source) ||
          !memory.Valid(unit.target))
        continue;

      if (!memory.read32(unit.source, source_value))
        continue;

      if (memory.write32(unit.target, source_value))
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

// Public engine controller declarations
void SetEngineSettings(const Settings& settings);

void SetEngineList(VectorList type, std::vector<u32> values);

void SetEngineStopped(bool stopped);

void ResetEngineUnits();

u32 RunEngineStep(Memory& memory);

} // namespace ANGARD_SCRATCH
