// SPDX-License-Identifier: GPL-3.0-or-later
// Apfelkern: the processor number of the nano allocator, with no trap.
#pragma once

#include <cstddef>
#include <cstdint>

namespace apfelkern {
// Rewrites each `sidt` in the code sections of the Mach-O image at `image` (in the guest's
// memory, mapped) into an instruction of the same length that writes 0 over the low 32 bits
// of the same operand. Returns the number of sites. APFELKERN_NO_SIDT_REWRITE=1 turns it off.
//
// libsystem_malloc of macOS for x86_64 reads the processor number from the limit of the
// interrupt descriptor table at each allocation (`sidt`, then the low 6, 8 or 12 bits). A
// processor with UMIP traps the instruction, and Linux emulates it with the limit 0: 866 ns
// for each call on the development machine, 18.7% of the guest CPU time of a boot. The
// rewrite gives the same 0 with no trap.
size_t rewrite_sidt(uint64_t image);
}  // namespace apfelkern
