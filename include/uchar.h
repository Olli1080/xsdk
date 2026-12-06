#ifndef XSDK_UCHAR_H
#define XSDK_UCHAR_H

#include <stddef.h>
#include <wchar.h>

// C11's and C23's conversions between multibyte characters and UTF-16, UTF-32 and UTF-8, which newlib doesn't have
// (src/uchar.c). The multibyte side is the locale's: "C" is ASCII and "C.UTF-8" is UTF-8, as newlib's mbrtowc has them.

#ifdef __cplusplus
extern "C" {
#endif

#if !defined(__cplusplus) || __cplusplus < 201103L
typedef unsigned short char16_t;
typedef unsigned int char32_t;
#endif
// C++20's char8_t is a keyword where -fchar8_t is on; C23 has it as a typedef.
#if !defined(__cplusplus)
typedef unsigned char char8_t;
#endif

size_t mbrtoc16(char16_t *__restrict pc16, const char *__restrict s, size_t n, mbstate_t *__restrict ps);
size_t c16rtomb(char *__restrict s, char16_t c16, mbstate_t *__restrict ps);
size_t mbrtoc32(char32_t *__restrict pc32, const char *__restrict s, size_t n, mbstate_t *__restrict ps);
size_t c32rtomb(char *__restrict s, char32_t c32, mbstate_t *__restrict ps);
#if !defined(__cplusplus) || defined(__cpp_char8_t)
size_t mbrtoc8(char8_t *__restrict pc8, const char *__restrict s, size_t n, mbstate_t *__restrict ps);
size_t c8rtomb(char *__restrict s, char8_t c8, mbstate_t *__restrict ps);
#endif

#ifdef __cplusplus
}
#endif

#endif
