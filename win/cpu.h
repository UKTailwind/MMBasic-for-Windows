/* In place of CMSIS's cmsis_gcc.h: the ARM's special registers and instructions. */
#ifndef __CMSIS_GCC_H
#define __CMSIS_GCC_H
#include <stdint.h>
#ifndef __ASM
#define __ASM __asm
#endif
#define __INLINE inline
#define __STATIC_INLINE static inline
#define __STATIC_FORCEINLINE __attribute__((always_inline)) static inline
#define __NO_RETURN __attribute__((__noreturn__))
#define __USED __attribute__((used))
#define __WEAK __attribute__((weak))
#define __PACKED __attribute__((packed, aligned(1)))
#define __PACKED_STRUCT struct __attribute__((packed, aligned(1)))
#define __PACKED_UNION union __attribute__((packed, aligned(1)))
#define __ALIGNED(x) __attribute__((aligned(x)))
#define __RESTRICT __restrict
#define __COMPILER_BARRIER() __asm volatile("" ::: "memory")
#define __NO_INIT
#define __UNALIGNED_UINT16_READ(a) (*(const uint16_t *)(a))
#define __UNALIGNED_UINT16_WRITE(a, v) (*(uint16_t *)(a) = (v))
#define __UNALIGNED_UINT32_READ(a) (*(const uint32_t *)(a))
#define __UNALIGNED_UINT32_WRITE(a, v) (*(uint32_t *)(a) = (v))

/* Interrupts: win/os.c's interrupt thread stops the interpreter's thread while a handler runs, and looks at these first */
extern volatile uint32_t WinPrimask, WinBasepri, WinInISR;
static inline void __disable_irq(void) { WinPrimask = 1; __COMPILER_BARRIER(); }
#ifdef __linux__                                /* (lin/os.c: a tick that came while they were off is done as they go on again) */
extern volatile uint32_t WinTickDue; void WinTickNow(void);
#define WIN_ON() if(__builtin_expect(WinTickDue && !WinInISR && !WinPrimask, 0)) WinTickNow()
#else
#define WIN_ON() ((void)0)
#endif
static inline void __enable_irq(void) { __COMPILER_BARRIER(); WinPrimask = 0; WIN_ON(); }
static inline uint32_t __get_PRIMASK(void) { return WinPrimask; }
static inline void __set_PRIMASK(uint32_t v) { __COMPILER_BARRIER(); WinPrimask = v; __COMPILER_BARRIER(); WIN_ON(); }
static inline uint32_t __get_BASEPRI(void) { return WinBasepri; }
static inline void __set_BASEPRI(uint32_t v) { __COMPILER_BARRIER(); WinBasepri = v; __COMPILER_BARRIER(); }
static inline uint32_t __get_IPSR(void) { return WinInISR; }
static inline uint32_t __get_CONTROL(void) { return 0; }
static inline void __set_CONTROL(uint32_t v) { (void)v; }
static inline uint32_t __get_FPSCR(void) { return 0; }
static inline void __set_FPSCR(uint32_t v) { (void)v; }
static inline uint32_t __get_PSP(void) { return 0; }
#ifdef __aarch64__
static inline uint32_t __get_MSP(void) { uint64_t r; __asm volatile("mov %0, sp" : "=r"(r)); return (uint32_t)r; }
#else
static inline uint32_t __get_MSP(void) { uint64_t r; __asm volatile("movq %%rsp, %0" : "=r"(r)); return (uint32_t)r; }
#endif
void __set_MSP(uint32_t v);
#define __NOP() __asm volatile("nop")
#define __WFI() ((void)0)
#define __WFE() ((void)0)
#define __SEV() ((void)0)
#define __BKPT(v) ((void)0)
#define __ISB() __COMPILER_BARRIER()
#define __DSB() __sync_synchronize()
#define __DMB() __sync_synchronize()
#define __REV(x) __builtin_bswap32(x)
#define __CLZ(x) ((uint8_t)((x) ? __builtin_clz(x) : 32))
static inline uint32_t __REV16(uint32_t x) { return ((x & 0xFF00FF00u) >> 8) | ((x & 0x00FF00FFu) << 8); }
static inline int16_t __REVSH(int16_t x) { return (int16_t)__builtin_bswap16((uint16_t)x); }
static inline uint32_t __ROR(uint32_t a, uint32_t b) { b &= 31; return b ? (a >> b) | (a << (32 - b)) : a; }
static inline uint32_t __RBIT(uint32_t v) {
    v = ((v >> 1) & 0x55555555u) | ((v & 0x55555555u) << 1);
    v = ((v >> 2) & 0x33333333u) | ((v & 0x33333333u) << 2);
    v = ((v >> 4) & 0x0F0F0F0Fu) | ((v & 0x0F0F0F0Fu) << 4);
    return __builtin_bswap32(v);
}
static inline int32_t __SSAT(int32_t v, uint32_t n) { int32_t m = (int32_t)((1u << (n - 1)) - 1); return v > m ? m : v < -m - 1 ? -m - 1 : v; }
static inline uint32_t __USAT(int32_t v, uint32_t n) { int32_t m = (int32_t)((1u << n) - 1); return v > m ? (uint32_t)m : v < 0 ? 0 : (uint32_t)v; }
#define __LDREXW(p) (*(volatile uint32_t *)(p))
#define __STREXW(v, p) (*(volatile uint32_t *)(p) = (v), 0u)
#define __CLREX() ((void)0)
/* no caches to look after */
#define SCB_EnableICache() ((void)0)
#define SCB_DisableICache() ((void)0)
#define SCB_InvalidateICache() ((void)0)
#define SCB_EnableDCache() ((void)0)
#define SCB_DisableDCache() ((void)0)
#define SCB_InvalidateDCache() ((void)0)
#define SCB_CleanDCache() ((void)0)
#define SCB_CleanInvalidateDCache() ((void)0)
#define SCB_InvalidateDCache_by_Addr(a, n) ((void)(a), (void)(n))
#define SCB_CleanDCache_by_Addr(a, n) ((void)(a), (void)(n))
#define SCB_CleanInvalidateDCache_by_Addr(a, n) ((void)(a), (void)(n))
#endif
