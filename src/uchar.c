#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <uchar.h>
#include <wchar.h>

// C11's and C23's <uchar.h>, which newlib lacks. The multibyte side goes through newlib's mbrtowc and wcrtomb, so it is
// the locale's ("C" is ASCII, "C.UTF-8" is UTF-8, and wchar_t is a code point there); UTF-16 and UTF-8 are made here.
// What a conversion has half done is kept in the mbstate_t, in newlib's own fields, under a marker no mbrtowc state
// has, so that mixing these with mbrtowc on one state is as undefined as the standard makes it.

enum {
	// A low surrogate is waiting to be returned by mbrtoc16, in __wch.
	LOW_SURROGATE_WAITS = 0x4000,
	// A high surrogate has come to c16rtomb, in __wch.
	HIGH_SURROGATE_HELD = 0x4001,
	// UTF-8 bytes wait to be returned by mbrtoc8, in __wchb, their number added.
	UTF8_WAITS = 0x4100,
	// UTF-8 bytes have come to c8rtomb, in __wchb, their number added.
	UTF8_HELD = 0x4200,
	CODE_POINT_MAX = 0x10FFFF,
	HIGH_SURROGATE_FIRST = 0xD800,
	LOW_SURROGATE_FIRST = 0xDC00,
	SURROGATE_END = 0xE000,
	SURROGATE_BITS = 10,
};

static mbstate_t unnamed_state;

static mbstate_t *state_of(mbstate_t *ps)
{
	return ps ? ps : &unnamed_state;
}

static bool is_scalar(uint32_t code_point)
{
	return code_point <= CODE_POINT_MAX && (code_point < HIGH_SURROGATE_FIRST || code_point >= SURROGATE_END);
}

size_t mbrtoc32(char32_t *restrict pc32, const char *restrict s, size_t n, mbstate_t *restrict ps)
{
	wchar_t wide = 0;
	const size_t result = mbrtowc(&wide, s, n, state_of(ps));
	if (result <= n && pc32 && s)
		*pc32 = (char32_t)wide;
	return result;
}

size_t c32rtomb(char *restrict s, char32_t c32, mbstate_t *restrict ps)
{
	if (s && !is_scalar(c32)) {
		errno = EILSEQ;
		return (size_t)-1;
	}
	return wcrtomb(s, (wchar_t)c32, state_of(ps));
}

size_t mbrtoc16(char16_t *restrict pc16, const char *restrict s, size_t n, mbstate_t *restrict ps)
{
	mbstate_t *const state = state_of(ps);
	if (state->__count == LOW_SURROGATE_WAITS) {
		if (pc16)
			*pc16 = (char16_t)state->__value.__wch;
		state->__count = 0;
		return (size_t)-3;
	}
	wchar_t wide = 0;
	const size_t result = mbrtowc(&wide, s, n, state);
	if (result > n || !s)
		return result;
	if (wide >= 0x10000 && (uint32_t)wide <= CODE_POINT_MAX) {
		const uint32_t offset = (uint32_t)wide - 0x10000;
		if (pc16)
			*pc16 = (char16_t)(HIGH_SURROGATE_FIRST + (offset >> SURROGATE_BITS));
		state->__count = LOW_SURROGATE_WAITS;
		state->__value.__wch = (wint_t)(LOW_SURROGATE_FIRST + (offset & 0x3FF));
		return result;
	}
	if (pc16)
		*pc16 = (char16_t)wide;
	return result;
}

size_t c16rtomb(char *restrict s, char16_t c16, mbstate_t *restrict ps)
{
	mbstate_t *const state = state_of(ps);
	if (!s) {
		memset(state, 0, sizeof(*state));
		return 1;
	}
	if (state->__count == HIGH_SURROGATE_HELD) {
		const uint32_t high = (uint32_t)state->__value.__wch;
		state->__count = 0;
		if (c16 < LOW_SURROGATE_FIRST || c16 >= SURROGATE_END) {
			errno = EILSEQ;
			return (size_t)-1;
		}
		const uint32_t code_point =
			0x10000 + ((high - HIGH_SURROGATE_FIRST) << SURROGATE_BITS) + (c16 - LOW_SURROGATE_FIRST);
		return wcrtomb(s, (wchar_t)code_point, state);
	}
	if (c16 >= HIGH_SURROGATE_FIRST && c16 < LOW_SURROGATE_FIRST) {
		state->__count = HIGH_SURROGATE_HELD;
		state->__value.__wch = (wint_t)c16;
		return 0;
	}
	if (c16 >= LOW_SURROGATE_FIRST && c16 < SURROGATE_END) {
		errno = EILSEQ;
		return (size_t)-1;
	}
	return wcrtomb(s, (wchar_t)c16, state);
}

// The UTF-8 of a code point, 1 to 4 bytes.
static unsigned utf8_encode(uint32_t code_point, unsigned char bytes[4])
{
	if (code_point < 0x80) {
		bytes[0] = (unsigned char)code_point;
		return 1;
	}
	if (code_point < 0x800) {
		bytes[0] = (unsigned char)(0xC0 | (code_point >> 6));
		bytes[1] = (unsigned char)(0x80 | (code_point & 0x3F));
		return 2;
	}
	if (code_point < 0x10000) {
		bytes[0] = (unsigned char)(0xE0 | (code_point >> 12));
		bytes[1] = (unsigned char)(0x80 | ((code_point >> 6) & 0x3F));
		bytes[2] = (unsigned char)(0x80 | (code_point & 0x3F));
		return 3;
	}
	bytes[0] = (unsigned char)(0xF0 | (code_point >> 18));
	bytes[1] = (unsigned char)(0x80 | ((code_point >> 12) & 0x3F));
	bytes[2] = (unsigned char)(0x80 | ((code_point >> 6) & 0x3F));
	bytes[3] = (unsigned char)(0x80 | (code_point & 0x3F));
	return 4;
}

// Returns the character's first UTF-8 byte and keeps the rest for the calls after, which return (size_t)-3.
size_t mbrtoc8(char8_t *restrict pc8, const char *restrict s, size_t n, mbstate_t *restrict ps)
{
	mbstate_t *const state = state_of(ps);
	const int waiting = state->__count - UTF8_WAITS;
	if (waiting > 0 && waiting <= 3) {
		if (pc8)
			*pc8 = state->__value.__wchb[0];
		memmove(state->__value.__wchb, state->__value.__wchb + 1, 2);
		state->__count--;
		if (waiting == 1)
			state->__count = 0;
		return (size_t)-3;
	}
	wchar_t wide = 0;
	const size_t result = mbrtowc(&wide, s, n, state);
	if (result > n || !s)
		return result;
	unsigned char bytes[4];
	const unsigned length = utf8_encode((uint32_t)wide, bytes);
	if (pc8)
		*pc8 = bytes[0];
	if (length > 1) {
		memcpy(state->__value.__wchb, bytes + 1, length - 1);
		state->__count = UTF8_WAITS + (int)(length - 1);
	}
	return result;
}

// Collects the bytes of one UTF-8 character, writes nothing and returns 0 until it is whole, then the multibyte form.
size_t c8rtomb(char *restrict s, char8_t c8, mbstate_t *restrict ps)
{
	mbstate_t *const state = state_of(ps);
	if (!s) {
		memset(state, 0, sizeof(*state));
		return 1;
	}
	int held = state->__count >= UTF8_HELD && state->__count < UTF8_HELD + 4 ? state->__count - UTF8_HELD : 0;
	unsigned char bytes[4];
	memcpy(bytes, state->__value.__wchb, held > 0 ? (size_t)held : 0);
	if (held == 0) {
		memset(state, 0, sizeof(*state));
		bytes[0] = c8;
		held = 1;
	} else if ((c8 & 0xC0) == 0x80) {
		bytes[held++] = c8;
	} else {
		memset(state, 0, sizeof(*state));
		errno = EILSEQ;
		return (size_t)-1;
	}
	const unsigned char first = bytes[0];
	const int length = first < 0x80 ? 1
		: (first & 0xE0) == 0xC0    ? 2
		: (first & 0xF0) == 0xE0    ? 3
		: (first & 0xF8) == 0xF0    ? 4
									: 0;
	if (length == 0) {
		memset(state, 0, sizeof(*state));
		errno = EILSEQ;
		return (size_t)-1;
	}
	if (held < length) {
		memcpy(state->__value.__wchb, bytes, (size_t)held);
		state->__count = UTF8_HELD + held;
		return 0;
	}
	memset(state, 0, sizeof(*state));
	uint32_t code_point = length == 1 ? first : first & (0xFF >> (length + 1));
	for (int i = 1; i < length; i++)
		code_point = (code_point << 6) | (bytes[i] & 0x3F);
	const uint32_t shortest[] = { 0, 0, 0x80, 0x800, 0x10000 };
	if (!is_scalar(code_point) || code_point < shortest[length]) {
		errno = EILSEQ;
		return (size_t)-1;
	}
	return wcrtomb(s, (wchar_t)code_point, state);
}
