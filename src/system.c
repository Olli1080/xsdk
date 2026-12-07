#include "xsdk/system.h"

#include <errno.h>
#include <reent.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <time.h>

#include "system_private.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "zone_private.h"

// The console's settings: its time zone, made newlib's at start-up, its language and its country; uname; and the
// title's temporary folder.

enum {
	// newlib's shortest zone name, and room for its longest (newlib:newlib/libc/time/tzset_r.c:12-13).
	ZONE_NAME_MIN = 3,
	ZONE_NAME_BYTES = 11,
	TZ_BYTES = 96,
	MINUTES_PER_HOUR = 60,
	// POSIX's TZ takes offsets up to 24 hours.
	MAX_OFFSET_MINUTES = 24 * MINUTES_PER_HOUR,
	// What XamGetLocale asks of XamGetLocaleEx (xenia:src/xenia/kernel/xam/xam_locale.cc:225).
	MAX_COUNTRY = 111,
	MAX_LOCALE = 43,
};

// The IANA name of the console's zone, UTC's until XAM gives another.
static char zone_name[XSDK_ZONE_NAME_BYTES] = "Etc/UTC";

const char *xsdk_system_zone_name(void)
{
	return zone_name;
}

// Writes a zone as TZ has it, <name>offset: the name's capitals and digits, as "Eastern Standard Time" gives EST, or
// else the offset east of UTC, as tzdata names a zone without one. The offset is west of UTC in TZ, as in Windows'.
static int append_zone(char *tz, size_t tz_bytes, const uint16_t *console_name, int32_t minutes_west)
{
	const int32_t magnitude = minutes_west < 0 ? -minutes_west : minutes_west;
	const int hours = (int)(magnitude / MINUTES_PER_HOUR);
	const int minutes = (int)(magnitude % MINUTES_PER_HOUR);
	char name[ZONE_NAME_BYTES];
	size_t length = 0;
	for (size_t i = 0; i < TIME_ZONE_NAME_CHARS && console_name[i] && length < sizeof(name) - 1; i++) {
		const uint16_t c = console_name[i];
		if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
			name[length++] = (char)c;
	}
	name[length] = '\0';
	if (length < ZONE_NAME_MIN)
		(void)snprintf(name, sizeof(name), "%c%02d%02d", minutes_west > 0 ? '-' : '+', hours, minutes);
	return snprintf(tz, tz_bytes, "<%s>%s%d:%02d", name, minutes_west < 0 ? "-" : "", hours, minutes);
}

static int append_rule(char *tz, size_t tz_bytes, const SYSTEMTIME *date)
{
	return snprintf(tz, tz_bytes, ",M%u.%u.%u/%u:%02u:%02u", date->month, date->day, date->day_of_week, date->hour,
		date->minute, date->second);
}

void xsdk_system_set_time_zone(void)
{
	static TIME_ZONE_INFORMATION zone;
	const uint32_t id = GetTimeZoneInformation(&zone);
	const TIME_ZONE_INFORMATION *const info = &zone;
	if (id == TIME_ZONE_ID_INVALID) {
		xsdk_log_write("time zone: GetTimeZoneInformation failed; UTC kept");
		return;
	}
	// With no daylight saving, local time is UTC less the bias alone (wine:dlls/kernelbase/locale.c:7353-7362).
	const int32_t standard_west = info->bias + (info->daylight_date.month ? info->standard_bias : 0);
	const int32_t daylight_west = info->bias + info->daylight_bias;
	if (abs(standard_west) > MAX_OFFSET_MINUTES || abs(daylight_west) > MAX_OFFSET_MINUTES) {
		xsdk_log_write("time zone: offsets of %d and %d minutes; UTC kept", (int)standard_west, (int)daylight_west);
		return;
	}
	// At most 70 bytes: two zones of 18 and two rules of 17.
	char tz[TZ_BYTES];
	int length = append_zone(tz, sizeof(tz), info->standard_name, standard_west);
	const SYSTEMTIME *const start = &info->daylight_date;
	const SYSTEMTIME *const end = &info->standard_date;
	if (xsdk_zone_date_fits(start) && xsdk_zone_date_fits(end)) {
		length += append_zone(tz + length, sizeof(tz) - length, info->daylight_name, daylight_west);
		length += append_rule(tz + length, sizeof(tz) - length, start);
		(void)append_rule(tz + length, sizeof(tz) - length, end);
	} else if (start->month) {
		xsdk_log_write(
			"time zone: daylight saving from %u-%u-%u, day %u, %u:%02u, to %u-%u-%u, day %u, %u:%02u makes "
			"no POSIX rule; standard time kept",
			start->year, start->month, start->day, start->day_of_week, start->hour, start->minute, end->year,
			end->month, end->day, end->day_of_week, end->hour, end->minute);
	}
	if (setenv("TZ", tz, 1) != 0) {
		xsdk_log_write("time zone: setenv(TZ, %s) failed", tz);
		return;
	}
	tzset();
	if (!xsdk_zone_name(info, zone_name))
		xsdk_log_write("time zone: no zone in the table keeps %s; current_zone gives %s", tz, zone_name);
}

// The console has no /tmp: a path from "/" is a device path (path.c). hdd:, as game: may be a disc.
static const char TEMP_PARENT[] = "hdd:/.xsdk_tmp";
static char temp_folder[sizeof(TEMP_PARENT) + 9];

void xsdk_system_set_temp_folder(void)
{
	(void)snprintf(temp_folder, sizeof(temp_folder), "%s/%08X", TEMP_PARENT, (unsigned)XamGetCurrentTitleId());
	if (setenv("TMPDIR", temp_folder, 0) != 0)
		xsdk_log_write("temporary folder: setenv(TMPDIR, %s) failed", temp_folder);
}

static void make_folder(const char *path)
{
	struct stat info;
	if (stat(path, &info) != 0 && errno == ENOENT)
		(void)mkdir(path, 0777);
}

// In newlib's place. std::filesystem::temp_directory_path and newlib's tempnam ask here for TMPDIR, and want the
// folder to be there (gcc:libstdc++-v3/src/c++17/fs_ops.cc, temp_directory_path); making it on that question leaves
// the drive alone for a title that never asks. A TMPDIR the title set is the title's to make.
char *getenv(const char *name)
{
	char *const value = _getenv_r(_REENT, name);
	if (value && strcmp(name, "TMPDIR") == 0 && strcmp(value, temp_folder) == 0) {
		const int saved_errno = errno;
		make_folder(TEMP_PARENT);
		make_folder(temp_folder);
		errno = saved_errno;
	}
	return value;
}

uint32_t xsdk_system_language(void)
{
	return XGetLanguage();
}

uint32_t xsdk_system_country(void)
{
	return XamGetLocaleEx(MAX_COUNTRY, MAX_LOCALE);
}

int uname(struct utsname *name)
{
	memset(name, 0, sizeof(*name));
	strcpy(name->sysname, "Xbox 360");
	snprintf(name->release, sizeof(name->release), "%u.%u.%u.%u", XboxKrnlVersion->major, XboxKrnlVersion->minor,
		XboxKrnlVersion->build, XboxKrnlVersion->qfe);
	strcpy(name->machine, "ppc");
	return 0;
}
