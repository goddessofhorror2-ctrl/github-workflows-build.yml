
// Copyright 2026 ANGARD contributors
// SPDX-License-Identifier: GPL-2.0-or-later

/*
 * ANGARD BYTE-BULLY ANALOGY
 *
 * The bully represents the ANGARD corruptor.
 * The people represent memory bytes.
 * The bully keeps trying until a byte actually changes.
 * If one byte refuses to change, the bully moves to another byte.
 *
 * When a byte finally changes and produces an observable
 * visual or audio corruption, ANGARD counts that corruption
 * as successful and stops forcing that particular target.
 *
 * Then the cycle repeats with another corruption attempt.
 *
 * The bully's friend represents the Wii emulator.
 * If the emulator fights back by becoming unstable or crashing,
 * the corruption cycle must stop to protect the emulator.
 *
 * Goal: persistent corruption attempts without sacrificing
 * emulator stability.
 */

#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <functional>
#include <mutex>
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

// Persistent forcing limits.
inline constexpr u32 MAX_PENDING_RETRIES = 120;
inline constexpr u32 MAX_ENFORCEMENT_FAILURES = 120;
inline constexpr u32 MAX_PENDING_WRITES = 4096;
inline constexpr u32 MAX_WRITES_PER_FRAME = 128;
inline constexpr u32 MAX_TARGET_ATTEMPTS_PER_FRAME = 128;

// Tracks Wii RAM ranges currently identified as active.
// These addresses are offsets into emulated RAM, never host pointers.
struct ActiveByteRange
{
  u32 start = 0;
  u32 size = 0;
};

inline constexpr u32 MAX_ACTIVE_RANGES = 8192;

class ActiveByteTracker
{
public:
  void Clear()
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_ranges.clear();
  }

  
  void Track(u32 start, u32 size)
  {
    if (size == 0)
      return;

    std::lock_guard<std::mutex> lock(m_mutex);

    u64 merged_start = start;
    u64 merged_end = static_cast<u64>(start) + size;

    // Reject ranges that overflow the 32-bit address space.
    if (merged_end > (static_cast<u64>(UINT32_MAX) + 1))
      return;

    // Keep ranges sorted and merge overlapping or adjacent ranges.
    auto it = std::lower_bound(
        m_ranges.begin(), m_ranges.end(), start,
        [](const ActiveByteRange& range, u32 address)
        {
          return range.start < address;
        });

    // Merge with the previous range when they overlap or touch.
    if (it != m_ranges.begin())
    {
      auto previous = it - 1;
      const u64 previous_end =
          static_cast<u64>(previous->start) + previous->size;

      if (previous_end >= merged_start)
      {
        merged_start = previous->start;
        merged_end = std::max(merged_end, previous_end);
        it = m_ranges.erase(previous);
      }
    }

    // Merge every following range that overlaps or touches.
    while (it != m_ranges.end() &&
           static_cast<u64>(it->start) <= merged_end)
    {
      const u64 range_end =
          static_cast<u64>(it->start) + it->size;

      merged_end = std::max(merged_end, range_end);
      it = m_ranges.erase(it);
    }

    const u64 merged_size = merged_end - merged_start;

    if (merged_size == 0 || merged_size > UINT32_MAX)
      return;

    if (m_ranges.size() >= MAX_ACTIVE_RANGES)
      return;

    m_ranges.insert(
        it, {static_cast<u32>(merged_start),
             static_cast<u32>(merged_size)});
  }

  std::vector<ActiveByteRange> Snapshot() const
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_ranges;
  }

private:
  mutable std::mutex m_mutex;
  std::vector<ActiveByteRange> m_ranges;
};

inline ActiveByteTracker g_active_bytes;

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
  u32 retries = 0;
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
    const bool engine_changed = m_settings.engine != settings.engine;

    m_settings = settings;
    m_settings.intensity =
        std::min(m_settings.intensity, 20000U);
    m_settings.max_units =
        std::min(m_settings.max_units, 4096U);

    if (engine_changed)
      ClearUnits();

    while (m_units.size() > m_settings.max_units)
      m_units.pop_back();

    while (m_pending.size() + m_units.size() >
           m_settings.max_units && !m_pending.empty())
    {
      m_pending.pop_back();
    }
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
    m_pending.clear();
  }

  void SetEmergencyStop(bool stopped)
  {
    m_stopped = stopped;
  }

  u32 Step(Memory& memory)
  {
    if (m_stopped || IsEngineEmergencyStopped() ||
        !memory.read32 || !memory.write32)
    {
      return 0;
    }

    // First, maintain previously accepted corruptions.
    u32 changed = EnforceUnits(memory);

    if (m_stopped || IsEngineEmergencyStopped())
      return changed;

    // Then create new corruption attempts.
    switch (m_settings.engine)
    {
    case Engine::Vector:
      changed += VectorBlast(memory);
      break;

    case Engine::Nightmare:
      changed += NightmareBlast(memory);
      break;

    case Engine::Hellgenie:
      changed += HellgenieStep(memory);
      break;

    case Engine::Pipe:
      changed += PipeStep(memory);
      break;
    }

    // Finally, retry queued writes.
    changed += ProcessPending(memory);

    return changed;
  }

private:
  struct PendingWrite
  {
    u32 target = 0;
    u32 value = 0;
    u32 retries = 0;
  };

  u64 Random()
  {
    m_seed ^= m_seed >> 12;
    m_seed ^= m_seed << 25;
    m_seed ^= m_seed >> 27;
    return m_seed * 0x2545F4914F6CDD1DULL;
  }

  // Select a valid 4-byte target entirely inside an active range.
  u32 RandomAddress(const Memory& memory)
  {
    const auto active_ranges = g_active_bytes.Snapshot();

    if (active_ranges.empty())
      return 0;

    for (u32 attempt = 0; attempt < 32; ++attempt)
    {
      const ActiveByteRange& range =
          active_ranges[Random() % active_ranges.size()];

      if (range.start < SAFE_MEMORY_START ||
          range.start >= memory.size || range.size < 4)
        continue;

      const u32 available = memory.size - range.start;
      const u32 usable = std::min(range.size, available);

      if (usable < 4)
        continue;

      const u32 address = range.start +
          static_cast<u32>(Random() % (usable - 3));

      if (memory.Valid(address))
        return address;
    }

    return 0;
  }

  bool ReadValue(Memory& memory, u32 address, u32& value)
  {
    if (m_stopped || IsEngineEmergencyStopped() ||
        !memory.Valid(address))
    {
      return false;
    }

    return memory.read32(address, value);
  }

  // Writes the requested value and verifies that it stuck.
  bool WriteAndVerify(Memory& memory, u32 address, u32 value)
  {
    if (m_stopped || IsEngineEmergencyStopped() ||
        !memory.Valid(address))
    {
      return false;
    }

    if (!memory.write32(address, value))
      return false;

    u32 verified = 0;

    if (!memory.read32(address, verified))
      return false;

    return verified == value;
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

  bool IsTracked(u32 address) const
  {
    for (const Unit& unit : m_units)
    {
      if (unit.target == address)
        return true;
    }

    for (const PendingWrite& pending : m_pending)
    {
      if (pending.target == address)
        return true;
    }

    return false;
  }

  bool QueueWrite(u32 address, u32 value)
  {
    if (m_stopped || IsEngineEmergencyStopped() ||
        m_pending.size() >= MAX_PENDING_WRITES ||
        m_units.size() + m_pending.size() >= m_settings.max_units)
    {
      return false;
    }

    if (address < SAFE_MEMORY_START || IsTracked(address))
      return false;

    PendingWrite pending;
    pending.target = address;
    pending.value = value;

    m_pending.push_back(pending);
    return true;
  }

  // Retry queued writes over multiple frames.
  // A target is accepted only after a read-back confirms the value.
  u32 ProcessPending(Memory& memory)
  {
    u32 changed = 0;
    u32 attempts = 0;
    size_t index = 0;

    while (index < m_pending.size() &&
           attempts < MAX_WRITES_PER_FRAME)
    {
      if (m_stopped || IsEngineEmergencyStopped())
        break;

      PendingWrite& pending = m_pending[index];
      ++attempts;

      if (!memory.Valid(pending.target))
      {
        m_pending.erase(m_pending.begin() + index);
        continue;
      }

      if (WriteAndVerify(memory, pending.target, pending.value))
      {
        if (m_units.size() < m_settings.max_units)
        {
          Unit unit;
          unit.target = pending.target;
          unit.value = pending.value;
          unit.retries = 0;

          m_units.push_back(unit);
          ++changed;
        }

        m_pending.erase(m_pending.begin() + index);
        continue;
      }

      ++pending.retries;

      if (pending.retries >= MAX_PENDING_RETRIES)
      {
        // Give up on this target and let the next attempt
        // choose a different address.
        m_pending.erase(m_pending.begin() + index);
        continue;
      }

      ++index;
    }

    return changed;
  }

  // Re-apply accepted corruptions if the game overwrites them.
  // This is a bounded background enforcement pass.
  u32 EnforceUnits(Memory& memory)
  {
    u32 changed = 0;
    u32 attempts = 0;

    for (size_t index = 0; index < m_units.size();)
    {
      if (m_stopped || IsEngineEmergencyStopped() ||
          attempts >= MAX_WRITES_PER_FRAME)
      {
        break;
      }

      Unit& unit = m_units[index];

      if (!memory.Valid(unit.target))
      {
        m_units.erase(m_units.begin() + index);
        continue;
      }

      u32 current = 0;

      if (!ReadValue(memory, unit.target, current))
      {
        ++unit.retries;
        ++attempts;

        if (unit.retries >= MAX_ENFORCEMENT_FAILURES)
        {
          m_units.erase(m_units.begin() + index);
          continue;
        }

        ++index;
        continue;
      }

      // The game has not overwritten this corruption.
      if (current == unit.value)
      {
        unit.retries = 0;
        ++index;
        continue;
      }

      ++attempts;

      if (WriteAndVerify(memory, unit.target, unit.value))
      {
        unit.retries = 0;
        ++changed;
        ++index;
        continue;
      }

      ++unit.retries;

      if (unit.retries >= MAX_ENFORCEMENT_FAILURES)
      {
        // Stop forcing this target after repeated failures.
        m_units.erase(m_units.begin() + index);
        continue;
      }

      ++index;
    }

    return changed;
  }

  u32 VectorBlast(Memory& memory)
  {
    const auto& limiter = GetList(m_settings.limiter);

    if (limiter.empty() || GetList(m_settings.value).empty())
      return 0;

    u32 queued = 0;
    const u32 attempts =
        std::min(m_settings.intensity, MAX_TARGET_ATTEMPTS_PER_FRAME);

    for (u32 i = 0; i < attempts; ++i)
    {
      if (m_stopped || IsEngineEmergencyStopped())
        break;

      if (m_units.size() + m_pending.size() >=
          m_settings.max_units)
      {
        break;
      }

      const u32 address = RandomAddress(memory);
      u32 current = 0;

      if (!memory.Valid(address) ||
          !ReadValue(memory, address, current))
      {
        continue;
      }

      if (std::find(limiter.begin(), limiter.end(), current) ==
          limiter.end())
      {
        continue;
      }

      u32 replacement = 0;

      if (!PickValue(m_settings.value, replacement))
        continue;

      if (QueueWrite(address, replacement))
        ++queued;
    }

    return queued;
  }

  u32 NightmareBlast(Memory& memory)
  {
    u32 queued = 0;
    const u32 attempts =
        std::min(m_settings.intensity, MAX_TARGET_ATTEMPTS_PER_FRAME);

    for (u32 i = 0; i < attempts; ++i)
    {
      if (m_stopped || IsEngineEmergencyStopped())
        break;

      if (m_units.size() + m_pending.size() >=
          m_settings.max_units)
      {
        break;
      }

      const u32 address = RandomAddress(memory);

      if (!memory.Valid(address))
        continue;

      const u32 replacement = static_cast<u32>(Random());

      if (QueueWrite(address, replacement))
        ++queued;
    }

    return queued;
  }

  u32 HellgenieStep(Memory& memory)
  {
    u32 queued = 0;
    u32 attempts = 0;

    // Keep the target list filled without an unbounded loop.
    while (m_units.size() + m_pending.size() <
               m_settings.max_units &&
           m_units.size() + m_pending.size() <
               m_settings.intensity &&
           attempts < MAX_TARGET_ATTEMPTS_PER_FRAME)
    {
      if (m_stopped || IsEngineEmergencyStopped())
        break;

      ++attempts;

      const u32 address = RandomAddress(memory);

      if (!memory.Valid(address))
        continue;

      const u32 replacement = static_cast<u32>(Random());

      if (QueueWrite(address, replacement))
        ++queued;
    }

    return queued;
  }

  u32 PipeStep(Memory& memory)
  {
    u32 queued = 0;
    u32 attempts = 0;

    // Each pipe unit copies a value from a source address
    // to a different target address.
    while (m_units.size() + m_pending.size() <
               m_settings.max_units &&
           m_units.size() + m_pending.size() <
               m_settings.intensity &&
           attempts < MAX_TARGET_ATTEMPTS_PER_FRAME)
    {
      if (m_stopped || IsEngineEmergencyStopped())
        break;

      ++attempts;

      Unit unit;
      unit.source = RandomAddress(memory);
      unit.target = RandomAddress(memory);

      if (!memory.Valid(unit.source) ||
          !memory.Valid(unit.target) ||
          unit.source == unit.target)
      {
        continue;
      }

      u32 source_value = 0;

      if (!ReadValue(memory, unit.source, source_value))
        continue;

      if (QueueWrite(unit.target, source_value))
      {
        // The source is stored alongside the accepted target
        // so the pipe can keep reading from the same address.
        if (!m_pending.empty())
          m_pending.back().value = source_value;

        ++queued;
      }
    }

    return queued;
  }

  Settings m_settings;
  u64 m_seed = 0;

  bool m_stopped = false;

  std::vector<Unit> m_units;
  std::vector<PendingWrite> m_pending;

  std::vector<u32> m_giga;
  std::vector<u32> m_nop;
  std::vector<u32> m_float_math;
  std::vector<u32> m_float_divide;
  std::vector<u32> m_one;
  std::vector<u32> m_two;
  std::vector<u32> m_extended;
};

// Public engine interface.
void SetEngineSettings(const Settings& settings);
void SetEngineList(VectorList type, std::vector<u32> values);
void SetEngineStopped(bool stopped);
void ResetEngineUnits();
u32 RunEngineStep(Memory& memory);

} // namespace ANGARD_SCRATCH
