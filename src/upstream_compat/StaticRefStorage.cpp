/* ============================================================================
 * STM32H743 StaticRef<T>(x86Addr) Persistent SRAM Translation Arena
 * Allows unmodified upstream gta-reversed files referencing original x86
 * gta_sa.exe addresses (0xB70144, 0xC1CB30, etc.) to run cleanly on Cortex-M7!
 * ============================================================================ */
#include "stm32h7_hal.h"
#include <stdint.h>
#include <stddef.h>

namespace {

struct StaticRefEntry {
    uintptr_t x86Addr;
    uint32_t  offset;
};

static constexpr uint32_t MAX_STATIC_REFS = 256;
static constexpr uint32_t STATIC_ARENA_BYTES = 4096;

GTA_RAM_D3 static StaticRefEntry s_entries[MAX_STATIC_REFS];
GTA_RAM_D3 static uint8_t        s_arena[STATIC_ARENA_BYTES];
static uint32_t                  s_numEntries = 0;
static uint32_t                  s_arenaCursor = 0;

} // anonymous namespace

void* stm32_static_ref_resolve(uintptr_t x86Addr, size_t sizeBytes) {
    for (uint32_t i = 0; i < s_numEntries; ++i) {
        if (s_entries[i].x86Addr == x86Addr) {
            return &s_arena[s_entries[i].offset];
        }
    }
    uint32_t aligned = (s_arenaCursor + 7u) & ~7u;
    uint32_t sz = (uint32_t)((sizeBytes + 7u) & ~7u);
    if (sz == 0) sz = 8;
    if (s_numEntries < MAX_STATIC_REFS && aligned + sz <= STATIC_ARENA_BYTES) {
        s_entries[s_numEntries].x86Addr = x86Addr;
        s_entries[s_numEntries].offset  = aligned;
        s_numEntries++;
        s_arenaCursor = aligned + sz;
        return &s_arena[aligned];
    }
    return &s_arena[0];
}

uint32_t stm32_static_ref_count() {
    return s_numEntries;
}
