#ifndef XSDK_SYSTEM_PRIVATE_H
#define XSDK_SYSTEM_PRIVATE_H

// Makes the console's time zone newlib's, as TZ; without one it can read, the time stays UTC.
void xsdk_system_set_time_zone(void);

// The IANA name for the console's zone, as xsdk_system_set_time_zone found it.
const char *xsdk_system_zone_name(void);

// Sets TMPDIR to a folder of the title's own on hdd:, made when getenv is first asked for it.
void xsdk_system_set_temp_folder(void);

#endif
