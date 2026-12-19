/*****************************************************************************
 * Media Library - LJT-Classical radio mode: play events and stations
 *****************************************************************************
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace medialibrary
{

/**
 * What happened to a piece. Events are only ever appended; ratings and
 * weights are computed from them, so the rules can change later.
 */
enum class PlayEventAction : uint8_t
{
    /// Played (almost) to the end
    Finished = 1,
    /// Skipped; PlayEventInfo::fraction tells how much was heard
    Skipped,
    ThumbUp,
    ThumbDown,
    /// "Play another recording of this work"
    AnotherVersion,
    /// The user set a star rating by hand
    Rated,
};

struct PlayEventInfo
{
    int64_t id;
    /// 0 when the recording is gone
    int64_t mediaId;
    /// 0 when unknown or gone
    int64_t workId;
    /// 0 for a manual play
    int64_t stationId;
    /// Seconds since the epoch (UTC)
    int64_t timestamp;
    /// Local time at the moment of the event, kept for later context learning
    uint8_t localHour;  ///< 0-23
    uint8_t weekday;    ///< 0-6, Sunday is 0
    uint8_t month;      ///< 1-12
    /// What the weather was (RadioContext::weather), 0 when unknown
    uint8_t weather = 0;
    /// How warm it was (RadioContext::warmth), 0 when unknown
    uint8_t warmth = 0;
    /// Where it was played (RadioContext::device), 0 when unknown
    uint8_t device = 0;
    /// The mood that was declared (RadioContext::mood), 0 when none
    uint8_t mood = 0;
    PlayEventAction action;
    /// Share of the piece that was heard, 0 to 1
    float fraction;
    /// Titles at the time of the event. The ids above become 0 when the
    /// recording or work is removed from the library; these let the history
    /// be linked back to it if it is added again.
    std::string mediaTitle;
    std::string workTitle;
    /// The composer of the work as it is now; empty when the work is gone.
    /// Filled when listing, and used to find the work again on import.
    std::string composer;
};

/// One event read from an exported file
struct PlayEventImport
{
    /// id, mediaId, workId and stationId are ignored: they are looked up again
    PlayEventInfo event;
    /// Empty for a manual play, or when the station is unknown here
    std::string station;
};

struct PlayEventImportResult
{
    /// Events that were new and have been added
    uint32_t added = 0;
    /// Events that were already in the history (same time, action and titles)
    uint32_t duplicates = 0;
    /// Events with impossible values (not added)
    uint32_t rejected = 0;
    /// Of the added events, how many were linked to a piece of this library
    uint32_t linked = 0;
};

/**
 * Every number the radio's behaviour depends on. A recording starts at
 * defaultScore (three stars); events move it, always within 1 to 5 stars.
 * The score is recomputed from the event log, so changing these values
 * re-reads the whole history. The defaults are what the radio ships with;
 * IMediaLibrary::setRadioTuning() replaces them.
 */
struct RadioTuning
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

    /**
     * How much the circumstances (RadioContext) move the odds, from 0 (they
     * don't) to 1. The radio compares how often a composer or genre is
     * finished, rather than skipped, in the present circumstances with how
     * often it is finished at all. At 0.5 the difference is taken at face
     * value; the effect is always limited to between half and double.
     */
    float contextStrength = 0.5f;
    /// Which circumstances count
    bool contextTimeOfDay = true;
    bool contextWeekend = true;
    bool contextSeason = true;
    bool contextWeather = true;
    bool contextDevice = true;
    bool contextMood = true;
    /// Whether it is night, dawn, day or dusk where you are (needs the position
    /// in RadioContext), worked out from the date: nothing is looked up
    bool contextDaylight = true;
    /// The church year: Advent, Christmas, Lent, Holy Week, Eastertide
    bool contextChurchYear = true;
    /// Public holidays of `country`
    bool contextHoliday = true;
    /// ISO code of the country whose public holidays count (US, CA, GB, DE, FR
    /// or AU), empty for none
    std::string country;
    /**
     * Session momentum: after pieces you finished or liked (or skipped), the
     * radio leans a little, never beyond 1.5 times or below two thirds,
     * 0 off, 1 toward the genres and kinds of work you have been enjoying
     * in this sitting, 2 away from the ones that keep coming
     */
    uint8_t momentum = 1;
    /// How far back the sitting reaches
    uint32_t momentumMinutes = 90;
    /// Flips the seasons
    bool southernHemisphere = false;
};

/**
 * The circumstances of a moment, which the radio learns from: what you tend
 * to finish on a rainy evening, in a car, on a winter weekend. Time is read
 * from the clock; the rest is told by the application, and is 0 (unknown)
 * when it doesn't know. Unknown values are never learned from.
 */
struct RadioContext
{
    /// Local time, or -1 for "now" (only tests set these)
    int8_t hour = -1;     ///< 0-23
    int8_t weekday = -1;  ///< 0-6, Sunday is 0
    int8_t month = -1;    ///< 1-12

    enum Weather : uint8_t { WeatherUnknown = 0, Clear, Cloudy, Fog, Rain, Snow, Storm };
    enum Warmth : uint8_t { WarmthUnknown = 0, Freezing, Cold, Mild, Warm, Hot };
    enum Device : uint8_t { DeviceUnknown = 0, Desktop, WebApp };
    /// The mood the listener declared, 0 when none (or when it has lapsed)
    enum Mood : uint8_t { MoodNone = 0, Calm, Cheerful, Wistful, Dramatic, Energetic, Focus };

    uint8_t weather = WeatherUnknown;
    uint8_t warmth = WarmthUnknown;
    uint8_t device = DeviceUnknown;
    uint8_t mood = MoodNone;
    /// Where the listener is, for the daylight; (0, 0) when not known
    double latitude = 0;
    double longitude = 0;
    /// The moment, in seconds since the epoch; 0 for now (only tests set it)
    int64_t time = 0;
};

struct StationInfo
{
    int64_t id;
    std::string name;
    /// Filter definition (JSON), interpreted by the radio engine. Empty
    /// means the whole library.
    std::string filter;
    /// The built-in "Surprise me" station can't be edited or removed
    bool builtin;
    int64_t creationDate;
    /// How many pieces the station can play right now
    int64_t nbPieces = 0;
    /// How many pieces it has played (finished or skipped)
    int64_t nbPlayed = 0;
};


/**
 * What the radio picked: one recording of one work, to be played from its
 * first movement to its last. A track that belongs to no work is a piece of
 * its own: workId is then 0 and mediaIds holds that single track. An empty
 * pick (no mediaIds) means nothing matched the station.
 */
struct RadioPick
{
    bool empty() const { return mediaIds.empty(); }
    /// 0 for a lone track that belongs to no work
    int64_t workId = 0;
    /// The album holding this recording, 0 when it has none
    int64_t albumId = 0;
    int64_t stationId = 0;
    /// The movements, in playing order. Use mediaIds[0] when recording events
    std::vector<int64_t> mediaIds;
    /// The work's title, or the track's title when it has no work
    std::string workTitle;
};

/// How one circumstance changes the odds of a piece
struct RadioFactor
{
    /// 0 time of day, 1 weekday or weekend, 2 season, 3 weather, 4 temperature, 5 device, 6 mood, 7 daylight
    /// (1 night, 2 dawn, 3 day, 4 dusk), 8 church year (1 Advent, 2 Christmas, 3 Lent,
    /// 4 Holy Week, 5 Eastertide), 9 public holiday (value: see RadioCalendar.cpp)
    uint8_t kind;
    /// The state of that circumstance now: for the time of day 1 night, 2 morning,
    /// 3 afternoon, 4 evening; weekday 1 weekday, 2 weekend; season 1 winter,
    /// 2 spring, 3 summer, 4 autumn; the others as in RadioContext
    uint8_t value;
    /// Odds multiplier of this circumstance alone (above 1: more likely).
    /// Their product, limited to 0.5 to 2, is RadioExplanation::contextFactor
    double multiplier;
    /// How many times pieces by the same composer were played in this
    /// circumstance, and in how many of those they were enjoyed
    uint32_t composerPlays = 0;
    uint32_t composerEnjoyed = 0;
    /// The same for the genre
    uint32_t genrePlays = 0;
    uint32_t genreEnjoyed = 0;
};

/// Why the radio plays a piece as often as it does
struct RadioExplanation
{
    /// false when the piece is not in the library
    bool found = false;
    /// The piece: a work (workId), or a track that belongs to none (mediaId only)
    int64_t workId = 0;
    int64_t mediaId = 0;
    std::string title;
    std::string composer;
    std::string genre;
    /// The recording asked about: its score, 1 to 5 stars, with fractions;
    /// and the stars the listener gave it by hand, 0 if none
    float stars = 0;
    uint8_t ratedStars = 0;
    /// Never played: it gets the novelty boost
    bool neverPlayed = true;
    uint32_t nbRecordings = 1;
    /// What the score alone makes the piece worth, and what an average piece
    /// of the library is worth by the same measure
    double scoreWeight = 0;
    double averageWeight = 0;
    /// All circumstances together (1 when none matter)
    double contextFactor = 1;
    /// What the last pieces of this sitting do to the odds (1 when nothing),
    /// and how many events it rests on
    double momentumFactor = 1;
    uint32_t momentumEvents = 0;
    std::vector<RadioFactor> factors;
    /// What was done with the piece (all its recordings)
    uint32_t nbFinished = 0;
    uint32_t nbSkipped = 0;
    uint32_t nbThumbsUp = 0;
    uint32_t nbThumbsDown = 0;
    /// Seconds since the epoch, 0 if never played
    int64_t lastPlayed = 0;
    /// The latest events, newest first
    std::vector<PlayEventInfo> recent;
};

}
