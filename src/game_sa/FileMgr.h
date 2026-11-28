#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/FileMgr.h
 * Bare-Metal STM32H743 SDMMC1 Virtual SD Card Filesystem Driver (0x52007000)
 * Streams genuine GTA:SA 1.0 US data/ & models/gta3.img straight into SDRAM!
 * ============================================================================ */
#include <stdint.h>
#include <stddef.h>

using FILESTREAM = uint32_t;

class CFileMgr {
public:
    static constexpr int32_t SEEK_SET_MODE = 0;
    static constexpr int32_t SEEK_CUR_MODE = 1;
    static constexpr int32_t SEEK_END_MODE = 2;

    static void       Initialise();
    static bool       IsSdMounted();
    static FILESTREAM OpenFile(const char* path, const char* mode = "rb");
    static int32_t    Read(FILESTREAM handle, void* buf, int32_t size);
    static bool       Seek(FILESTREAM handle, int32_t offset, int32_t origin);
    static uint32_t   Tell(FILESTREAM handle);
    static uint32_t   GetFileSize(FILESTREAM handle);
    static int32_t    CloseFile(FILESTREAM handle);

    /* Convenience helper: read an entire file (or up to maxBytes) directly into RAM/SDRAM */
    static uint32_t   LoadEntireFile(const char* path, void* dst, uint32_t maxBytes);
    static bool       FileExists(const char* path);
};
