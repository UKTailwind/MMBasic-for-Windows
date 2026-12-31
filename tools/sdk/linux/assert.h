/* assert.h: libc.c's __assert_fail */
#undef assert
#ifdef __cplusplus
extern "C" {
#endif
void __assert_fail(const char *what, const char *file, unsigned int line, const char *fn) __attribute__((noreturn));
#ifdef __cplusplus
}
#endif
#ifdef NDEBUG
#define assert(x) ((void)0)
#else
#define assert(x) ((x) ? (void)0 : __assert_fail(#x, __FILE__, __LINE__, __func__))
#endif
#if !defined(static_assert) && !defined(__cplusplus)
#define static_assert _Static_assert
#endif
