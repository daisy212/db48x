// ****************************************************************************
//  cg_time.cc                                        DBxxxx partie 1, fx-CG50
// ****************************************************************************
//
//   File Description:
//
//     dbx_api.h section 5: milliseconds, RTC, alarm A, time zones.
//     The Casio RTC holds the local time set in the OS (no time zone): it is
//     the local time of DB48x, UTC is derived with the time zone setting.
//
// ****************************************************************************

#include "dbx_api.h"
#include "cg_platform.h"

extern "C" {
#include <gint/timer.h>
#include <gint/rtc.h>
#include <gint/cpu.h>
}

#include <string.h>


volatile uint32_t cg_ms = 0;            // 1 kHz timer interrupt
uint32_t RTC_AlmA_Delay_ms32 = 0;       // Alarm A armed: delay (0 = none)
static uint32_t alarm_start = 0;        // cg_ms when it was armed


static int tick()
// ----------------------------------------------------------------------------
//   1 kHz timer interrupt
// ----------------------------------------------------------------------------
{
    cg_ms++;
    return TIMER_CONTINUE;
}


void cg_time_init()
// ----------------------------------------------------------------------------
//   Start the millisecond clock
// ----------------------------------------------------------------------------
{
    int t = timer_configure(TIMER_ANY, 1000, GINT_CALL(tick));
    if (t >= 0)
        timer_start(t);
}


uint32_t sys_current_ms(void)
// ----------------------------------------------------------------------------
//   Milliseconds since the add-in started
// ----------------------------------------------------------------------------
{
    return cg_ms;
}


uint32_t sys_ellapsed_ms(uint32_t start)
// ----------------------------------------------------------------------------
//   Milliseconds since start
// ----------------------------------------------------------------------------
{
    return cg_ms - start;
}


void sys_delay(uint32_t ms_delay)
// ----------------------------------------------------------------------------
//   Wait, CPU asleep between interrupts
// ----------------------------------------------------------------------------
{
    uint32_t start = cg_ms;
    while (cg_ms - start < ms_delay)
        sleep();
}


void rtc_read(tm_t *tm, dt_t *dt)
// ----------------------------------------------------------------------------
//   RTC -> DMCP date and time
// ----------------------------------------------------------------------------
{
    rtc_time_t r;
    rtc_get_time(&r);
    dt->year  = r.year;
    dt->month = r.month + 1;                    // gint: 0..11
    dt->day   = r.month_day;
    tm->hour  = r.hours;
    tm->min   = r.minutes;
    tm->sec   = r.seconds;
    tm->csec  = r.ticks * 100 / 128;
    tm->dow   = (r.week_day + 6) % 7;           // gint 0 = Sunday, DMCP Monday
}


static int64_t days_from_civil(int64_t y, unsigned m, unsigned d);


void rtc_write(tm_t *tm, dt_t *dt)
// ----------------------------------------------------------------------------
//   DMCP date and time -> RTC
// ----------------------------------------------------------------------------
//   The day of week is computed from the date: the RTC kept the old one,
//   and the header showed it after SetDate (gint: 0 = Sunday)
{
    rtc_time_t r;
    rtc_get_time(&r);
    int64_t days = days_from_civil(dt->year, dt->month, dt->day);
    r.year      = dt->year;
    r.month     = dt->month - 1;
    r.month_day = dt->day;
    r.week_day  = uint8_t(((days % 7) + 7 + 4) % 7);   // 1970-01-01: Thursday
    r.hours     = tm->hour;
    r.minutes   = tm->min;
    r.seconds   = tm->sec;
    rtc_set_time(&r);
}


static int64_t days_from_civil(int64_t y, unsigned m, unsigned d)
// ----------------------------------------------------------------------------
//   Days since 1970-01-01 (proleptic Gregorian)
// ----------------------------------------------------------------------------
{
    y -= m <= 2;
    int64_t  era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = unsigned(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + int64_t(doe) - 719468;
}


static int64_t rtc_local_ms()
// ----------------------------------------------------------------------------
//   Local time of the RTC, in ms since 1970-01-01 00:00 (local)
// ----------------------------------------------------------------------------
{
    rtc_time_t r;
    rtc_get_time(&r);
    int64_t days = days_from_civil(r.year, r.month + 1, r.month_day);
    int64_t secs = days * 86400 + r.hours * 3600 + r.minutes * 60 + r.seconds;
    return secs * 1000 + r.ticks * 1000 / 128;
}


int64_t rtc_GetTimeMs(bool local)
// ----------------------------------------------------------------------------
//   Current time in ms since the epoch, local or UTC
// ----------------------------------------------------------------------------
{
    int64_t ms = rtc_local_ms();
    if (local)
        return ms;
    int tz = DBx_App_TimeZone();
    // Offset computed at the local time taken as UTC: one hour off at most,
    // during the hour of a DST change only
    return ms - int64_t(offset_sec_utc_to_local(tz, time_t(ms / 1000))) * 1000;
}


uint64_t UT_current_ms(void)
// ----------------------------------------------------------------------------
//   Current UTC time in ms since the epoch
// ----------------------------------------------------------------------------
{
    return uint64_t(rtc_GetTimeMs(false));
}


bool RTC3_AlarmAfterMs(uint32_t delay_ms)
// ----------------------------------------------------------------------------
//   Alarm A: EV_DBx_RTCALA from dbx_wait_events() after delay_ms
// ----------------------------------------------------------------------------
{
    alarm_start = cg_ms;
    RTC_AlmA_Delay_ms32 = delay_ms ? delay_ms : 1;
    return true;
}


bool RTC3_AlarmACancel(void)
// ----------------------------------------------------------------------------
//   Alarm A off
// ----------------------------------------------------------------------------
{
    RTC_AlmA_Delay_ms32 = 0;
    return true;
}


int32_t cg_alarm_remaining(void)
// ----------------------------------------------------------------------------
//   ms before alarm A, < 0 if none
// ----------------------------------------------------------------------------
{
    if (!RTC_AlmA_Delay_ms32)
        return -1;
    uint32_t done = cg_ms - alarm_start;
    return done >= RTC_AlmA_Delay_ms32 ? 0 : int32_t(RTC_AlmA_Delay_ms32 - done);
}


// ============================================================================
//
//   Time zones (as DBxxxx/DB_time.c)
//
// ============================================================================

static time_t last_sunday_at_1h(int year, int month)
// Last Sunday of a month (1-based), 01:00 UTC
{
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year = year;
    t.tm_mon  = month;                  // next month, day 0: last day
    t.tm_mday = 0;
    t.tm_hour = 1;
    time_t     last = mktime(&t);
    struct tm *lt   = gmtime(&last);
    return last - time_t(lt->tm_wday) * 86400;
}


static bool is_dst_europe(time_t utc)
// Last Sunday of March 01:00 UTC to last Sunday of October 01:00 UTC
{
    struct tm *t    = gmtime(&utc);
    int        year = t->tm_year;
    return utc >= last_sunday_at_1h(year, 3) && utc < last_sunday_at_1h(year, 10);
}


static time_t nth_sunday_at_2h_local(int year, int month, int nth, int std_min)
// Nth Sunday of a month (0-based), 02:00 local standard time
{
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year = year;
    t.tm_mon  = month;
    t.tm_mday = 1;
    t.tm_hour = 2;
    time_t     t1 = mktime(&t) - time_t(std_min * 60);
    struct tm *lt = gmtime(&t1);
    t1 += time_t((7 - lt->tm_wday) % 7) * 86400;
    return t1 + time_t(nth - 1) * 7 * 86400;
}


static bool is_dst_us(time_t utc, int std_min)
// Second Sunday of March to first Sunday of November
{
    struct tm *t    = gmtime(&utc);
    int        year = t->tm_year;
    return utc >= nth_sunday_at_2h_local(year, 2, 2, std_min)
        && utc <  nth_sunday_at_2h_local(year, 10, 1, std_min);
}

static bool is_dst_us_est(time_t utc) { return is_dst_us(utc, -300); }
static bool is_dst_us_cst(time_t utc) { return is_dst_us(utc, -360); }
static bool is_dst_us_pst(time_t utc) { return is_dst_us(utc, -480); }


CityTimeZone cities[] = {
    {"London",         "GMT",    0, 60, is_dst_europe},
    {"Lisbon",         "WET",    0, 60, is_dst_europe},
    {"Dublin",         "WET",    0, 60, is_dst_europe},
    {"Paris",          "CET",   60, 60, is_dst_europe},
    {"Berlin",         "CET",   60, 60, is_dst_europe},
    {"Warsaw",         "CET",   60, 60, is_dst_europe},
    {"Rome",           "CET",   60, 60, is_dst_europe},
    {"Madrid",         "CET",   60, 60, is_dst_europe},
    {"Vienna",         "CET",   60, 60, is_dst_europe},
    {"Brussels",       "CET",   60, 60, is_dst_europe},
    {"Amsterdam",      "CET",   60, 60, is_dst_europe},
    {"Prague",         "CET",   60, 60, is_dst_europe},
    {"Budapest",       "CET",   60, 60, is_dst_europe},
    {"Zagreb",         "CET",   60, 60, is_dst_europe},
    {"Sofia",          "EET",  120, 60, is_dst_europe},
    {"Bucharest",      "EET",  120, 60, is_dst_europe},
    {"Athens",         "EET",  120, 60, is_dst_europe},
    {"Helsinki",       "EET",  120, 60, is_dst_europe},
    {"Vilnius",        "EET",  120, 60, is_dst_europe},
    {"Riga",           "EET",  120, 60, is_dst_europe},
    {"Tallinn",        "EET",  120, 60, is_dst_europe},
    {"Kiev",           "EET",  120, 60, is_dst_europe},
    {"Moscou",         "MSK",  180,  0, nullptr},
    {"Tokyo",          "JST",  540,  0, nullptr},
    {"Dubai",          "GST",  240,  0, nullptr},
    {"Rio de Janeiro", "BRT", -180,  0, nullptr},
    {"New York",       "EST", -300, 60, is_dst_us_est},
    {"Chicago",        "CST", -360, 60, is_dst_us_cst},
    {"Los Angeles",    "PST", -480, 60, is_dst_us_pst},
    {nullptr, nullptr, 0, 0, nullptr}
};


int32_t offset_sec_utc_to_local(int i, time_t utc_time)
// ----------------------------------------------------------------------------
//   Seconds to add to UTC for city i
// ----------------------------------------------------------------------------
{
    int n = 0;
    while (cities[n].city)
        n++;
    if (i < 0 || i >= n)
        i = 0;
    int offset_min = cities[i].std_offset_min;
    if (cities[i].is_dst_func && cities[i].is_dst_func(utc_time))
        offset_min += cities[i].dst_offset_min;
    return offset_min * 60;
}


extern "C" __attribute__((weak)) int DBx_App_TimeZone(void)
// ----------------------------------------------------------------------------
//   Time zone index (partie 2 overrides it: Settings.TMzone())
// ----------------------------------------------------------------------------
{
    return 3;                           // Paris
}
