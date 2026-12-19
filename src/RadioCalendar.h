/*****************************************************************************
 * Medialibrary: the calendar side of the radio's circumstances
 *
 * Worked out from the date and the position alone, on this computer: whether
 * it is night, dawn, day or dusk; which part of the church year it is; and
 * whether it is a public holiday. No lookups.
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <string>

namespace medialibrary
{
namespace radio
{

struct Date
{
    int year;
    int month;  ///< 1-12
    int day;    ///< 1-31
};

/// Days since 1970-01-01 of a date in the proleptic Gregorian calendar
int64_t daysFromCivil( const Date& d );
Date civilFromDays( int64_t days );
/// 0 Sunday to 6 Saturday
int weekdayOfDays( int64_t days );
/// The date of a moment in the local time zone
Date localDate( int64_t timestamp );
/// Easter Sunday of a year (Western churches)
Date easterSunday( int year );

/**
 * How high the sun is at a place and a moment, in degrees, and whether it is
 * still rising (before noon there)
 */
double solarAltitude( int64_t timestamp, double latitude, double longitude,
                      bool* rising = nullptr );

/// 1 night, 2 dawn, 3 day, 4 dusk
enum DaylightPhase : uint8_t { PhaseNone = 0, Night, Dawn, Day, Dusk };
/// The phase of the day, or PhaseNone when the position is unknown (0, 0)
uint8_t daylightPhase( int64_t timestamp, double latitude, double longitude );

/// 0 ordinary time, 1 Advent, 2 Christmas (25 December to 5 January), 3 Lent,
/// 4 Holy Week, 5 Eastertide (Easter Sunday to Pentecost)
enum ChurchSeason : uint8_t { OrdinaryTime = 0, Advent, Christmastide, Lent, HolyWeek, Eastertide };
uint8_t churchSeason( const Date& d );

/**
 * The public holiday on a date in a country (an ISO code: US, CA, GB, DE, FR,
 * AU), as an id of RadioFactor's holidays below; 0 for none or an unknown
 * country. Days that are moved when they fall on a weekend are not.
 */
uint8_t nationalHoliday( const std::string& country, const Date& d );

/// The countries nationalHoliday() knows, space separated
const char* knownCountries();

}
}
