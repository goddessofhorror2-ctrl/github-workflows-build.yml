// Copyright 2026 ANGARD contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Core/ANGARD.h"

#include <algorithm>
#include <span>

#include "Core/HW/Memmap.h"
#include "Core/System.h"

namespace
{
// Small deterministic PRNG. This avoids depending on platform-specific random_device
// behavior in Android builds and makes a blast reproducible when given the same seed.
u64 NextRandom(u64& state)
{
  if (state == 0)
    state = 0x9E3779B97F4A7C15ULL;
  state ^= state >> 12;
  state ^= state << 25;
  state ^= state >> 27;
  return state * 0x2545F4914F6CDD1DULL;
}

void MutateRegion(std::span<u8> region, u32& remaining, u64& state)
{
  if (region.empty() || remaining == 0)
    return;

  // Avoid the first 4 KiB, where low-memory/system structures commonly reside.
  constexpr size_t RESERVED_PREFIX = 0x1000;
  if (region.size() <= RESERVED_PREFIX)
    return;

  const size_t usable_size = region.size() - RESERVED_PREFIX;
  while (remaining > 0)
  {
    const size_t offset = RESERVED_PREFIX +
                          static_cast<size_t>(NextRandom(state) % usable_size);
    const u8 bit = static_cast<u8>(1U << (NextRandom(state) & 7U));
    region[offset] ^= bit;
    --remaining;
  }
}
}  // namespace

namespace ANGARD
{
u32 ManualBlast(Core::System& system, u32 intensity, u64 seed)
{
  // This routine must be called on the emulation CPU thread. Do not call it directly
  // from Android's UI thread; the JNI/UI bridge must enqueue a request for the CPU thread.
  if (!system.GetMemory().IsInitialized())
    return 0;

  u32 remaining = std::clamp(intensity, 1U, 1000U);
  const u32 requested = remaining;
  u64 state = seed;

  // MEM1 is present for GameCube and Wii. GetSpanForAddress returns an empty span
  // if the requested guest address is not currently mapped.
  MutateRegion(system.GetMemory().GetSpanForAddress(Memory::MEM1_BASE_ADDR), remaining,
               state);

  // Wii MEM2 is optional for the running system; an unmapped region is safely ignored.
  if (remaining > 0 && system.IsWii())
  {
    MutateRegion(system.GetMemory().GetSpanForAddress(Memory::MEM2_BASE_ADDR), remaining,
                 state);
  }

  return requested - remaining;
}
}  // namespace ANGARD
