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
    PlayEventAction action;
    /// Share of the piece that was heard, 0 to 1
    float fraction;
    /// Titles at the time of the event. The ids above become 0 when the
    /// recording or work is removed from the library; these let the history
    /// be linked back to it if it is added again.
    std::string mediaTitle;
    std::string workTitle;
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

}
