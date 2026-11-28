/* ============================================================================
 * STM32H743 Cortex-M7 Bare-Metal C++20 Startup & Hardware HAL
 * ============================================================================ */
#include "stm32h7_hal.h"

extern "C" {

extern uint32_t _estack;
extern uint32_t _siitcm, _sitcm, _eitcm;
extern uint32_t _sidata, _sdata, _edata;
extern uint32_t _sbss, _ebss;
extern uint32_t _sram_d1, _eram_d1;
extern uint32_t _sram_d2, _eram_d2;
extern uint32_t _sram_d3, _eram_d3;

typedef void (*init_fn_t)(void);
extern init_fn_t __preinit_array_start[];
extern init_fn_t __preinit_array_end[];
extern init_fn_t __init_array_start[];
extern init_fn_t __init_array_end[];

int main(void);

static volatile uint32_t g_systick_ms = 0;

void SysTick_Handler(void) {
    g_systick_ms = g_systick_ms + 1u;
}

void Default_Handler(void) {
    while (1) { __WFI(); }
}

void HardFault_Handler(void) {
    uart_puts("\n[STM32H7 HARDFAULT] CFSR=");
    uart_put_hex(SCB->CFSR);
    uart_puts(" HFSR=");
    uart_put_hex(SCB->HFSR);
    uart_puts(" BFAR=");
    uart_put_hex(SCB->BFAR);
    uart_puts("\n");
    while (1) { __WFI(); }
}

static void zero_range(uint32_t *start, uint32_t *end) {
    while (start < end) {
        *start++ = 0;
    }
}

static void copy_range(uint32_t *src, uint32_t *dst, uint32_t *dst_end) {
    while (dst < dst_end) {
        *dst++ = *src++;
    }
}

void Reset_Handler(void) {
    /* 1. Enable Hardware FPU (CP10 & CP11 full access) */
    SCB->CPACR |= (0xFUL << 20);
    __DSB();
    __ISB();

    /* 2. Copy hot rasterizer/physics code from Flash to zero-wait-state ITCM RAM */
    copy_range(&_siitcm, &_sitcm, &_eitcm);

    /* 3. Copy .data from Flash LMA to DTCM RAM */
    copy_range(&_sidata, &_sdata, &_edata);

    /* 4. Zero-initialize all SRAM domains (.bss DTCM, D1 AXI, D2, D3) */
    zero_range(&_sbss, &_ebss);
    zero_range(&_sram_d1, &_eram_d1);
    zero_range(&_sram_d2, &_eram_d2);
    zero_range(&_sram_d3, &_eram_d3);

    /* 5. Run C++ static/global constructors */
    for (init_fn_t *fn = __preinit_array_start; fn < __preinit_array_end; ++fn) {
        (*fn)();
    }
    for (init_fn_t *fn = __init_array_start; fn < __init_array_end; ++fn) {
        (*fn)();
    }

    /* 6. Enter GTA:SA STM32H743 main() */
    main();

    while (1) { __WFI(); }
}

#define WEAK_HANDLER(name) void name(void) __attribute__((weak, alias("Default_Handler")))
WEAK_HANDLER(NMI_Handler);
WEAK_HANDLER(MemManage_Handler);
WEAK_HANDLER(BusFault_Handler);
WEAK_HANDLER(UsageFault_Handler);
WEAK_HANDLER(SVC_Handler);
WEAK_HANDLER(DebugMon_Handler);
WEAK_HANDLER(PendSV_Handler);
WEAK_HANDLER(EXTI0_IRQHandler);
WEAK_HANDLER(TIM1_UP_IRQHandler);
WEAK_HANDLER(TIM2_IRQHandler);
WEAK_HANDLER(TIM3_IRQHandler);
WEAK_HANDLER(USART1_IRQHandler);
WEAK_HANDLER(USART2_IRQHandler);
WEAK_HANDLER(USART3_IRQHandler);
WEAK_HANDLER(EXTI15_10_IRQHandler);
WEAK_HANDLER(LTDC_IRQHandler);

typedef void (*irq_fn_t)(void);

__attribute__((section(".isr_vector"), used))
const irq_fn_t g_pfnVectors[16 + 96] = {
    (irq_fn_t)&_estack,
    Reset_Handler,
    NMI_Handler,
    HardFault_Handler,
    MemManage_Handler,
    BusFault_Handler,
    UsageFault_Handler,
    0, 0, 0, 0,
    SVC_Handler,
    DebugMon_Handler,
    0,
    PendSV_Handler,
    SysTick_Handler,
    /* External IRQs 0..95 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 0..3 */
    Default_Handler, Default_Handler, EXTI0_IRQHandler, Default_Handler, /* 4..7 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 8..11 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 12..15 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 16..19 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 20..23 */
    Default_Handler, TIM1_UP_IRQHandler, Default_Handler, Default_Handler, /* 24..27 */
    TIM2_IRQHandler, TIM3_IRQHandler, Default_Handler, Default_Handler, /* 28..31 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 32..35 */
    Default_Handler, USART1_IRQHandler, USART2_IRQHandler, USART3_IRQHandler, /* 36..39 */
    EXTI15_10_IRQHandler, Default_Handler, Default_Handler, Default_Handler, /* 40..43 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 44..47 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 48..51 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 52..55 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 56..59 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 60..63 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 64..67 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 68..71 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 72..75 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 76..79 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 80..83 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, /* 84..87 */
    LTDC_IRQHandler, Default_Handler, Default_Handler, Default_Handler, /* 88..91 */
    Default_Handler, Default_Handler, Default_Handler, Default_Handler  /* 92..95 */
};

/* ============================================================================
 * STM32H743 480 MHz PLL1, SysTick, DWT, TIM2, RNG, GPIO, USART3, LTDC
 * ============================================================================ */
void stm32h7_init_system_480mhz(void) {
    /* 1. Power LDO + VOS1 + SYSCFG VOS0 overdrive (480 MHz Rev V) */
    PWR->CR3 = (PWR->CR3 & ~0x7UL) | 0x2UL;
    while ((PWR->CSR1 & (1UL << 13)) == 0) {}
    PWR->D3CR = (3UL << 14);
    while ((PWR->D3CR & (1UL << 13)) == 0) {}
    RCC->APB4ENR |= (1UL << 1); /* SYSCFGEN */
    SYSCFG->PWRCR |= 1UL;       /* ODEN -> VOS0 */
    while ((PWR->D3CR & (1UL << 13)) == 0) {}

    /* 2. HSE 25 MHz */
    RCC->CR |= (1UL << 16);
    while ((RCC->CR & (1UL << 17)) == 0) {}

    /* 3. PLL1: 25 MHz / 5 = 5 MHz -> * 192 = 960 MHz VCO -> / 2 = 480 MHz */
    RCC->PLLCKSELR = (2UL << 0) | (5UL << 4);
    RCC->PLLCFGR   = (2UL << 2) | (1UL << 16);
    RCC->PLL1DIVR  = ((192UL - 1UL) << 0) | ((2UL - 1UL) << 9) | ((4UL - 1UL) << 16) | ((2UL - 1UL) << 24);
    RCC->CR |= (1UL << 24);
    while ((RCC->CR & (1UL << 25)) == 0) {}

    /* 4. Flash 4 wait states & bus prescalers (CPU=480MHz, HCLK=240MHz, APB=120MHz) */
    FLASH->ACR  = (FLASH->ACR & ~0xFUL) | 4UL;
    RCC->D1CFGR = (0UL << 8) | (4UL << 4) | (8UL << 0);
    RCC->D2CFGR = (4UL << 8) | (4UL << 4);
    RCC->D3CFGR = (4UL << 4);

    /* 5. Switch SYSCLK to PLL1 */
    RCC->CFGR = (RCC->CFGR & ~7UL) | 3UL;
    while (((RCC->CFGR >> 3) & 7UL) != 3UL) {}

    /* 6. Enable DWT Cycle Counter */
    CoreDebug_DEMCR |= (1UL << 24);
    DWT->CYCCNT = 0;
    DWT->CTRL |= 1UL;

    /* 7. Enable SysTick at 1000 Hz (480,000 cycles per ms) */
    SysTick->LOAD = 480000UL - 1UL;
    SysTick->VAL  = 0;
    SysTick->CTRL = 7UL; /* ENABLE | TICKINT | CLKSOURCE */

    /* 8. Enable GPIOB/C/E (Nucleo-H743ZI LEDs PB0/PE1/PB14 & Button PC13) */
    RCC->AHB4ENR |= (1UL << 1) | (1UL << 2) | (1UL << 4);
    GPIOB->MODER = (GPIOB->MODER & ~(3UL << 0))  | (1UL << 0);   /* PB0 output */
    GPIOB->MODER = (GPIOB->MODER & ~(3UL << 28)) | (1UL << 28);  /* PB14 output */
    GPIOE->MODER = (GPIOE->MODER & ~(3UL << 2))  | (1UL << 2);   /* PE1 output */
    GPIOC->MODER = (GPIOC->MODER & ~(3UL << 26));                /* PC13 input */

    /* 9. Enable Hardware RNG */
    RCC->AHB2ENR |= (1UL << 6);
    RNG->CR |= (1UL << 2); /* RNGEN */

    /* 10. Enable TIM2 as 1 MHz microsecond free-running timer (240 MHz / 240) */
    RCC->APB1LENR |= (1UL << 0);
    TIM2->PSC = 240UL - 1UL;
    TIM2->ARR = 0xFFFFFFFFUL;
    TIM2->EGR = 1UL;
    TIM2->CR1 = 1UL;

    /* 11. Enable USART3 at 115200 baud (PCLK1 = 120 MHz) */
    RCC->APB1LENR |= (1UL << 18);
    USART3->CR1 = 0;
    USART3->BRR = 120000000UL / 115200UL;
    USART3->CR1 = (1UL << 0) | (1UL << 2) | (1UL << 3);

    __enable_irq();
}

void stm32h7_ltdc_init(uint32_t width, uint32_t height, uint32_t fb_addr) {
    /* Configure authentic ST RM0433 LTDC registers for RGB565 panel */
    RCC->APB3ENR |= (1UL << 3); /* LTDCEN */
    LTDC->SSCR = (9UL << 16) | 1UL;
    LTDC->BPCR = (19UL << 16) | 3UL;
    LTDC->AWCR = ((19UL + width) << 16) | (3UL + height);
    LTDC->TWCR = ((29UL + width) << 16) | (7UL + height);
    LTDC->BCCR = 0x00101828UL;

    LTDC->L1WHPCR = ((20UL + width - 1UL) << 16) | 20UL;
    LTDC->L1WVPCR = ((4UL + height - 1UL) << 16) | 4UL;
    LTDC->L1PFCR  = 2UL; /* RGB565 */
    LTDC->L1CACR  = 255UL;
    LTDC->L1CFBAR = fb_addr;
    LTDC->L1CFBLR = ((width * 2UL) << 16) | (width * 2UL + 7UL);
    LTDC->L1CFBLNR = height;
    LTDC->L1CR    = 1UL; /* LEN */
    LTDC->SRCR    = 1UL; /* IMR */
    LTDC->GCR     = 1UL; /* LTDCEN */
}

void stm32h7_ltdc_set_fb(uint32_t fb_addr) {
    LTDC->L1CFBAR = fb_addr;
    LTDC->SRCR    = 1UL; /* Immediate reload */
}

void stm32h7_dma2d_fill16(uint16_t* dst, uint16_t width, uint16_t height, uint16_t stride_px, uint16_t color16) {
    if (!dst || width == 0 || height == 0) return;
    RCC->AHB3ENR |= (1UL << 4); /* DMA2DEN */
    DMA2D->OPFCCR = 2UL; /* RGB565 */
    DMA2D->OCOLR  = (uint32_t)color16;
    DMA2D->OMAR   = (uint32_t)(uintptr_t)dst;
    DMA2D->OOR    = (stride_px >= width) ? (uint32_t)(stride_px - width) : 0UL;
    DMA2D->NLR    = ((uint32_t)width << 16) | (uint32_t)height;
    DMA2D->CR     = (3UL << 16) | 1UL; /* R2M | START */
    while (DMA2D->CR & 1UL) {}
}

void stm32h7_dma2d_copy16(uint16_t* dst, const uint16_t* src, uint16_t width, uint16_t height, uint16_t dst_stride_px, uint16_t src_stride_px) {
    if (!dst || !src || width == 0 || height == 0) return;
    RCC->AHB3ENR |= (1UL << 4); /* DMA2DEN */
    DMA2D->FGPFCCR = 2UL;
    DMA2D->OPFCCR  = 2UL;
    DMA2D->FGMAR   = (uint32_t)(uintptr_t)src;
    DMA2D->FGOR    = (src_stride_px >= width) ? (uint32_t)(src_stride_px - width) : 0UL;
    DMA2D->OMAR    = (uint32_t)(uintptr_t)dst;
    DMA2D->OOR     = (dst_stride_px >= width) ? (uint32_t)(dst_stride_px - width) : 0UL;
    DMA2D->NLR     = ((uint32_t)width << 16) | (uint32_t)height;
    DMA2D->CR      = (0UL << 16) | 1UL; /* M2M | START */
    while (DMA2D->CR & 1UL) {}
}

int stm32h7_sd_is_mounted(void) {
    return (SDMMC1->VFS_STATUS & 1UL) != 0;
}

uint32_t stm32h7_sd_open(const char* rel_path, uint32_t* out_size) {
    if (!rel_path || !stm32h7_sd_is_mounted()) return 0;
    SDMMC1->VFS_ARG0 = (uint32_t)(uintptr_t)rel_path;
    SDMMC1->VFS_CMD  = 1UL; /* CMD_OPEN */
    uint32_t res = SDMMC1->VFS_RESULT;
    if (res == 0xFFFFFFFFUL) return 0;
    if (out_size) *out_size = res;
    return SDMMC1->VFS_HANDLE;
}

uint32_t stm32h7_sd_read(uint32_t handle, void* dst, uint32_t offset, uint32_t len) {
    if (handle == 0 || !dst || len == 0) return 0;
    SDMMC1->VFS_HANDLE = handle;
    SDMMC1->VFS_ARG0   = (uint32_t)(uintptr_t)dst;
    SDMMC1->VFS_ARG1   = offset;
    SDMMC1->VFS_ARG2   = len;
    SDMMC1->VFS_CMD    = 2UL; /* CMD_READ */
    uint32_t res = SDMMC1->VFS_RESULT;
    return (res == 0xFFFFFFFFUL) ? 0UL : res;
}

void stm32h7_sd_close(uint32_t handle) {
    if (handle == 0) return;
    SDMMC1->VFS_HANDLE = handle;
    SDMMC1->VFS_CMD    = 3UL; /* CMD_CLOSE */
}

uint32_t stm32h7_sd_stat(const char* rel_path) {
    if (!rel_path || !stm32h7_sd_is_mounted()) return 0xFFFFFFFFUL;
    SDMMC1->VFS_ARG0 = (uint32_t)(uintptr_t)rel_path;
    SDMMC1->VFS_CMD  = 4UL; /* CMD_STAT */
    return SDMMC1->VFS_RESULT;
}

uint32_t stm32h7_gamepad_mask(void) {
    return SDMMC1->GAMEPAD_MASK;
}

uint32_t stm32h7_get_cycles(void) {
    return DWT->CYCCNT;
}

uint32_t stm32h7_get_time_ms(void) {
    return g_systick_ms;
}

uint32_t stm32h7_hw_rng32(void) {
    if (RNG->SR & 1UL) {
        return RNG->DR;
    }
    return DWT->CYCCNT ^ (TIM2->CNT * 2654435761UL);
}

void uart_putc(char c) {
    while ((USART3->ISR & (1UL << 7)) == 0) {}
    USART3->TDR = (uint8_t)c;
}

void uart_puts(const char *s) {
    while (*s) {
        if (*s == '\n') uart_putc('\r');
        uart_putc(*s++);
    }
}

void uart_put_u32(uint32_t v) {
    char buf[12];
    int i = 0;
    if (v == 0) { uart_putc('0'); return; }
    while (v > 0) { buf[i++] = (char)('0' + (v % 10)); v /= 10; }
    while (i > 0) uart_putc(buf[--i]);
}

void uart_put_i32(int32_t v) {
    if (v < 0) {
        uart_putc('-');
        uart_put_u32((uint32_t)(-(int64_t)v));
    } else {
        uart_put_u32((uint32_t)v);
    }
}

void uart_put_hex(uint32_t v) {
    static const char hex[] = "0123456789ABCDEF";
    uart_puts("0x");
    for (int i = 28; i >= 0; i -= 4) uart_putc(hex[(v >> i) & 0xFU]);
}

void uart_put_f32(float val, int decimals) {
    if (val < 0.0f) { uart_putc('-'); val = -val; }
    uint32_t ipart = (uint32_t)val;
    uart_put_u32(ipart);
    if (decimals > 0) {
        uart_putc('.');
        float frac = val - (float)ipart;
        for (int i = 0; i < decimals; ++i) {
            frac *= 10.0f;
            int d = (int)frac;
            if (d < 0) d = 0;
            if (d > 9) d = 9;
            uart_putc((char)('0' + d));
            frac -= (float)d;
        }
    }
}

int uart_rx_available(void) {
    return (USART3->ISR & (1UL << 5)) != 0; /* RXNE */
}

int uart_getc_nonblock(void) {
    if ((USART3->ISR & (1UL << 5)) == 0) return -1;
    return (int)(USART3->RDR & 0xFFU);
}

} /* extern "C" */
