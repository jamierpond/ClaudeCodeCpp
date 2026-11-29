#include "Timestamps.h"

#include <chrono>
#include <cstdio>

namespace ahp
{
namespace
{
constexpr auto millisecondsPerSecond = std::int64_t {1000};
constexpr auto secondsPerMinute = std::int64_t {60};
constexpr auto minutesPerHour = std::int64_t {60};
constexpr auto millisecondsPerDay = std::int64_t {86400000};
// Room for any int the fields could hold, so GCC sees snprintf cannot truncate.
constexpr auto formattedTimestampCapacity = std::size_t {80};
constexpr auto dateAndTimeLength = std::size_t {19};

struct CivilTime
{
    int year = 0;
    unsigned month = 0;
    unsigned day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    int millisecond = 0;
};

std::int64_t floorDivide(std::int64_t value, std::int64_t divisor)
{
    auto quotient = value / divisor;

    if ((value % divisor != 0) && ((value < 0) != (divisor < 0)))
        --quotient;

    return quotient;
}

CivilTime splitIntoCivilTime(std::int64_t millisecondsSinceEpoch)
{
    using namespace std::chrono;

    auto dayCount = floorDivide(millisecondsSinceEpoch, millisecondsPerDay);
    auto millisecondOfDay = millisecondsSinceEpoch - dayCount * millisecondsPerDay;
    auto date = year_month_day {sys_days {days {dayCount}}};

    auto time = CivilTime {};
    time.year = static_cast<int>(date.year());
    time.month = static_cast<unsigned>(date.month());
    time.day = static_cast<unsigned>(date.day());
    auto secondOfDay = millisecondOfDay / millisecondsPerSecond;
    time.millisecond = static_cast<int>(millisecondOfDay % millisecondsPerSecond);
    time.second = static_cast<int>(secondOfDay % secondsPerMinute);
    time.minute =
        static_cast<int>((secondOfDay / secondsPerMinute) % minutesPerHour);
    time.hour = static_cast<int>(secondOfDay / (secondsPerMinute * minutesPerHour));
    return time;
}

std::int64_t joinCivilTime(const CivilTime& time)
{
    using namespace std::chrono;

    auto date =
        year_month_day {year {time.year}, month {time.month}, day {time.day}};
    auto dayCount = sys_days {date}.time_since_epoch().count();
    auto secondOfDay =
        (static_cast<std::int64_t>(time.hour) * minutesPerHour + time.minute)
            * secondsPerMinute
        + time.second;
    return dayCount * millisecondsPerDay + secondOfDay * millisecondsPerSecond
           + time.millisecond;
}

// Three digits of a fraction of a second, however many were written.
int readMilliseconds(std::string_view fraction)
{
    constexpr auto millisecondDigits = 3;
    auto value = 0;

    for (auto index = 0; index < millisecondDigits; ++index)
    {
        auto digit = 0;

        if (index < static_cast<int>(fraction.size()))
            digit = fraction[static_cast<std::size_t>(index)] - '0';

        value = value * 10 + digit;
    }

    return value;
}

bool isDigit(char character)
{
    return character >= '0' && character <= '9';
}

std::optional<std::int64_t> readOffsetMilliseconds(std::string_view zone)
{
    if (zone == "Z" || zone == "z")
        return 0;

    auto hours = 0;
    auto minutes = 0;
    auto sign = '+';
    auto text = std::string {zone};

    if (std::sscanf(text.c_str(), "%c%2d:%2d", &sign, &hours, &minutes) != 3)
        return std::nullopt;

    auto offset = (static_cast<std::int64_t>(hours) * minutesPerHour + minutes)
                  * secondsPerMinute * millisecondsPerSecond;

    if (sign == '-')
        return -offset;

    return offset;
}
} // namespace

std::string formatTimestamp(std::int64_t millisecondsSinceEpoch)
{
    auto time = splitIntoCivilTime(millisecondsSinceEpoch);
    char buffer[formattedTimestampCapacity] {};
    std::snprintf(buffer,
                  sizeof(buffer),
                  "%04d-%02u-%02uT%02d:%02d:%02d.%03dZ",
                  time.year,
                  time.month,
                  time.day,
                  time.hour,
                  time.minute,
                  time.second,
                  time.millisecond);
    return buffer;
}

std::optional<std::int64_t> parseTimestamp(std::string_view timestamp)
{
    if (timestamp.size() < dateAndTimeLength)
        return std::nullopt;

    auto time = CivilTime {};
    auto text = std::string {timestamp.substr(0, dateAndTimeLength)};

    if (std::sscanf(text.c_str(),
                    "%4d-%2u-%2uT%2d:%2d:%2d",
                    &time.year,
                    &time.month,
                    &time.day,
                    &time.hour,
                    &time.minute,
                    &time.second)
        != 6)
        return std::nullopt;

    auto rest = timestamp.substr(dateAndTimeLength);

    if (!rest.empty() && rest.front() == '.')
    {
        rest.remove_prefix(1);
        auto digitCount = std::size_t {0};

        while (digitCount < rest.size() && isDigit(rest[digitCount]))
            ++digitCount;

        time.millisecond = readMilliseconds(rest.substr(0, digitCount));
        rest.remove_prefix(digitCount);
    }

    auto offset = readOffsetMilliseconds(rest);

    if (!offset)
        return std::nullopt;

    return joinCivilTime(time) - *offset;
}

std::string addMillisecondsToTimestamp(std::string_view timestamp,
                                       std::int64_t milliseconds)
{
    auto parsed = parseTimestamp(timestamp);

    if (!parsed)
        return std::string {timestamp};

    return formatTimestamp(*parsed + milliseconds);
}

std::int64_t getCurrentTimeInMilliseconds()
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch())
        .count();
}

std::string getCurrentTimestamp()
{
    return formatTimestamp(getCurrentTimeInMilliseconds());
}
} // namespace ahp
