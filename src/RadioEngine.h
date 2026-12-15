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
struct Tuning
{
    /// A skip before this share of the work was heard says "not now", not
    /// "not this piece"
    float earlySkipFraction = 0.10f;
    /// Past this share, a skip counts as having listened to it
    float finishedFraction = 0.80f;

    float thumbUp = 1.f;
    float thumbDown = -1.f;
    float earlySkip = -0.25f;
    float midSkip = -1.f;
    float finished = 0.25f;
    /// "Play another recording": a mild mark against that recording
    float anotherVersion = -0.5f;

    float defaultScore = 3.f;
    /// Weight multiplier for recordings never played, so new music surfaces
    float noveltyBoost = 1.5f;
    /// Weight multiplier for a work by the same composer as the previous one
    float sameComposerFactor = 0.3f;

    /// A work played in the last repeatHours, or among the last repeatWorks
    /// works played, isn't picked again
    uint32_t repeatHours = 12;
    uint32_t repeatWorks = 20;
};

/// The score of a recording after one more event
float applyEvent( float score, PlayEventAction action, float fraction,
                  const Tuning& t );
/// How likely a recording is to be drawn, 1 (one star) to 16 (five stars),
/// doubling with each star
float weight( float score, bool neverPlayed, const Tuning& t );
/// Picks an index with probability proportional to the weights. r is a
/// uniform random number in [0, 1).
size_t chooseIndex( const std::vector<double>& weights, double r );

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
