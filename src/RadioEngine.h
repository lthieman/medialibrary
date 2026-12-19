/*****************************************************************************
 * Media Library - LJT-Classical radio mode: choosing what to play
 *****************************************************************************
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <array>
#include <cstdint>
#include <map>
#include <tuple>
#include <vector>

#include "medialibrary/IRadio.h"

namespace medialibrary
{
namespace radio
{

/**
 * Every number the radio's behaviour depends on. A recording starts at
 * defaultScore (three stars); events move it, always within 1 to 5 stars.
 * The score is recomputed from the event log, so changing these values
 * re-reads the whole history.
 */
using Tuning = ::medialibrary::RadioTuning;

/// The score of a recording after one more event
float applyEvent( float score, PlayEventAction action, float fraction,
                  const Tuning& t );
/// How likely a recording is to be drawn, 1 (one star) to 16 (five stars),
/// doubling with each star
float weight( float score, bool neverPlayed, const Tuning& t );
/// Picks an index with probability proportional to the weights. r is a
/// uniform random number in [0, 1).
size_t chooseIndex( const std::vector<double>& weights, double r );

/**
 * The circumstances of a moment, boiled down to one value per kind (the
 * kinds the user switched off, and the ones the application didn't know, are
 * 0). Values start at 1.
 */
enum FeatureKind : size_t
{
    KindTime,  ///< 1 night, 2 morning, 3 afternoon, 4 evening
    KindWeekend,///< 1 weekday, 2 Saturday or Sunday
    KindSeason, ///< 1 winter, 2 spring, 3 summer, 4 autumn
    KindWeather,///< RadioContext::Weather
    KindWarmth, ///< RadioContext::Warmth
    KindDevice, ///< RadioContext::Device
    KindMood,   ///< RadioContext::Mood
    KindDaylight,///< 1 night, 2 dawn, 3 day, 4 dusk
    KindChurch, ///< 1 Advent, 2 Christmas, 3 Lent, 4 Holy Week, 5 Eastertide
    KindHoliday,///< a public holiday of the country, see RadioCalendar.cpp
    NbFeatureKinds
};
using Features = std::array<uint8_t, NbFeatureKinds>;

/// @param hour 0-23, weekday 0-6 (Sunday is 0), month 1-12
Features contextFeatures( int hour, int weekday, int month, uint8_t weather,
                          uint8_t warmth, uint8_t device, uint8_t mood, const Tuning& t );

/// Adds the circumstances that come from the calendar and the position (daylight,
/// church year, holidays) for a moment, in seconds since the epoch
void calendarFeatures( Features& f, int64_t timestamp, double latitude, double longitude,
                       const Tuning& t );

/**
 * What the history says about the circumstances. For a composer or a genre,
 * it compares how often its pieces were enjoyed (finished or thumbed up,
 * rather than skipped or thumbed down) in a given circumstance, with how
 * often they were at all. Small samples are pulled towards "no difference".
 */
class ContextModel
{
public:
    void add( const Features& f, int64_t composerId, int64_t genreId, bool enjoyed );
    /**
     * @return A multiplier for the odds of a piece by that composer and in
     *         that genre (0 for none), between 0.5 and 2; 1 when the history
     *         has nothing to say
     */
    double factor( const Features& now, int64_t composerId, int64_t genreId,
                   const Tuning& t ) const;
    /// What each circumstance of @a now contributes to factor() (before the
    /// limit to 0.5 - 2): their product is the unlimited factor
    std::vector<RadioFactor> explain( const Features& now, int64_t composerId,
                                      int64_t genreId, const Tuning& t ) const;

private:
    struct Counts { uint32_t n = 0; uint32_t enjoyed = 0; };
    using Attribute = std::pair<int, int64_t>;
    std::map<Attribute, Counts> m_total;
    std::map<std::tuple<int, int64_t, size_t, uint8_t>, Counts> m_by;
    Counts m_all;
};

/// What a station selects. Empty fields select everything.
struct Filter
{
    std::string genre;
    std::string composer;
    int64_t composerId = 0;
    int64_t category = -1;
};
/**
 * Reads a station's filter: a flat JSON object with the optional keys
 * "genre" (name), "composer" (name), "composerId", "category" (number).
 * An empty text selects the whole library.
 * @return false if the text is invalid or has an unknown key, in which case
 *         the station selects nothing instead of everything
 */
bool parseFilter( const std::string& text, Filter& out );

/// Seeds the random generator (tests only, otherwise seeded from the system)
void seed( uint64_t value );

}
}
