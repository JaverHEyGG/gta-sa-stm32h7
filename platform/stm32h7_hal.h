#pragma once
/* ============================================================================
 * STM32H743 Hardware Abstraction Layer (ST RM0433 Exact Addresses)
 * Compatible with real STM32H743 silicon and JaverHEyGG/stm32h7-emulator
 * ============================================================================ */
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define __IO volatile

/* Section placement macros for STM32H743 multi-domain memory architecture */
#define GTA_ITCM_FUNC __attribute__((section(".itcm"), noinline))
#define GTA_DTCM_BSS  __attribute__((section(".dtcm_bss"), aligned(4)))
#define GTA_RAM_D1    __attribute__((section(".ram_d1"), aligned(32)))
#define GTA_RAM_D2    __attribute__((section(".ram_d2"), aligned(32)))
#define GTA_RAM_D3    __attribute__((section(".ram_d3"), aligned(32)))
#define GTA_BKPSRAM   __attribute__((section(".bkpsram"), aligned(4)))
#define GTA_SDRAM     __attribute__((section(".sdram"), aligned(32)))

/* Cortex-M7 Core Peripherals */
typedef struct {
    __IO uint32_t CPUID;
    __IO uint32_t ICSR;
    __IO uint32_t VTOR;
    __IO uint32_t AIRCR;
    __IO uint32_t SCR;
    __IO uint32_t CCR;
    __IO uint8_t  SHPR[12];
    __IO uint32_t SHCSR;
    __IO uint32_t CFSR;
    __IO uint32_t HFSR;
    __IO uint32_t DFSR;
    __IO uint32_t MMFAR;
    __IO uint32_t BFAR;
    __IO uint32_t AFSR;
    uint32_t RESERVED0[18];
    __IO uint32_t CPACR;
} SCB_Type;

typedef struct {
    __IO uint32_t CTRL;
    __IO uint32_t LOAD;
    __IO uint32_t VAL;
    __IO uint32_t CALIB;
} SysTick_Type;

typedef struct {
    __IO uint32_t ISER[8];
    uint32_t RESERVED0[24];
    __IO uint32_t ICER[8];
    uint32_t RESERVED1[24];
    __IO uint32_t ISPR[8];
    uint32_t RESERVED2[24];
    __IO uint32_t ICPR[8];
    uint32_t RESERVED3[24];
    __IO uint32_t IABR[8];
    uint32_t RESERVED4[56];
    __IO uint8_t  IP[240];
} NVIC_Type;

typedef struct {
    __IO uint32_t CTRL;
    __IO uint32_t CYCCNT;
} DWT_Type;

#define SCB             ((SCB_Type *)     0xE000ED00UL)
#define SysTick         ((SysTick_Type *) 0xE000E010UL)
#define NVIC            ((NVIC_Type *)    0xE000E100UL)
#define DWT             ((DWT_Type *)     0xE0001000UL)
#define CoreDebug_DEMCR (*(__IO uint32_t *)0xE000EDFCUL)
#define ITM_PORT0       (*(__IO uint32_t *)0xE0000000UL)

static inline void NVIC_EnableIRQ(int irqn) { NVIC->ISER[irqn >> 5] = (1UL << (irqn & 31)); }
static inline void __enable_irq(void)  { __asm volatile ("cpsie i" ::: "memory"); }
static inline void __disable_irq(void) { __asm volatile ("cpsid i" ::: "memory"); }
static inline void __WFI(void)         { __asm volatile ("wfi" ::: "memory"); }
static inline void __DSB(void)         { __asm volatile ("dsb 0xF" ::: "memory"); }
static inline void __ISB(void)         { __asm volatile ("isb 0xF" ::: "memory"); }

/* STM32H743 Peripherals (RM0433) */
#define UID_BASE        0x1FF1E800UL
#define FLASHSIZE_BASE  0x1FF1E880UL

typedef struct {
    __IO uint32_t CR1, CSR1, CR2, CR3, CPUCR, RESERVED0, D3CR;
} PWR_TypeDef;

typedef struct {
    __IO uint32_t CR, HSICFGR, CRRCR, CSICFGR, CFGR, RESERVED0;
    __IO uint32_t D1CFGR, D2CFGR, D3CFGR, RESERVED1;
    __IO uint32_t PLLCKSELR, PLLCFGR, PLL1DIVR, PLL1FRACR;
    __IO uint32_t PLL2DIVR, PLL2FRACR, PLL3DIVR, PLL3FRACR;
    uint32_t RESERVED2[35];
    __IO uint32_t AHB3ENR, AHB1ENR, AHB2ENR, AHB4ENR;
    __IO uint32_t APB3ENR, APB1LENR, APB1HENR, APB2ENR, APB4ENR;
} RCC_TypeDef;

typedef struct { __IO uint32_t ACR; } FLASH_TypeDef;

typedef struct {
    uint32_t RESERVED0;
    __IO uint32_t PMCR, EXTICR[4], RESERVED1[2], CCCSR, RESERVED2[2], PWRCR;
} SYSCFG_TypeDef;

typedef struct {
    __IO uint32_t MODER, OTYPER, OSPEEDR, PUPDR, IDR, ODR, BSRR, LCKR, AFR[2];
} GPIO_TypeDef;

typedef struct {
    __IO uint32_t CR1, CR2, CR3, BRR, GTPR, RTOR, RQR, ISR, ICR, RDR, TDR, PRESC;
} USART_TypeDef;

typedef struct {
    __IO uint32_t CR1, CR2, SMCR, DIER, SR, EGR, CCMR1, CCMR2, CCER;
    __IO uint32_t CNT, PSC, ARR, RCR, CCR1, CCR2, CCR3, CCR4, BDTR;
} TIM_TypeDef;

typedef struct { __IO uint32_t CR, SR, DR; } RNG_TypeDef;

typedef struct {
    __IO uint32_t CR, NDTR, PAR, M0AR, M1AR, FCR;
} DMA_Stream_TypeDef;

typedef struct {
    __IO uint32_t LISR, HISR, LIFCR, HIFCR;
    DMA_Stream_TypeDef STREAM[8];
} DMA_TypeDef;

/* LTDC LCD-TFT Display Controller (0x50001000, ST RM0433) */
typedef struct {
    uint32_t RESERVED0[2];
    __IO uint32_t SSCR;      /* 0x08 */
    __IO uint32_t BPCR;      /* 0x0C */
    __IO uint32_t AWCR;      /* 0x10 */
    __IO uint32_t TWCR;      /* 0x14 */
    __IO uint32_t GCR;       /* 0x18 */
    uint32_t RESERVED1[2];
    __IO uint32_t SRCR;      /* 0x24 */
    uint32_t RESERVED2;
    __IO uint32_t BCCR;      /* 0x2C */
    uint32_t RESERVED3;
    __IO uint32_t IER;       /* 0x34 */
    __IO uint32_t ISR;       /* 0x38 */
    __IO uint32_t ICR;       /* 0x3C */
    __IO uint32_t LIPCR;     /* 0x40 */
    __IO uint32_t CPSR;      /* 0x44 */
    __IO uint32_t CDSR;      /* 0x48 */
    uint32_t RESERVED4[14];
    /* Layer 1 (offset 0x84) */
    __IO uint32_t L1CR;      /* 0x84 */
    __IO uint32_t L1WHPCR;   /* 0x88 */
    __IO uint32_t L1WVPCR;   /* 0x8C */
    __IO uint32_t L1CKCR;    /* 0x90 */
    __IO uint32_t L1PFCR;    /* 0x94 (2 = RGB565) */
    __IO uint32_t L1CACR;    /* 0x98 */
    __IO uint32_t L1DCCR;    /* 0x9C */
    __IO uint32_t L1BFCR;    /* 0xA0 */
    uint32_t RESERVED5[2];
    __IO uint32_t L1CFBAR;   /* 0xAC Framebuffer Address */
    __IO uint32_t L1CFBLR;   /* 0xB0 Line Length & Pitch */
    __IO uint32_t L1CFBLNR;  /* 0xB4 Line Number */
} LTDC_TypeDef;

/* DMA2D Chrom-ART Accelerator (0x52001000, ST RM0433) */
typedef struct {
    __IO uint32_t CR, ISR, IFCR, FGMAR, FGOR, BGMAR, BGOR;
    __IO uint32_t FGPFCCR, FGCOLR, BGPFCCR, BGCOLR, FGCMAR, BGCMAR;
    __IO uint32_t OPFCCR, OCOLR, OMAR, OOR, NLR, LWR, AMTCR;
} DMA2D_TypeDef;

/* SDMMC1 Controller + Virtual SD Card Host-FS DMA & Live Gamepad MMIO (0x52007000) */
typedef struct {
    __IO uint32_t POWER;        /* 0x00 */
    __IO uint32_t CLKCR;        /* 0x04 */
    __IO uint32_t ARGR;         /* 0x08 */
    __IO uint32_t CMDR;         /* 0x0C */
    uint32_t      RESERVED0[9]; /* 0x10..0x30 */
    __IO uint32_t STAR;         /* 0x34 */
    uint32_t      RESERVED1[50];/* 0x38..0xFC */
    __IO uint32_t VFS_STATUS;   /* 0x100 bit 0 = SD card mounted */
    __IO uint32_t VFS_CMD;      /* 0x104 1=OPEN, 2=READ, 3=CLOSE, 4=STAT */
    __IO uint32_t VFS_ARG0;     /* 0x108 Guest RAM/SDRAM pointer (path or DMA dst) */
    __IO uint32_t VFS_ARG1;     /* 0x10C Byte offset */
    __IO uint32_t VFS_ARG2;     /* 0x110 Byte length */
    __IO uint32_t VFS_HANDLE;   /* 0x114 File handle [1..16] */
    __IO uint32_t VFS_RESULT;   /* 0x118 File size / bytes read / 0xFFFFFFFF error */
    uint32_t      RESERVED2[2]; /* 0x11C..0x120 */
    __IO uint32_t GAMEPAD_MASK; /* 0x124 Live simultaneous key bitmask */
} SDMMC1_TypeDef;

#define GAMEPAD_KEY_W      (1UL << 0)
#define GAMEPAD_KEY_S      (1UL << 1)
#define GAMEPAD_KEY_A      (1UL << 2)
#define GAMEPAD_KEY_D      (1UL << 3)
#define GAMEPAD_KEY_SPACE  (1UL << 4)
#define GAMEPAD_KEY_SHIFT  (1UL << 5)
#define GAMEPAD_KEY_F      (1UL << 6)
#define GAMEPAD_KEY_E      (1UL << 7)
#define GAMEPAD_KEY_LEFT   (1UL << 8)
#define GAMEPAD_KEY_RIGHT  (1UL << 9)
#define GAMEPAD_KEY_UP     (1UL << 10)
#define GAMEPAD_KEY_DOWN   (1UL << 11)
#define GAMEPAD_KEY_C      (1UL << 12)
#define GAMEPAD_KEY_T      (1UL << 13)
#define GAMEPAD_KEY_V      (1UL << 14)
#define GAMEPAD_KEY_P      (1UL << 15)
#define GAMEPAD_KEY_Q      (1UL << 16)
#define GAMEPAD_KEY_J      (1UL << 17)

#define PWR     ((PWR_TypeDef *)   0x58024800UL)
#define RCC     ((RCC_TypeDef *)   0x58024400UL)
#define FLASH   ((FLASH_TypeDef *) 0x52002000UL)
#define SYSCFG  ((SYSCFG_TypeDef *)0x58000400UL)
#define GPIOA   ((GPIO_TypeDef *)  0x58020000UL)
#define GPIOB   ((GPIO_TypeDef *)  0x58020400UL)
#define GPIOC   ((GPIO_TypeDef *)  0x58020800UL)
#define GPIOD   ((GPIO_TypeDef *)  0x58020C00UL)
#define GPIOE   ((GPIO_TypeDef *)  0x58021000UL)
#define USART1  ((USART_TypeDef *) 0x40011000UL)
#define USART2  ((USART_TypeDef *) 0x40004400UL)
#define USART3  ((USART_TypeDef *) 0x40004800UL)
#define TIM1    ((TIM_TypeDef *)   0x40010000UL)
#define TIM2    ((TIM_TypeDef *)   0x40000000UL)
#define TIM3    ((TIM_TypeDef *)   0x40000400UL)
#define RNG     ((RNG_TypeDef *)   0x48021800UL)
#define DMA1    ((DMA_TypeDef *)   0x40020000UL)
#define DMA2    ((DMA_TypeDef *)   0x40020400UL)
#define LTDC    ((LTDC_TypeDef *)  0x50001000UL)
#define DMA2D   ((DMA2D_TypeDef *) 0x52001000UL)
#define SDMMC1  ((SDMMC1_TypeDef *)0x52007000UL)

/* Hardware clock, UART, LTDC, DMA2D, SDMMC1, and timing helpers */
void     stm32h7_init_system_480mhz(void);
void     stm32h7_ltdc_init(uint32_t width, uint32_t height, uint32_t fb_addr);
void     stm32h7_ltdc_set_fb(uint32_t fb_addr);
void     stm32h7_dma2d_fill16(uint16_t* dst, uint16_t width, uint16_t height, uint16_t stride_px, uint16_t color16);
void     stm32h7_dma2d_copy16(uint16_t* dst, const uint16_t* src, uint16_t width, uint16_t height, uint16_t dst_stride_px, uint16_t src_stride_px);
int      stm32h7_sd_is_mounted(void);
uint32_t stm32h7_sd_open(const char* rel_path, uint32_t* out_size);
uint32_t stm32h7_sd_read(uint32_t handle, void* dst, uint32_t offset, uint32_t len);
void     stm32h7_sd_close(uint32_t handle);
uint32_t stm32h7_sd_stat(const char* rel_path);
uint32_t stm32h7_gamepad_mask(void);
uint32_t stm32h7_get_cycles(void);
uint32_t stm32h7_get_time_ms(void);
uint32_t stm32h7_hw_rng32(void);

void     uart_putc(char c);
void     uart_puts(const char *s);
void     uart_put_u32(uint32_t v);
void     uart_put_i32(int32_t v);
void     uart_put_hex(uint32_t v);
void     uart_put_f32(float val, int decimals);
int      uart_rx_available(void);
int      uart_getc_nonblock(void);

#ifdef __cplusplus
}
#endif
