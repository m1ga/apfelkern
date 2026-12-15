// SPDX-License-Identifier: GPL-3.0-or-later
// Apfelkern: the processor number of the nano allocator, with no trap.
#include "sidt.h"

#include <stdlib.h>
#include <string.h>

#include "vm.h"

namespace apfelkern {
namespace {

template <typename T>
T get(const uint8_t* p) {
  T v;
  memcpy(&v, p, sizeof v);
  return v;
}

// The length of the memory operand that starts with the ModRM byte at `p` (ModRM, SIB and
// displacement), or 0 for a register operand.
size_t operand_len(const uint8_t* p) {
  const uint8_t modrm = p[0], mod = modrm >> 6, rm = modrm & 7;
  if (mod == 3) return 0;
  size_t n = 1;
  if (rm == 4) {  // SIB
    const uint8_t base = p[1] & 7;
    ++n;
    if (mod == 0 && base == 5) n += 4;
  } else if (mod == 0 && rm == 5) {
    n += 4;  // RIP-relative
  }
  if (mod == 1) n += 1;
  if (mod == 2) n += 4;
  return n;
}

// True when one of the next bytes after `end` starts the same memory operand again (with any
// register field): the read of the stored limit. This keeps the scan away from bytes that
// only look like a `sidt` inside another instruction.
bool read_follows(const uint8_t* op, size_t len, const uint8_t* end, const uint8_t* limit) {
  for (const uint8_t* q = end; q < end + 12 && q + len <= limit; ++q)
    if ((q[0] & 0xc7) == (op[0] & 0xc7) && memcmp(q + 1, op + 1, len - 1) == 0) return true;
  return false;
}

}  // namespace

size_t rewrite_sidt(uint64_t image) {
  if (getenv("APFELKERN_NO_SIDT_REWRITE")) return 0;
  uint32_t mh[8];
  memcpy(mh, reinterpret_cast<const void*>(image), sizeof mh);
  if (mh[0] != 0xFEEDFACF || mh[5] > (1u << 20)) return 0;
  const uint8_t* cmds = reinterpret_cast<const uint8_t*>(image + 32);
  size_t sites = 0;
  for (uint32_t at = 0, k = 0; k < mh[4] && at + 8 <= mh[5]; ++k) {
    const uint32_t cmd = get<uint32_t>(cmds + at), len = get<uint32_t>(cmds + at + 4);
    if (len < 8 || len > mh[5] - at) break;
    if (cmd == 0x19 && len >= 72 && (get<uint32_t>(cmds + at + 60) & 4)) {  // LC_SEGMENT_64, executable
      const uint32_t nsects = get<uint32_t>(cmds + at + 64);
      for (uint32_t s = 0; s < nsects && 72 + (s + 1) * 80ull <= len; ++s) {
        const uint8_t* sect = cmds + at + 72 + s * 80;
        const uint64_t saddr = get<uint64_t>(sect + 32), ssize = get<uint64_t>(sect + 40);
        if (!(get<uint32_t>(sect + 64) & 0x80000400u) || ssize < 16) continue;  // instructions
        const auto* b = reinterpret_cast<const uint8_t*>(saddr);
        const uint8_t* limit = b + ssize;
        for (uint64_t i = 0; i + 8 <= ssize; ++i) {
          // sidt m: 0F 01 /1 with a memory operand.
          if (b[i] != 0x0f || b[i + 1] != 0x01 || ((b[i + 2] >> 3) & 7) != 1) continue;
          const size_t op = operand_len(b + i + 2);
          if (!op || i + 2 + op > ssize || !read_follows(b + i + 2, op, b + i + 2 + op, limit)) continue;
          // and dword m, 0: 83 /4 ib. The same length, and the same end for a RIP-relative operand.
          uint8_t code[16];
          code[0] = 0x83;
          memcpy(code + 1, b + i + 2, op);
          code[1] = static_cast<uint8_t>((code[1] & 0xc7) | (4 << 3));
          code[1 + op] = 0;
          if (idroid::vm::write_code(saddr + i, code, 2 + op)) ++sites;
          i += 1 + op;
        }
      }
    }
    at += len;
  }
  return sites;
}

}  // namespace apfelkern
