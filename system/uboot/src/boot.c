#include <stddef.h>
#include <stdint.h>

#include "boot_config.h"
#include "chip.h"
#include "ClockManager.h"
#include "clock_config.h"

#define __boot_text__    __attribute__((section(".boot.text")))
#define __boot_ramcode__ __attribute__((section(".boot_f.ramcode")))
#define __noreturn__     __attribute__((noreturn))

#define FALLBACK_DEFAULT_ECLIC_BASE    0x0C000000UL
#define FALLBACK_DEFAULT_SYSTIMER_BASE 0x02000000UL

volatile uint32_t SystemCoreClock = 240000000;
volatile IRegion_Info_Type SystemIRegionInfo;

static uint32_t boot_rand_state = 0xACE1U;

__boot_text__ void irq_default_handler(void)
{
}

__boot_ramcode__ int rand(void)
{
    boot_rand_state ^= boot_rand_state << 13;
    boot_rand_state ^= boot_rand_state >> 17;
    boot_rand_state ^= boot_rand_state << 5;
    return (int)(boot_rand_state & 0x7FFFFFFFU);
}

__boot_ramcode__ void *memset(void *dst, int value, size_t len)
{
    uint8_t *ptr = (uint8_t *)dst;

    while (len--) {
        *ptr++ = (uint8_t)value;
    }

    return dst;
}

__boot_ramcode__ void *memcpy(void *dst, const void *src, size_t len)
{
    uint8_t *out = (uint8_t *)dst;
    const uint8_t *in = (const uint8_t *)src;

    while (len--) {
        *out++ = *in++;
    }

    return dst;
}

__boot_ramcode__ int memcmp(const void *lhs, const void *rhs, size_t len)
{
    const uint8_t *left = (const uint8_t *)lhs;
    const uint8_t *right = (const uint8_t *)rhs;

    while (len--) {
        if (*left != *right) {
            return *left - *right;
        }
        left++;
        right++;
    }

    return 0;
}

__boot_ramcode__ static void boot_get_iregion_info(volatile IRegion_Info_Type *iregion)
{
    unsigned long mcfg_info;

    if (iregion == NULL) {
        return;
    }

    mcfg_info = __RV_CSR_READ(CSR_MCFG_INFO);
    if (mcfg_info & MCFG_INFO_IREGION_EXIST) {
        iregion->iregion_base = (__RV_CSR_READ(CSR_MIRGB_INFO) >> 10) << 10;
        iregion->eclic_base = iregion->iregion_base + IREGION_ECLIC_OFS;
        iregion->systimer_base = iregion->iregion_base + IREGION_TIMER_OFS;
        iregion->smp_base = iregion->iregion_base + IREGION_SMP_OFS;
        iregion->idu_base = iregion->iregion_base + IREGION_IDU_OFS;
        return;
    }

    iregion->eclic_base = FALLBACK_DEFAULT_ECLIC_BASE;
    iregion->systimer_base = FALLBACK_DEFAULT_SYSTIMER_BASE;
}

__boot_ramcode__ static void boot_prepare_handoff(void)
{
    DisableDCache();
    DisableICache();
    MInvalDCache();
    __FENCE_I();
    __RWMB();
}

__boot_ramcode__ static void boot_jump_to_cp(uint32_t addr)
{
    __asm__ volatile("la sp, __StackTop\n\t" : : : "memory");
    __RV_CSR_CLEAR(CSR_MSTATUS, MSTATUS_MIE);
    boot_prepare_handoff();
    IP_CMN_SYS->REG_N300_CP_RST_ADDR.all = addr;
    IP_SYSCTRL->REG_SW_RESET_CP1.bit.CMNSW2CP_RST_EN = 1;
    IP_SYSCTRL->REG_SW_RESET_CP0.all = 0xCAFE000A;

    while (1) {
        __asm__ volatile("wfi");
    }
}

__boot_text__ __noreturn__ void boot_f(void)
{
    extern void scatload_boot_f(void);
    extern int32_t PSRAM_Initialize(uint32_t *read_delay, uint32_t *write_delay, uint8_t search);

    __RV_CSR_CLEAR(CSR_MSTATUS, MSTATUS_MIE);
    scatload_boot_f();

    IP_GPIOA->REG_INTREN.all = 0;
    IP_GPIOB->REG_INTREN.all = 0;

    SystemCoreClock = 240000000;
    boot_get_iregion_info(&SystemIRegionInfo);

#ifdef CONFIG_BOOT_EARLY_CLOCK_INIT
    BootClock_Init();
    SystemCoreClock = CRM_GetSrcFreq(CRM_IpSrcCoreClk);
    __FENCE_I();
#endif

#ifdef CONFIG_BOOT_EARLY_PSRAM_INIT
    {
        uint32_t rdly = 18;
        uint32_t wdly = 22;

        if (PSRAM_Initialize(&rdly, &wdly, 1) != 0) {
            __builtin_trap();
        }
    }
#endif

#if CONFIG_BOOT_APP_CORE_CP
    boot_jump_to_cp(boot_default_app_addr_get());
#else
    boot_prepare_handoff();
    ((void (*)(void))boot_default_app_addr_get())();
#endif

    while (1) {
        __asm__ volatile("wfi");
    }
}
