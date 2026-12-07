#ifndef XSDK_ZONE_PRIVATE_H
#define XSDK_ZONE_PRIVATE_H

// The IANA name for the console's time zone, which std::chrono::current_zone asks for (milestone 79 step 5); here for
// xsdk's tests too.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "xsdk/kernel.h"

#ifdef __cplusplus
extern "C" {
#endif

// Room for the longest name in the table and its NUL.
enum { XSDK_ZONE_NAME_BYTES = 32 };

// A change of clocks as POSIX's TZ has it, Mmonth.week.day/hour: day 0 is Sunday, week 5 the month's last. Month 0 for
// no daylight saving.
typedef struct {
	uint8_t month;
	uint8_t week;
	uint8_t day;
	uint8_t hour;
} XsdkZoneChange;

// Offsets in minutes east of UTC. start is when daylight time begins, in standard time, and end when standard time
// begins, in daylight time.
typedef struct {
	const char *name;
	int16_t standard_east;
	int16_t daylight_east;
	XsdkZoneChange start;
	XsdkZoneChange end;
} XsdkZoneRule;

extern const XsdkZoneRule xsdk_zone_rules[];
extern const size_t xsdk_zone_rule_count;

// Whether a date of XAM's makes a POSIX rule: one that recurs, which counts as POSIX's rules do.
bool xsdk_zone_date_fits(const SYSTEMTIME *date);

// The table's zone with info's offsets and changes. Where none has them, the fixed Etc/GMT zone of the standard offset,
// and Etc/UTC for an offset that is no whole hour; returns false then, but for UTC itself.
bool xsdk_zone_name(const TIME_ZONE_INFORMATION *info, char name[XSDK_ZONE_NAME_BYTES]);

#ifdef __cplusplus
}
#endif

#endif
