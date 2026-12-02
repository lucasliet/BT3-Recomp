/*
 * libc functions the PS5 title runtime (the boilerplate's sce_module/libc.prx) does not export but
 * BattleShip-Remix's libraries called. Kept as a starting point: the phase 1 spike lists what the
 * BT3 runtime itself is missing. The console clock is used as UTC.
 * Adapted from BattleShip-Remix port/ps5/ps5_libc_shims.c (MIT).
 */
#ifdef __PS5__

#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>

static const int64_t kSecondsPerDay = 86400;

/**
 * Converts days since 1970-01-01 to a civil date (Howard Hinnant's days_from_civil inverse).
 * @param days days since the Unix epoch
 * @param year receives the year
 * @param month receives the month, 1..12
 * @param day receives the day of the month, 1..31
 */
static void civil_from_days(int64_t days, int64_t *year, int *month, int *day) {
    days += 719468;
    const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    const int64_t day_of_era = days - era * 146097;
    const int64_t year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    const int64_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    const int64_t month_index = (5 * day_of_year + 2) / 153;
    *day = (int)(day_of_year - (153 * month_index + 2) / 5 + 1);
    *month = (int)(month_index < 10 ? month_index + 3 : month_index - 9);
    *year = year_of_era + era * 400 + (*month <= 2);
}

/**
 * Days elapsed in a year before the first day of a month.
 * @param month the month, 1..12
 * @param leap non-zero for a leap year
 * @return the day of the year, 0-based, of the month's first day
 */
static int days_before_month(int month, int leap) {
    static const int kCumulative[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    return kCumulative[month - 1] + (leap && month > 2 ? 1 : 0);
}

struct tm *gmtime_r(const time_t *clock, struct tm *result) {
    int64_t seconds = (int64_t)*clock;
    int64_t days = seconds / kSecondsPerDay;
    int64_t remainder = seconds % kSecondsPerDay;
    if (remainder < 0) {
        remainder += kSecondsPerDay;
        days -= 1;
    }
    int64_t year;
    int month;
    int day;
    civil_from_days(days, &year, &month, &day);
    const int leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;

    result->tm_sec = (int)(remainder % 60);
    result->tm_min = (int)(remainder / 60 % 60);
    result->tm_hour = (int)(remainder / 3600);
    result->tm_mday = day;
    result->tm_mon = month - 1;
    result->tm_year = (int)(year - 1900);
    result->tm_wday = (int)((days % 7 + 11) % 7);
    result->tm_yday = days_before_month(month, leap) + day - 1;
    result->tm_isdst = 0;
    return result;
}

struct tm *localtime_r(const time_t *clock, struct tm *result) {
    return gmtime_r(clock, result);
}

int dladdr(const void *address, Dl_info *info) {
    (void)address;
    (void)info;
    return 0;
}

/**
 * pathconf is in the SDK's link stub but the console does not resolve it: the import stays null and
 * the first call jumps to address 0. libc++ calls pathconf(".", _PC_PATH_MAX) inside
 * std::filesystem::current_path(), which the runtime uses at startup. The limits are the FreeBSD ones.
 * @param path ignored: the limits are the same for every folder of the title
 * @param name the _PC_* limit asked for
 * @return the limit, or -1 with errno EINVAL for a name this shim does not know
 */
long pathconf(const char *path, int name) {
    (void)path;
    switch (name) {
    case _PC_PATH_MAX:
        return PATH_MAX;
    case _PC_NAME_MAX:
        return NAME_MAX;
    default:
        errno = EINVAL;
        return -1;
    }
}

/**
 * backtrace_symbols is missing from the title's libc (backtrace itself is there). The title has no
 * symbol table to resolve against, so each frame is its address, for addr2line on the PC.
 * @param addresses frames filled by backtrace
 * @param frames number of frames
 * @return one malloc'd block the caller frees: one string pointer per frame followed by the strings, or NULL
 */
char **backtrace_symbols(void *const *addresses, size_t frames) {
    enum { kFrameTextSize = 2 + 2 * sizeof(void *) + 1 };
    if (addresses == NULL || frames == 0) {
        return NULL;
    }
    char **symbols = malloc(frames * (sizeof(char *) + kFrameTextSize));
    if (symbols == NULL) {
        return NULL;
    }
    char *text = (char *)(symbols + frames);
    for (size_t i = 0; i < frames; ++i) {
        symbols[i] = text + i * kFrameTextSize;
        snprintf(symbols[i], kFrameTextSize, "%p", addresses[i]);
    }
    return symbols;
}

/**
 * memmem is a GNU/BSD extension the SDK libc leaves out; the runtime uses it to find byte patterns.
 * @return the first occurrence of needle in haystack, or NULL
 */
void *memmem(const void *haystack, size_t haystackLen, const void *needle, size_t needleLen) {
    if (needleLen == 0) {
        return (void *)haystack;
    }
    if (haystackLen < needleLen) {
        return NULL;
    }
    const unsigned char *h = (const unsigned char *)haystack;
    const unsigned char *n = (const unsigned char *)needle;
    const unsigned char *last = h + (haystackLen - needleLen);
    for (const unsigned char *p = h; p <= last; ++p) {
        p = memchr(p, n[0], (size_t)(last - p) + 1);
        if (p == NULL) {
            return NULL;
        }
        if (memcmp(p, n, needleLen) == 0) {
            return (void *)p;
        }
    }
    return NULL;
}

#endif
