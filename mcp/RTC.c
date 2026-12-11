#include <mcp.h>

#include "../Version.h"

enum { MCP_SET_RTC = 0x51, MCP_GET_RTC = 0x52 };

/* The MCP RTC ABI uses eight native-endian 16-bit fields. */
struct mcp_rtc {
    int16_t year, month, day, hour, minute, second, is_pm, is_24hours;
};

static struct mcp_rtc rtc_read(void)
{
    struct mcp_rtc time = {0};
    if ((int16_t)mcp_trap(MCP_GET_RTC, (uintptr_t)&time, 0, 0) < 0)
        error("Cannot read MCP real-time clock");
    if (!time.is_24hours) time.hour = time.hour % 12 + (time.is_pm ? 12 : 0);
    return time;
}

static void rtc_write(struct mcp_rtc *time)
{
    time->is_pm = 0;
    time->is_24hours = 1;
    if ((int16_t)mcp_trap(MCP_SET_RTC, (uintptr_t)time, 0, 0) < 0)
        error("Cannot set MCP real-time clock");
}

static int read_decimal(const char **text, int maximum)
{
    const char *p = *text;
    if (!isdigit((unsigned char)*p)) error("Invalid date or time");
    int value = 0;
    while (isdigit((unsigned char)*p)) {
        value = value * 10 + (*p++ - '0');
        if (value > maximum) error("Invalid date or time");
    }
    *text = p;
    return value;
}

static int days_in_month(int month, int year)
{
    const unsigned char days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 0;
    return days[month - 1] + (month == 2 && year % 4 == 0 &&
                               (year % 100 != 0 || year % 400 == 0));
}

static const char *assigned_text(void)
{
    if (*cmdline != tokenEQUAL) error("Expected assignment");
    return getCstring(cmdline + 1);
}

void cmd_date(void)
{
    const char *p = assigned_text();
    int day = read_decimal(&p, 31);
    char separator = *p;
    if (separator != '-' && separator != '/') error("Invalid date");
    p++;
    int month = read_decimal(&p, 12);
    if (*p++ != separator) error("Invalid date");
    int year = read_decimal(&p, 2999);
    if (year < 100) year += 2000;
    if (*p || year < 2000 || day < 1 || day > days_in_month(month, year))
        error("Invalid date");

    struct mcp_rtc time = rtc_read();
    time.day = day;
    time.month = month;
    time.year = year;
    rtc_write(&time);
}

void cmd_time(void)
{
    const char *p = assigned_text();
    int hour = read_decimal(&p, 23);
    int minute = 0, second = 0;
    if (*p == ':') {
        p++;
        minute = read_decimal(&p, 59);
        if (*p == ':') {
            p++;
            second = read_decimal(&p, 59);
        }
    }
    if (*p) error("Invalid time");

    struct mcp_rtc time = rtc_read();
    time.hour = hour;
    time.minute = minute;
    time.second = second;
    rtc_write(&time);
}

void fun_date(void)
{
    struct mcp_rtc time = rtc_read();
    if (time.year < 1 || time.year > 9999 || time.day < 1 ||
        time.day > days_in_month(time.month, time.year)) error("MCP RTC date is invalid");
    sret = GetTempStrMemory();
    snprintf(sret, STRINGSIZE, "%02d-%02d-%04d", time.day, time.month, time.year);
    CtoM(sret);
    targ = T_STR;
}

void fun_time(void)
{
    struct mcp_rtc time = rtc_read();
    if (time.hour < 0 || time.hour > 23 || time.minute < 0 || time.minute > 59 ||
        time.second < 0 || time.second > 59) error("MCP RTC time is invalid");
    sret = GetTempStrMemory();
    snprintf(sret, STRINGSIZE, "%02d:%02d:%02d", time.hour, time.minute, time.second);
    CtoM(sret);
    targ = T_STR;
}

static int date_ordinal(int year)
{
    int preceding = year - 1;
    return 365 * preceding + preceding / 4 - preceding / 100 + preceding / 400;
}

static int calendar_day(struct mcp_rtc time)
{
    if (time.year < 1 || time.year > 9999 || time.day < 1 ||
        time.day > days_in_month(time.month, time.year)) error("Invalid date");
    int day = date_ordinal(time.year) + time.day - 1;
    for (int month = 1; month < time.month; month++) day += days_in_month(month, time.year);
    return day;
}

static struct mcp_rtc parse_calendar(int with_time)
{
    char *now = checkstring(ep, "NOW");
    if (now) {
        checkend(now);
        return rtc_read();
    }

    struct mcp_rtc time = {0};
    const char *p = getCstring(ep), *start = p;
    int first = read_decimal(&p, 9999);
    int year_first = p - start == 4;
    char separator = *p++;
    if (separator != '-' && separator != '/') error("Invalid date");
    time.month = read_decimal(&p, 12);
    if (*p++ != separator) error("Invalid date");
    start = p;
    int last = read_decimal(&p, 9999);
    time.year = year_first ? first : last + (p - start <= 2 ? 2000 : 0);
    time.day = year_first ? last : first;
    if (with_time) {
        if (*p != ' ') error("Expected a time after the date");
        while (*p == ' ') p++;
        time.hour = read_decimal(&p, 23);
        if (*p++ != ':') error("Invalid time");
        time.minute = read_decimal(&p, 59);
        if (*p++ != ':') error("Invalid time");
        time.second = read_decimal(&p, 59);
    }
    if (*p) error("Invalid date or time");
    return time;
}

static int clock_seconds(struct mcp_rtc time)
{
    if (time.hour < 0 || time.hour > 23 || time.minute < 0 || time.minute > 59 ||
        time.second < 0 || time.second > 59) error("Invalid time");
    return time.hour * 3600 + time.minute * 60 + time.second;
}

void fun_epoch(void)
{
    struct mcp_rtc time = parse_calendar(true);
    int64_t seconds = (calendar_day(time) - date_ordinal(1970)) * INT64_C(86400) + clock_seconds(time);
    if (seconds < INT32_MIN || seconds > INT32_MAX) error("Epoch outside INTEGER range");
    iret = seconds;
    targ = T_INT;
}

void fun_day(void)
{
    static const char *const names[] = {
        "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"
    };
    int day = calendar_day(parse_calendar(false));
    sret = GetTempStrMemory();
    strcpy(sret, names[day % 7]);
    CtoM(sret);
    targ = T_STR;
}

void fun_datetime(void)
{
    struct mcp_rtc time = {0};
    char *now = checkstring(ep, "NOW");
    if (now) {
        checkend(now);
        time = rtc_read();
        calendar_day(time);
        clock_seconds(time);
    } else {
        MMINT epoch = getinteger(ep);
        int day = epoch / 86400 + date_ordinal(1970);
        int second = epoch % 86400;
        if (second < 0) {
            day--;
            second += 86400;
        }
        int year = 1, upper = 10000;
        while (upper - year > 1) {
            int middle = (year + upper) / 2;
            if (date_ordinal(middle) <= day) year = middle;
            else upper = middle;
        }
        time.year = year;
        day -= date_ordinal(year);
        int month = 1;
        while (day >= days_in_month(month, year)) day -= days_in_month(month++, year);
        time.month = month;
        time.day = day + 1;
        time.hour = second / 3600;
        time.minute = second / 60 % 60;
        time.second = second % 60;
    }
    sret = GetTempStrMemory();
    snprintf(sret, STRINGSIZE, "%02d-%02d-%04d %02d:%02d:%02d",
             time.day, time.month, time.year, time.hour, time.minute, time.second);
    CtoM(sret);
    targ = T_STR;
}
