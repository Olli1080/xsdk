#include "zone_private.h"

#include <stdio.h>

// XAM gives a time zone as offsets, abbreviations such as "EST" and the dates the clocks change, no name to look up
// (docs/scope/79-findings.md, F1). So the name goes by offsets and changes: one IANA zone for each such set that a zone
// of tzdata 2026b keeps today, which test_cpp_library.cpp holds against libstdc++'s data. A console's rule that no
// zone keeps any more, such as one since abolished, ends on a fixed offset.

// Daylight saving as the United States and Canada have it, as the European Union (at 01:00 UTC, so the hour here moves
// with the offset), as the south of Australia, and as New Zealand.
#define US_RULE                   { 3, 2, 0, 2 }, { 11, 1, 0, 2 }
#define EU_RULE(hour)             { 3, 5, 0, (hour) }, { 10, 5, 0, (hour) + 1 }
#define AUSTRALIA_RULE            { 10, 1, 0, 2 }, { 4, 1, 0, 3 }
#define NEW_ZEALAND_RULE          { 9, 5, 0, 2 }, { 4, 1, 0, 3 }
#define FIXED(name, minutes_east) { name, (minutes_east), (minutes_east), { 0, 0, 0, 0 }, { 0, 0, 0, 0 } }

const XsdkZoneRule xsdk_zone_rules[] = {
	FIXED("Pacific/Pago_Pago", -660),
	FIXED("Pacific/Honolulu", -600),
	FIXED("Pacific/Gambier", -540),
	FIXED("Pacific/Pitcairn", -480),
	FIXED("America/Phoenix", -420),
	FIXED("America/Regina", -360),
	FIXED("America/Bogota", -300),
	FIXED("America/Caracas", -240),
	FIXED("America/Argentina/Buenos_Aires", -180),
	FIXED("America/Noronha", -120),
	FIXED("Atlantic/Cape_Verde", -60),
	FIXED("Africa/Lagos", 60),
	FIXED("Africa/Johannesburg", 120),
	FIXED("Europe/Moscow", 180),
	FIXED("Asia/Tehran", 210),
	FIXED("Asia/Dubai", 240),
	FIXED("Asia/Kabul", 270),
	FIXED("Asia/Karachi", 300),
	FIXED("Asia/Kolkata", 330),
	FIXED("Asia/Kathmandu", 345),
	FIXED("Asia/Dhaka", 360),
	FIXED("Asia/Yangon", 390),
	FIXED("Asia/Bangkok", 420),
	FIXED("Asia/Shanghai", 480),
	FIXED("Asia/Tokyo", 540),
	FIXED("Australia/Darwin", 570),
	FIXED("Australia/Brisbane", 600),
	FIXED("Pacific/Guadalcanal", 660),
	FIXED("Pacific/Fiji", 720),
	FIXED("Pacific/Tongatapu", 780),
	{ "America/Adak", -600, -540, US_RULE },
	{ "America/Anchorage", -540, -480, US_RULE },
	{ "America/Los_Angeles", -480, -420, US_RULE },
	{ "America/Denver", -420, -360, US_RULE },
	{ "America/Chicago", -360, -300, US_RULE },
	{ "America/New_York", -300, -240, US_RULE },
	{ "America/Halifax", -240, -180, US_RULE },
	{ "America/St_Johns", -210, -150, US_RULE },
	{ "Atlantic/Azores", -60, 0, EU_RULE(0) },
	{ "Europe/London", 0, 60, EU_RULE(1) },
	{ "Europe/Berlin", 60, 120, EU_RULE(2) },
	{ "Europe/Athens", 120, 180, EU_RULE(3) },
	{ "Australia/Adelaide", 570, 630, AUSTRALIA_RULE },
	{ "Australia/Sydney", 600, 660, AUSTRALIA_RULE },
	{ "Pacific/Auckland", 720, 780, NEW_ZEALAND_RULE },
};

const size_t xsdk_zone_rule_count = sizeof(xsdk_zone_rules) / sizeof(xsdk_zone_rules[0]);

bool xsdk_zone_date_fits(const SYSTEMTIME *date)
{
	return date->year == 0 && date->month >= 1 && date->month <= 12 && date->day >= 1 && date->day <= 5 &&
		date->day_of_week <= 6 && date->hour <= 23 && date->minute <= 59 && date->second <= 59;
}

// Whether XAM's date is the table's change, which is on a whole hour.
static bool same_change(const SYSTEMTIME *date, const XsdkZoneChange *change)
{
	return date->month == change->month && date->day == change->week && date->day_of_week == change->day &&
		date->hour == change->hour && date->minute == 0 && date->second == 0;
}

bool xsdk_zone_name(const TIME_ZONE_INFORMATION *info, char name[XSDK_ZONE_NAME_BYTES])
{
	// As system.c makes TZ: without two changes that make a rule, standard time all year.
	const bool saving = xsdk_zone_date_fits(&info->daylight_date) && xsdk_zone_date_fits(&info->standard_date);
	const int32_t standard_east = -(info->bias + (info->daylight_date.month ? info->standard_bias : 0));
	const int32_t daylight_east = -(info->bias + info->daylight_bias);
	for (size_t i = 0; i < xsdk_zone_rule_count; i++) {
		const XsdkZoneRule *const rule = &xsdk_zone_rules[i];
		if (rule->standard_east != standard_east || saving != (rule->start.month != 0))
			continue;
		if (saving &&
			(rule->daylight_east != daylight_east || !same_change(&info->daylight_date, &rule->start) ||
				!same_change(&info->standard_date, &rule->end)))
			continue;
		(void)snprintf(name, XSDK_ZONE_NAME_BYTES, "%s", rule->name);
		return true;
	}
	// Etc/GMT's signs are POSIX's: Etc/GMT-1 is an hour east. The zones run from 12 hours west to 14 east.
	const int hours = (int)(standard_east / 60);
	if (standard_east % 60 != 0 || hours == 0 || hours < -12 || hours > 14) {
		(void)snprintf(name, XSDK_ZONE_NAME_BYTES, "Etc/UTC");
		return standard_east == 0 && !saving;
	}
	(void)snprintf(name, XSDK_ZONE_NAME_BYTES, "Etc/GMT%+d", -hours);
	return false;
}
