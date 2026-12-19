/*****************************************************************************
 * Medialibrary: the calendar side of the radio's circumstances
 *****************************************************************************/

#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "RadioCalendar.h"

#include <cmath>
#include <ctime>
#include <vector>

namespace medialibrary
{
namespace radio
{

int64_t daysFromCivil( const Date& date )
{
    /* Howard Hinnant's days_from_civil */
    int64_t y = date.year;
    const unsigned m = date.month, d = date.day;
    y -= m <= 2;
    const int64_t era = ( y >= 0 ? y : y - 399 ) / 400;
    const unsigned yoe = static_cast<unsigned>( y - era * 400 );
    const unsigned doy = ( 153 * ( m + ( m > 2 ? -3 : 9 ) ) + 2 ) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>( doe ) - 719468;
}

Date civilFromDays( int64_t z )
{
    z += 719468;
    const int64_t era = ( z >= 0 ? z : z - 146096 ) / 146097;
    const unsigned doe = static_cast<unsigned>( z - era * 146097 );
    const unsigned yoe = ( doe - doe / 1460 + doe / 36524 - doe / 146096 ) / 365;
    const int64_t y = static_cast<int64_t>( yoe ) + era * 400;
    const unsigned doy = doe - ( 365 * yoe + yoe / 4 - yoe / 100 );
    const unsigned mp = ( 5 * doy + 2 ) / 153;
    const unsigned d = doy - ( 153 * mp + 2 ) / 5 + 1;
    const unsigned m = mp < 10 ? mp + 3 : mp - 9;
    return { static_cast<int>( y + ( m <= 2 ) ), static_cast<int>( m ), static_cast<int>( d ) };
}

int weekdayOfDays( int64_t days )
{
    /* 1970-01-01 was a Thursday */
    const auto w = ( days + 4 ) % 7;
    return static_cast<int>( w < 0 ? w + 7 : w );
}

Date localDate( int64_t timestamp )
{
    time_t t = static_cast<time_t>( timestamp );
    struct tm local;
#ifdef _WIN32
    localtime_s( &local, &t );
#else
    localtime_r( &t, &local );
#endif
    return { local.tm_year + 1900, local.tm_mon + 1, local.tm_mday };
}

Date easterSunday( int year )
{
    /* The anonymous Gregorian algorithm */
    const int a = year % 19, b = year / 100, c = year % 100;
    const int d = b / 4, e = b % 4, f = ( b + 8 ) / 25, g = ( b - f + 1 ) / 3;
    const int h = ( 19 * a + b - d - g + 15 ) % 30;
    const int i = c / 4, k = c % 4;
    const int l = ( 32 + 2 * e + 2 * i - h - k ) % 7;
    const int m = ( a + 11 * h + 22 * l ) / 451;
    const int month = ( h + l - 7 * m + 114 ) / 31;
    const int day = ( ( h + l - 7 * m + 114 ) % 31 ) + 1;
    return { year, month, day };
}

/* ---------------------------------------------------------------- daylight */

double solarAltitude( int64_t timestamp, double latitude, double longitude, bool* rising )
{
    const double rad = M_PI / 180.0;
    /* Days since J2000.0 (low precision formulae of the Astronomical Almanac,
     * good to a hundredth of a degree for this purpose) */
    const double n = static_cast<double>( timestamp ) / 86400.0 + 2440587.5 - 2451545.0;
    const double meanLong = std::fmod( 280.460 + 0.9856474 * n, 360.0 );
    const double g = std::fmod( 357.528 + 0.9856003 * n, 360.0 ) * rad;
    const double lambda = ( meanLong + 1.915 * std::sin( g ) + 0.020 * std::sin( 2 * g ) ) * rad;
    const double eps = ( 23.439 - 0.0000004 * n ) * rad;
    const double declination = std::asin( std::sin( eps ) * std::sin( lambda ) );
    const double rightAscension = std::atan2( std::cos( eps ) * std::sin( lambda ),
                                              std::cos( lambda ) );
    const double gmst = std::fmod( 280.46061837 + 360.98564736629 * n, 360.0 );
    const double hourAngle = std::remainder( ( gmst + longitude ) * rad - rightAscension,
                                             2 * M_PI );
    const double phi = latitude * rad;
    const double alt = std::asin( std::sin( phi ) * std::sin( declination ) +
                                  std::cos( phi ) * std::cos( declination ) * std::cos( hourAngle ) );
    if ( rising != nullptr )
        *rising = hourAngle < 0;
    return alt / rad;
}

uint8_t daylightPhase( int64_t timestamp, double latitude, double longitude )
{
    if ( latitude == 0.0 && longitude == 0.0 )
        return PhaseNone;
    bool rising = false;
    const double alt = solarAltitude( timestamp, latitude, longitude, &rising );
    /* Below 6 degrees under the horizon it is dark; up to 10 degrees above it,
     * the sun is low: dawn before noon, dusk after */
    if ( alt < -6.0 )
        return Night;
    if ( alt < 10.0 )
        return rising ? Dawn : Dusk;
    return Day;
}

/* ------------------------------------------------------------- church year */

uint8_t churchSeason( const Date& d )
{
    const int64_t today = daysFromCivil( d );
    /* Christmastide: 25 December to 5 January */
    if ( ( d.month == 12 && d.day >= 25 ) || ( d.month == 1 && d.day <= 5 ) )
        return Christmastide;
    /* Advent: from the fourth Sunday before Christmas to Christmas Eve */
    if ( d.month >= 11 )
    {
        const int64_t christmasEve = daysFromCivil( { d.year, 12, 24 } );
        const int64_t sundayBefore = christmasEve - weekdayOfDays( christmasEve );
        if ( today >= sundayBefore - 21 && today <= christmasEve )
            return Advent;
    }
    const int64_t easter = daysFromCivil( easterSunday( d.year ) );
    if ( today >= easter - 46 && today <= easter - 8 )
        return Lent;
    if ( today >= easter - 7 && today <= easter - 1 )
        return HolyWeek;
    if ( today >= easter && today <= easter + 49 )
        return Eastertide;
    return OrdinaryTime;
}

/* ---------------------------------------------------------------- holidays */

namespace
{
enum Rule { Fixed, Nth, Last, EasterOffset, MondayBeforeMay25 };
struct Holiday
{
    uint8_t id;
    Rule rule;
    int a, b, c;  // Fixed: month, day. Nth: month, weekday, n. Last: month, weekday.
                  // EasterOffset: days from Easter Sunday.
};

/* The ids are the same in every country, so that Labor Day, for one, is one
 * thing to learn: 1 New Year's Day, 2 Martin Luther King Jr. Day, 3 Presidents' Day,
 * 4 Memorial Day, 5 Juneteenth, 6 Independence Day, 7 Labor Day, 8 Columbus or
 * Indigenous Peoples' Day, 9 Veterans, Remembrance and Armistice Day, 10 Thanksgiving,
 * 11 Christmas Day, 12 Canada Day, 13 Canadian Thanksgiving, 14 Victoria Day,
 * 15 Good Friday, 16 Easter Monday, 17 Boxing Day, 18 Early May bank holiday,
 * 19 Spring bank holiday, 20 Summer bank holiday, 21 Labour Day on 1 May,
 * 22 Ascension Day, 23 Whit Monday, 24 German Unity Day, 25 Bastille Day,
 * 26 Assumption, 27 All Saints' Day, 28 Australia Day, 29 Anzac Day,
 * 30 the King's Birthday */
const std::vector<Holiday> us = {
    { 1, Fixed, 1, 1, 0 }, { 2, Nth, 1, 1, 3 }, { 3, Nth, 2, 1, 3 }, { 4, Last, 5, 1, 0 },
    { 5, Fixed, 6, 19, 0 }, { 6, Fixed, 7, 4, 0 }, { 7, Nth, 9, 1, 1 }, { 8, Nth, 10, 1, 2 },
    { 9, Fixed, 11, 11, 0 }, { 10, Nth, 11, 4, 4 }, { 11, Fixed, 12, 25, 0 } };
const std::vector<Holiday> ca = {
    { 1, Fixed, 1, 1, 0 }, { 15, EasterOffset, -2, 0, 0 }, { 14, MondayBeforeMay25, 0, 0, 0 },
    { 12, Fixed, 7, 1, 0 }, { 7, Nth, 9, 1, 1 }, { 13, Nth, 10, 1, 2 }, { 9, Fixed, 11, 11, 0 },
    { 11, Fixed, 12, 25, 0 }, { 17, Fixed, 12, 26, 0 } };
const std::vector<Holiday> gb = {
    { 1, Fixed, 1, 1, 0 }, { 15, EasterOffset, -2, 0, 0 }, { 16, EasterOffset, 1, 0, 0 },
    { 18, Nth, 5, 1, 1 }, { 19, Last, 5, 1, 0 }, { 20, Last, 8, 1, 0 },
    { 11, Fixed, 12, 25, 0 }, { 17, Fixed, 12, 26, 0 } };
const std::vector<Holiday> de = {
    { 1, Fixed, 1, 1, 0 }, { 15, EasterOffset, -2, 0, 0 }, { 16, EasterOffset, 1, 0, 0 },
    { 21, Fixed, 5, 1, 0 }, { 22, EasterOffset, 39, 0, 0 }, { 23, EasterOffset, 50, 0, 0 },
    { 24, Fixed, 10, 3, 0 }, { 11, Fixed, 12, 25, 0 }, { 17, Fixed, 12, 26, 0 } };
const std::vector<Holiday> fr = {
    { 1, Fixed, 1, 1, 0 }, { 16, EasterOffset, 1, 0, 0 }, { 21, Fixed, 5, 1, 0 },
    { 9, Fixed, 11, 11, 0 }, { 22, EasterOffset, 39, 0, 0 }, { 23, EasterOffset, 50, 0, 0 },
    { 25, Fixed, 7, 14, 0 }, { 26, Fixed, 8, 15, 0 }, { 27, Fixed, 11, 1, 0 },
    { 11, Fixed, 12, 25, 0 } };
const std::vector<Holiday> au = {
    { 1, Fixed, 1, 1, 0 }, { 28, Fixed, 1, 26, 0 }, { 15, EasterOffset, -2, 0, 0 },
    { 16, EasterOffset, 1, 0, 0 }, { 29, Fixed, 4, 25, 0 }, { 30, Nth, 6, 1, 2 },
    { 11, Fixed, 12, 25, 0 }, { 17, Fixed, 12, 26, 0 } };

const std::vector<Holiday>* holidaysOf( const std::string& country )
{
    if ( country == "US" ) return &us;
    if ( country == "CA" ) return &ca;
    if ( country == "GB" ) return &gb;
    if ( country == "DE" ) return &de;
    if ( country == "FR" ) return &fr;
    if ( country == "AU" ) return &au;
    return nullptr;
}

int daysInMonth( int year, int month )
{
    const int64_t first = daysFromCivil( { year, month, 1 } );
    const int64_t next = month == 12 ? daysFromCivil( { year + 1, 1, 1 } )
                                     : daysFromCivil( { year, month + 1, 1 } );
    return static_cast<int>( next - first );
}
}

uint8_t nationalHoliday( const std::string& country, const Date& d )
{
    const auto* list = holidaysOf( country );
    if ( list == nullptr )
        return 0;
    const int64_t days = daysFromCivil( d );
    const int weekday = weekdayOfDays( days );
    for ( const auto& h : *list )
    {
        bool match = false;
        switch ( h.rule )
        {
            case Fixed:
                match = d.month == h.a && d.day == h.b;
                break;
            case Nth:
                match = d.month == h.a && weekday == h.b &&
                        d.day > ( h.c - 1 ) * 7 && d.day <= h.c * 7;
                break;
            case Last:
                match = d.month == h.a && weekday == h.b &&
                        d.day > daysInMonth( d.year, d.month ) - 7;
                break;
            case EasterOffset:
                match = days == daysFromCivil( easterSunday( d.year ) ) + h.a;
                break;
            case MondayBeforeMay25:
                match = d.month == 5 && weekday == 1 && d.day >= 18 && d.day <= 24;
                break;
        }
        if ( match )
            return h.id;
    }
    return 0;
}

const char* knownCountries()
{
    return "US CA GB DE FR AU";
}

}
}
