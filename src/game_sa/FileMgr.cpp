/* ============================================================================
 * Ported from gta-reversed/source/game_sa/FileMgr.cpp
 * Backed by STM32H743 SDMMC1 Virtual SD Card DMA Peripheral (0x52007000)
 * ============================================================================ */
#include "FileMgr.h"
#include "stm32h7_hal.h"
#include <string.h>

namespace {

struct FileSlot {
    uint32_t hwHandle;
    uint32_t size;
    uint32_t cursor;
    bool     inUse;
};

static constexpr uint32_t MAX_SLOTS = 16;
static FileSlot s_slots[MAX_SLOTS]{};

} // anonymous namespace

void CFileMgr::Initialise() {
    memset(s_slots, 0, sizeof(s_slots));
}

bool CFileMgr::IsSdMounted() {
    return stm32h7_sd_is_mounted() != 0;
}

bool CFileMgr::FileExists(const char* path) {
    if (!path || !IsSdMounted()) return false;
    return stm32h7_sd_stat(path) != 0xFFFFFFFFUL;
}

FILESTREAM CFileMgr::OpenFile(const char* path, const char*) {
    if (!path || !IsSdMounted()) return 0;
    for (uint32_t i = 0; i < MAX_SLOTS; ++i) {
        if (!s_slots[i].inUse) {
            uint32_t fsize = 0;
            uint32_t hw = stm32h7_sd_open(path, &fsize);
            if (hw == 0) return 0;
            s_slots[i].hwHandle = hw;
            s_slots[i].size     = fsize;
            s_slots[i].cursor   = 0;
            s_slots[i].inUse    = true;
            return i + 1u;
        }
    }
    return 0;
}

int32_t CFileMgr::Read(FILESTREAM handle, void* buf, int32_t size) {
    if (handle == 0 || handle > MAX_SLOTS || !buf || size <= 0) return 0;
    FileSlot& sl = s_slots[handle - 1u];
    if (!sl.inUse || sl.cursor >= sl.size) return 0;

    uint32_t rem = sl.size - sl.cursor;
    uint32_t toRead = ((uint32_t)size < rem) ? (uint32_t)size : rem;
    uint32_t got = stm32h7_sd_read(sl.hwHandle, buf, sl.cursor, toRead);
    sl.cursor += got;
    return (int32_t)got;
}

bool CFileMgr::Seek(FILESTREAM handle, int32_t offset, int32_t origin) {
    if (handle == 0 || handle > MAX_SLOTS) return false;
    FileSlot& sl = s_slots[handle - 1u];
    if (!sl.inUse) return false;

    int64_t next = 0;
    if (origin == SEEK_SET_MODE)      next = offset;
    else if (origin == SEEK_CUR_MODE) next = (int64_t)sl.cursor + offset;
    else if (origin == SEEK_END_MODE) next = (int64_t)sl.size + offset;
    else return false;

    if (next < 0) next = 0;
    if (next > (int64_t)sl.size) next = (int64_t)sl.size;
    sl.cursor = (uint32_t)next;
    return true;
}

uint32_t CFileMgr::Tell(FILESTREAM handle) {
    if (handle == 0 || handle > MAX_SLOTS || !s_slots[handle - 1u].inUse) return 0;
    return s_slots[handle - 1u].cursor;
}

uint32_t CFileMgr::GetFileSize(FILESTREAM handle) {
    if (handle == 0 || handle > MAX_SLOTS || !s_slots[handle - 1u].inUse) return 0;
    return s_slots[handle - 1u].size;
}

int32_t CFileMgr::CloseFile(FILESTREAM handle) {
    if (handle == 0 || handle > MAX_SLOTS) return -1;
    FileSlot& sl = s_slots[handle - 1u];
    if (sl.inUse) {
        stm32h7_sd_close(sl.hwHandle);
        sl = {};
    }
    return 0;
}

uint32_t CFileMgr::LoadEntireFile(const char* path, void* dst, uint32_t maxBytes) {
    if (!dst || maxBytes == 0) return 0;
    FILESTREAM f = OpenFile(path, "rb");
    if (!f) return 0;
    uint32_t sz = GetFileSize(f);
    if (sz > maxBytes) sz = maxBytes;
    int32_t got = Read(f, dst, (int32_t)sz);
    CloseFile(f);
    return (got > 0) ? (uint32_t)got : 0u;
}
