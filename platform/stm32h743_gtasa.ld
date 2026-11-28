/* ============================================================================
 * GTA: San Andreas STM32H743ZI/VI Multi-Domain Linker Script
 * Authentic ST RM0433 memory map: runs identically on real STM32H743 hardware
 * and JaverHEyGG/stm32h7-emulator (https://github.com/JaverHEyGG/stm32h7-emulator)
 * ============================================================================ */
ENTRY(Reset_Handler)

MEMORY
{
    ITCMRAM (xrw) : ORIGIN = 0x00000000, LENGTH = 64K
    FLASH   (rx)  : ORIGIN = 0x08000000, LENGTH = 2048K
    DTCMRAM (xrw) : ORIGIN = 0x20000000, LENGTH = 128K
    RAM_D1  (xrw) : ORIGIN = 0x24000000, LENGTH = 512K
    RAM_D2  (xrw) : ORIGIN = 0x30000000, LENGTH = 288K
    RAM_D3  (xrw) : ORIGIN = 0x38000000, LENGTH = 64K
    BKPSRAM (xrw) : ORIGIN = 0x38800000, LENGTH = 4K
    SDRAM   (xrw) : ORIGIN = 0xC0000000, LENGTH = 64M
}

_estack = ORIGIN(DTCMRAM) + LENGTH(DTCMRAM);
_min_stack_size = 0x4000; /* 16 KB reserved stack in DTCM */

SECTIONS
{
    .isr_vector :
    {
        . = ALIGN(4);
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } >FLASH

    /* Zero-wait-state hot functions copied to ITCM RAM at Reset_Handler */
    _siitcm = LOADADDR(.itcm);
    .itcm :
    {
        . = ALIGN(4);
        _sitcm = .;
        *(.itcm)
        *(.itcm*)
        . = ALIGN(4);
        _eitcm = .;
    } >ITCMRAM AT> FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text)
        *(.text*)
        *(.rodata)
        *(.rodata*)
        *(.ARM.extab* .gnu.linkonce.armextab.*)
        . = ALIGN(4);
    } >FLASH

    .ARM.exidx :
    {
        __exidx_start = .;
        *(.ARM.exidx* .gnu.linkonce.armexidx.*)
        __exidx_end = .;
    } >FLASH

    .preinit_array :
    {
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array*))
        PROVIDE_HIDDEN(__preinit_array_end = .);
    } >FLASH

    .init_array :
    {
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT(.init_array.*)))
        KEEP(*(.init_array*))
        PROVIDE_HIDDEN(__init_array_end = .);
    } >FLASH

    .fini_array :
    {
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(SORT(.fini_array.*)))
        KEEP(*(.fini_array*))
        PROVIDE_HIDDEN(__fini_array_end = .);
    } >FLASH

    _etext = .;

    /* Initialized data in DTCM RAM (zero-wait-state hot variables) */
    _sidata = LOADADDR(.data);
    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data)
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } >DTCMRAM AT> FLASH

    /* Zero-initialized hot data & Z-buffer in DTCM RAM */
    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.dtcm_bss)
        *(.dtcm_bss*)
        *(.bss)
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } >DTCMRAM

    /* Reserve stack guard in DTCM so linker fails loudly on DTCM overflow */
    ._user_stack (NOLOAD) :
    {
        . = ALIGN(8);
        . = . + _min_stack_size;
        . = ALIGN(8);
    } >DTCMRAM

    /* AXI SRAM (D1, 512 KB): RGB565 framebuffers, textures, entity/vehicle/ped pools */
    .ram_d1 (NOLOAD) :
    {
        . = ALIGN(32);
        _sram_d1 = .;
        *(.ram_d1)
        *(.ram_d1*)
        . = ALIGN(4);
        _eram_d1 = .;
    } >RAM_D1

    /* SRAM1/2/3 (D2, 288 KB): RenderWare geometry/clump/collision pool, world sectors */
    .ram_d2 (NOLOAD) :
    {
        . = ALIGN(32);
        _sram_d2 = .;
        *(.ram_d2)
        *(.ram_d2*)
        . = ALIGN(4);
        _eram_d2 = .;
    } >RAM_D2

    /* SRAM4 (D3, 64 KB): SCM VM script heap & audio scratchpad */
    .ram_d3 (NOLOAD) :
    {
        . = ALIGN(32);
        _sram_d3 = .;
        *(.ram_d3)
        *(.ram_d3*)
        . = ALIGN(4);
        _eram_d3 = .;
    } >RAM_D3

    /* Backup SRAM (4 KB): persistent GTA:SA savegame slot (NOT zeroed on boot!) */
    .bkpsram (NOLOAD) :
    {
        . = ALIGN(4);
        *(.bkpsram)
        *(.bkpsram*)
    } >BKPSRAM

    /* External FMC Bank 1 SDRAM (64 MB @ 0xC0000000): Streamed GTA:SA DFF/TXD/COL/IMG/SCM */
    .sdram (NOLOAD) :
    {
        . = ALIGN(32);
        _ssdram = .;
        *(.sdram)
        *(.sdram*)
        . = ALIGN(32);
        _esdram = .;
    } >SDRAM
}
