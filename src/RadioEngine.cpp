/*****************************************************************************
 * Media Library - LJT-Classical radio mode: choosing what to play
 *****************************************************************************
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "RadioEngine.h"
#include "RadioCalendar.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <mutex>
#include <random>
#include <set>

#include "Composer.h"
#include "Media.h"
#include "Radio.h"
#include "Work.h"
#include "MediaLibrary.h"
#include "database/SqliteQuery.h"
#include "database/SqliteTools.h"

namespace medialibrary
{
namespace radio
{

/* ---------------------------------------------------------------- scoring */

float applyEvent( float score, PlayEventAction action, float fraction,
                  const Tuning& t )
{
    switch ( action )
    {
        case PlayEventAction::Rated:
        {
            auto stars = static_cast<int>( std::lround( fraction * 5.f ) );
            /* 0 stars means "clear the rating" */
            score = stars <= 0 ? t.defaultScore : static_cast<float>( stars );
            break;
        }
        case PlayEventAction::ThumbUp:
            score += t.thumbUp;
            break;
        case PlayEventAction::ThumbDown:
            score += t.thumbDown;
            break;
        case PlayEventAction::Finished:
            score += t.finished;
            break;
        case PlayEventAction::AnotherVersion:
            score += t.anotherVersion;
            break;
        case PlayEventAction::Skipped:
            if ( fraction < t.earlySkipFraction )
                score += t.earlySkip;
            else if ( fraction < t.finishedFraction )
                score += t.midSkip;
            else
                score += t.finished;
            break;
    }
    return std::min( 5.f, std::max( 1.f, score ) );
}

float weight( float score, bool neverPlayed, const Tuning& t )
{
    score = std::min( 5.f, std::max( 1.f, score ) );
    auto w = std::exp2( score - 1.f );
    return neverPlayed ? w * t.noveltyBoost : w;
}

size_t chooseIndex( const std::vector<double>& weights, double r )
{
    double total = 0;
    for ( auto w : weights )
        total += w;
    if ( weights.empty() || total <= 0 )
        return 0;
    auto target = r * total;
    double acc = 0;
    for ( size_t i = 0; i < weights.size(); ++i )
    {
        acc += weights[i];
        if ( target < acc )
            return i;
    }
    return weights.size() - 1;
}

/* ---------------------------------------------------------------- context */

Features contextFeatures( int hour, int weekday, int month, uint8_t weather,
                          uint8_t warmth, uint8_t device, uint8_t mood, const Tuning& t )
{
    Features f{};
    if ( t.contextTimeOfDay )
    {
        if ( hour >= 5 && hour < 12 )
            f[KindTime] = 2;
        else if ( hour >= 12 && hour < 18 )
            f[KindTime] = 3;
        else if ( hour >= 18 && hour < 22 )
            f[KindTime] = 4;
        else
            f[KindTime] = 1;
    }
    if ( t.contextWeekend )
        f[KindWeekend] = ( weekday == 0 || weekday == 6 ) ? 2 : 1;
    if ( t.contextSeason && month >= 1 && month <= 12 )
    {
        /* December to February is winter, and so on */
        auto season = ( month % 12 ) / 3;
        if ( t.southernHemisphere )
            season = ( season + 2 ) % 4;
        f[KindSeason] = static_cast<uint8_t>( season + 1 );
    }
    if ( t.contextWeather )
    {
        f[KindWeather] = weather <= RadioContext::Storm ? weather : 0;
        f[KindWarmth] = warmth <= RadioContext::Hot ? warmth : 0;
    }
    if ( t.contextDevice )
        f[KindDevice] = device <= RadioContext::WebApp ? device : 0;
    if ( t.contextMood )
        f[KindMood] = mood <= RadioContext::Focus ? mood : 0;
    return f;
}

void calendarFeatures( Features& f, int64_t timestamp, double latitude, double longitude,
                       const Tuning& t )
{
    if ( t.contextDaylight )
        f[KindDaylight] = daylightPhase( timestamp, latitude, longitude );
    if ( t.contextChurchYear || ( t.contextHoliday && !t.country.empty() ) )
    {
        const auto date = localDate( timestamp );
        if ( t.contextChurchYear )
            f[KindChurch] = churchSeason( date );
        if ( t.contextHoliday && !t.country.empty() )
            f[KindHoliday] = nationalHoliday( t.country, date );
    }
}

void ContextModel::add( const Features& f, int64_t composerId, int64_t genreId,
                        bool enjoyed )
{
    auto count = [enjoyed]( Counts& c ) {
        ++c.n;
        if ( enjoyed )
            ++c.enjoyed;
    };
    count( m_all );
    const Attribute attributes[] = { { 0, composerId }, { 1, genreId } };
    for ( const auto& a : attributes )
    {
        if ( a.second == 0 )
            continue;
        count( m_total[a] );
        for ( size_t k = 0; k < NbFeatureKinds; ++k )
        {
            if ( f[k] != 0 )
                count( m_by[std::make_tuple( a.first, a.second, k, f[k] )] );
        }
    }
}

std::vector<RadioFactor> ContextModel::explain( const Features& now, int64_t composerId,
                                                int64_t genreId, const Tuning& t ) const
{
    std::vector<RadioFactor> res;
    if ( t.contextStrength <= 0.f || m_all.n == 0 )
        return res;
    /* How much a sample is worth next to what we already know: with this many
     * observations the circumstance counts as much as the rest */
    constexpr double k = 8.0;
    const double overall = std::min( 0.95, std::max( 0.05,
                static_cast<double>( m_all.enjoyed ) / m_all.n ) );
    /* Each circumstance that makes the piece more or less welcome counts,
     * those that make no difference add nothing. A composer and a genre are
     * two opinions on the same piece, so they are averaged. */
    std::array<double, NbFeatureKinds> logSum{};
    std::array<RadioFactor, NbFeatureKinds> detail{};
    int nbAttributes = 0;
    const Attribute attributes[] = { { 0, composerId }, { 1, genreId } };
    for ( const auto& a : attributes )
    {
        if ( a.second == 0 )
            continue;
        auto it = m_total.find( a );
        if ( it == m_total.end() )
            continue;
        const double base = ( it->second.enjoyed + k * overall ) / ( it->second.n + k );
        for ( size_t kind = 0; kind < NbFeatureKinds; ++kind )
        {
            if ( now[kind] == 0 )
                continue;
            Counts c;
            auto by = m_by.find( std::make_tuple( a.first, a.second, kind, now[kind] ) );
            if ( by != m_by.end() )
                c = by->second;
            const double here = ( c.enjoyed + k * base ) / ( c.n + k );
            logSum[kind] += std::log( here / base );
            if ( a.first == 0 )
            {
                detail[kind].composerPlays = c.n;
                detail[kind].composerEnjoyed = c.enjoyed;
            }
            else
            {
                detail[kind].genrePlays = c.n;
                detail[kind].genreEnjoyed = c.enjoyed;
            }
        }
        ++nbAttributes;
    }
    if ( nbAttributes == 0 )
        return res;
    for ( size_t kind = 0; kind < NbFeatureKinds; ++kind )
    {
        if ( now[kind] == 0 )
            continue;
        auto f = detail[kind];
        f.kind = static_cast<uint8_t>( kind );
        f.value = now[kind];
        f.multiplier = std::exp( 2.0 * t.contextStrength * logSum[kind] / nbAttributes );
        res.push_back( f );
    }
    return res;
}

double ContextModel::factor( const Features& now, int64_t composerId,
                             int64_t genreId, const Tuning& t ) const
{
    double f = 1.0;
    for ( const auto& c : explain( now, composerId, genreId, t ) )
        f *= c.multiplier;
    return std::min( 2.0, std::max( 0.5, f ) );
}

/* ----------------------------------------------------------------- filter */

namespace
{

struct Parser
{
    const std::string& s;
    size_t i = 0;

    void skipSpace()
    {
        while ( i < s.size() && ( s[i] == ' ' || s[i] == '\t' ||
                                  s[i] == '\n' || s[i] == '\r' ) )
            ++i;
    }
    bool eat( char c )
    {
        skipSpace();
        if ( i < s.size() && s[i] == c )
        {
            ++i;
            return true;
        }
        return false;
    }
    bool string( std::string& out )
    {
        skipSpace();
        if ( i >= s.size() || s[i] != '"' )
            return false;
        ++i;
        out.clear();
        while ( i < s.size() && s[i] != '"' )
        {
            if ( s[i] == '\\' )
            {
                if ( ++i >= s.size() )
                    return false;
                switch ( s[i] )
                {
                    case '"': case '\\': case '/': out += s[i]; break;
                    case 'n': out += '\n'; break;
                    case 't': out += '\t'; break;
                    default: return false;
                }
            }
            else
                out += s[i];
            ++i;
        }
        if ( i >= s.size() )
            return false;
        ++i;
        return true;
    }
    /* A number or a string; anything else isn't used by a filter */
    bool value( std::string& out )
    {
        skipSpace();
        if ( i < s.size() && s[i] == '"' )
            return string( out );
        auto start = i;
        while ( i < s.size() && ( s[i] == '-' || ( s[i] >= '0' && s[i] <= '9' ) ) )
            ++i;
        out = s.substr( start, i - start );
        return !out.empty();
    }
};

bool parseInt( const std::string& text, int64_t& out )
{
    if ( text.empty() )
        return false;
    char* end = nullptr;
    errno = 0;
    auto v = std::strtoll( text.c_str(), &end, 10 );
    if ( errno != 0 || *end != 0 )
        return false;
    out = v;
    return true;
}

}

bool parseFilter( const std::string& text, Filter& out )
{
    out = Filter{};
    Parser p{ text };
    p.skipSpace();
    if ( p.i >= text.size() )
        return true;
    if ( p.eat( '{' ) == false )
        return false;
    if ( p.eat( '}' ) == false )
    {
        do
        {
            std::string key, value;
            if ( p.string( key ) == false || p.eat( ':' ) == false ||
                 p.value( value ) == false )
                return false;
            if ( key == "genre" )
                out.genre = value;
            else if ( key == "composer" )
                out.composer = value;
            else if ( key == "composerId" )
            {
                if ( parseInt( value, out.composerId ) == false )
                    return false;
            }
            else if ( key == "category" )
            {
                if ( parseInt( value, out.category ) == false || out.category < 0 )
                    return false;
            }
            else
                return false;
        } while ( p.eat( ',' ) );
        if ( p.eat( '}' ) == false )
            return false;
    }
    p.skipSpace();
    return p.i == text.size();
}

/* ----------------------------------------------------------------- random */

namespace
{
std::mutex RngMutex;
std::mt19937_64& rng()
{
    static std::mt19937_64 gen{ std::random_device{}() };
    return gen;
}
double random01()
{
    std::lock_guard<std::mutex> lock{ RngMutex };
    return std::uniform_real_distribution<double>{ 0.0, 1.0 }( rng() );
}
}

void seed( uint64_t value )
{
    std::lock_guard<std::mutex> lock{ RngMutex };
    rng().seed( value );
}

}

/* ---------------------------------------------------------------- picking */

namespace
{

using namespace radio;

/* Only integers and escaped text go into the SQL, never raw user text */
std::string quoted( const std::string& text )
{
    std::string res = "'";
    for ( auto c : text )
    {
        if ( c == '\'' )
            res += '\'';
        res += c;
    }
    return res + "'";
}

struct Recording
{
    int64_t key;
    int64_t albumId;
    std::vector<int64_t> mediaIds;
    float score;
    bool neverPlayed;
};

/* A piece is a work, or a single track that belongs to no work (pieceId is
 * then the negated media id, workId 0) */
struct Candidate
{
    int64_t pieceId;
    int64_t workId;
    int64_t composerId;
    /// Genre of the first track, 0 when it has none
    int64_t genreId;
    /// Kind of work (the work's category), -1 when unknown
    int64_t category = -1;
    std::string title;
    std::vector<Recording> recordings;
};

}

static std::vector<Candidate> loadCandidates( MediaLibraryPtr ml, const Filter& f )
{
    std::string where = " WHERE m.is_present = 1 AND m.type = " +
            std::to_string( static_cast<int>( IMedia::Type::Audio ) );
    if ( f.genre.empty() == false )
        /* Match the work, not the track: a work keeps all its movements even
         * if only some of them carry the genre tag */
        where += " AND (m.work_id IN (SELECT work_id FROM " + Media::Table::Name +
                 " WHERE work_id IS NOT NULL AND genre_id IN (SELECT id_genre"
                 " FROM Genre WHERE name = " + quoted( f.genre ) +
                 " COLLATE NOCASE)) OR (m.work_id IS NULL AND m.genre_id IN"
                 " (SELECT id_genre FROM Genre WHERE name = " + quoted( f.genre ) +
                 " COLLATE NOCASE)))";
    if ( f.composerId != 0 )
        where += " AND w.composer_id = " + std::to_string( f.composerId );
    if ( f.composer.empty() == false )
        where += " AND w.composer_id IN (SELECT id_composer FROM " +
                 Composer::Table::Name + " WHERE name = " + quoted( f.composer ) +
                 " COLLATE NOCASE)";
    if ( f.category >= 0 )
        where += " AND w.category = " + std::to_string( f.category );

    std::vector<Candidate> res;
    OPEN_READ_CONTEXT( ctx, ml->getConn() );
    sqlite::Statement stmt{ ctx.handle(),
        "SELECT COALESCE(m.work_id, -m.id_media), COALESCE(m.work_id, 0),"
        " COALESCE(w.composer_id, 0), COALESCE(w.title, m.title),"
        " COALESCE(m.album_id, 0),"
        /* a work's recordings are told apart by album, a lone track is its own */
        " CASE WHEN m.work_id IS NULL THEN m.id_media ELSE COALESCE(m.album_id, 0) END,"
        " m.id_media, COALESCE(m.genre_id, 0), COALESCE(w.category, -1) FROM " + Media::Table::Name +
        " m LEFT JOIN " + Work::Table::Name + " w ON w.id_work = m.work_id" + where +
        " ORDER BY COALESCE(m.work_id, -m.id_media), 6, m.disc_number,"
        /* Same order as IWork::tracks: numbered movements first, in order */
        " IFNULL(m.movement_number, 0) = 0, m.movement_number,"
        " m.track_number, m.filename, m.id_media" };
    stmt.execute();
    sqlite::Row row;
    while ( ( row = stmt.row() ) != nullptr )
    {
        auto pieceId = row.load<int64_t>( 0 );
        if ( res.empty() || res.back().pieceId != pieceId )
        {
            Candidate c;
            c.pieceId = pieceId;
            c.workId = row.load<int64_t>( 1 );
            c.composerId = row.load<int64_t>( 2 );
            c.genreId = row.load<int64_t>( 7 );
            c.category = row.load<int64_t>( 8 );
            c.title = row.load<std::string>( 3 );
            res.push_back( std::move( c ) );
        }
        auto key = row.load<int64_t>( 5 );
        auto& recs = res.back().recordings;
        if ( recs.empty() || recs.back().key != key )
            recs.push_back( Recording{ key, row.load<int64_t>( 4 ), {}, 0.f, true } );
        recs.back().mediaIds.push_back( row.load<int64_t>( 6 ) );
    }
    return res;
}

/* Replays the history to find where each recording's score stands */
static void scoreRecordings( MediaLibraryPtr ml, const Tuning& t,
                             std::vector<Candidate>& candidates )
{
    std::map<std::pair<int64_t, int64_t>, std::pair<float, bool>> scores;
    {
        OPEN_READ_CONTEXT( ctx, ml->getConn() );
        sqlite::Statement stmt{ ctx.handle(),
            "SELECT COALESCE(m.work_id, -m.id_media),"
            " CASE WHEN m.work_id IS NULL THEN m.id_media"
            " ELSE COALESCE(m.album_id, 0) END, e.action,"
            " e.fraction FROM " + PlayEvent::Table::Name + " e JOIN " +
            Media::Table::Name + " m ON m.id_media = e.media_id"
            " ORDER BY e.ts, e.id_event" };
        stmt.execute();
        sqlite::Row row;
        while ( ( row = stmt.row() ) != nullptr )
        {
            auto key = std::make_pair( row.load<int64_t>( 0 ), row.load<int64_t>( 1 ) );
            auto it = scores.find( key );
            if ( it == scores.end() )
                it = scores.emplace( key, std::make_pair( t.defaultScore, true ) ).first;
            it->second.first = applyEvent( it->second.first,
                    static_cast<PlayEventAction>( row.load<uint32_t>( 2 ) ),
                    static_cast<float>( row.load<double>( 3 ) ), t );
            it->second.second = false;
        }
    }
    for ( auto& c : candidates )
    {
        for ( auto& r : c.recordings )
        {
            auto it = scores.find( { c.pieceId, r.key } );
            if ( it == scores.end() )
            {
                r.score = t.defaultScore;
                r.neverPlayed = true;
            }
            else
            {
                r.score = it->second.first;
                r.neverPlayed = it->second.second;
            }
        }
    }
}

/* Works played lately, which the radio keeps away from */
static std::set<int64_t> recentWorks( MediaLibraryPtr ml, const Tuning& t )
{
    std::set<int64_t> res;
    OPEN_READ_CONTEXT( ctx, ml->getConn() );
    const std::string played = " WHERE (work_id IS NOT NULL OR media_id IS NOT NULL)"
            " AND action IN (" +
            std::to_string( static_cast<int>( PlayEventAction::Finished ) ) + "," +
            std::to_string( static_cast<int>( PlayEventAction::Skipped ) ) + ")";
    {
        sqlite::Statement stmt{ ctx.handle(),
            "SELECT COALESCE(work_id, -media_id) FROM " + PlayEvent::Table::Name + played +
            " ORDER BY ts DESC, id_event DESC LIMIT ?" };
        stmt.execute( t.repeatWorks );
        sqlite::Row row;
        while ( ( row = stmt.row() ) != nullptr )
            res.insert( row.load<int64_t>( 0 ) );
    }
    {
        sqlite::Statement stmt{ ctx.handle(),
            "SELECT DISTINCT COALESCE(work_id, -media_id) FROM " + PlayEvent::Table::Name + played +
            " AND ts >= ?" };
        stmt.execute( static_cast<int64_t>( ::time( nullptr ) ) -
                      static_cast<int64_t>( t.repeatHours ) * 3600 );
        sqlite::Row row;
        while ( ( row = stmt.row() ) != nullptr )
            res.insert( row.load<int64_t>( 0 ) );
    }
    return res;
}

/* What the history says about the circumstances (see ContextModel) */
static ContextModel loadContextModel( MediaLibraryPtr ml, const Tuning& t,
                                      const RadioContext& context )
{
    ContextModel model;
    OPEN_READ_CONTEXT( ctx, ml->getConn() );
    sqlite::Statement stmt{ ctx.handle(),
        "SELECT COALESCE(w.composer_id, 0), COALESCE(m.genre_id, 0),"
        " e.local_hour, e.weekday, e.month, e.weather, e.warmth, e.device,"
        " e.action, e.fraction, e.mood, e.ts FROM " + PlayEvent::Table::Name + " e JOIN " +
        Media::Table::Name + " m ON m.id_media = e.media_id LEFT JOIN " +
        Work::Table::Name + " w ON w.id_work = m.work_id"
        " WHERE e.action IN (" +
        std::to_string( static_cast<int>( PlayEventAction::Finished ) ) + "," +
        std::to_string( static_cast<int>( PlayEventAction::Skipped ) ) + "," +
        std::to_string( static_cast<int>( PlayEventAction::ThumbUp ) ) + "," +
        std::to_string( static_cast<int>( PlayEventAction::ThumbDown ) ) + ")" };
    stmt.execute();
    sqlite::Row row;
    while ( ( row = stmt.row() ) != nullptr )
    {
        const auto action = static_cast<PlayEventAction>( row.load<uint32_t>( 8 ) );
        const auto fraction = static_cast<float>( row.load<double>( 9 ) );
        /* A skip says "not now" or "not this" depending on how early it came,
         * either way the piece wasn't wanted in these circumstances */
        const bool enjoyed = action == PlayEventAction::Finished ||
                action == PlayEventAction::ThumbUp ||
                ( action == PlayEventAction::Skipped && fraction >= t.finishedFraction );
        auto features = contextFeatures( static_cast<int>( row.load<uint32_t>( 2 ) ),
                                    static_cast<int>( row.load<uint32_t>( 3 ) ),
                                    static_cast<int>( row.load<uint32_t>( 4 ) ),
                                    static_cast<uint8_t>( row.load<uint32_t>( 5 ) ),
                                    static_cast<uint8_t>( row.load<uint32_t>( 6 ) ),
                                    static_cast<uint8_t>( row.load<uint32_t>( 7 ) ),
                                    static_cast<uint8_t>( row.load<uint32_t>( 10 ) ), t );
        calendarFeatures( features, row.load<int64_t>( 11 ), context.latitude,
                          context.longitude, t );
        model.add( features, row.load<int64_t>( 0 ), row.load<int64_t>( 1 ), enjoyed );
    }
    return model;
}

/* ------------------------------------------------------------- momentum */

namespace
{
struct Recent
{
    int64_t genreId;
    int64_t category;
    bool enjoyed;
};
}

/* The last few pieces of this sitting (within t.momentumMinutes), newest first */
static std::vector<Recent> loadRecent( MediaLibraryPtr ml, const Tuning& t, int64_t nowTs )
{
    std::vector<Recent> res;
    if ( t.momentum == 0 )
        return res;
    OPEN_READ_CONTEXT( ctx, ml->getConn() );
    sqlite::Statement stmt{ ctx.handle(),
        "SELECT COALESCE(m.genre_id, 0), COALESCE(w.category, -1), e.action, e.fraction FROM " +
        PlayEvent::Table::Name + " e JOIN " + Media::Table::Name +
        " m ON m.id_media = e.media_id LEFT JOIN " + Work::Table::Name +
        " w ON w.id_work = m.work_id WHERE e.ts >= ? AND e.action IN (" +
        std::to_string( static_cast<int>( PlayEventAction::Finished ) ) + "," +
        std::to_string( static_cast<int>( PlayEventAction::Skipped ) ) + "," +
        std::to_string( static_cast<int>( PlayEventAction::ThumbUp ) ) + "," +
        std::to_string( static_cast<int>( PlayEventAction::ThumbDown ) ) +
        ") ORDER BY e.ts DESC, e.id_event DESC LIMIT 8" };
    stmt.execute( nowTs - static_cast<int64_t>( t.momentumMinutes ) * 60 );
    sqlite::Row row;
    while ( ( row = stmt.row() ) != nullptr )
    {
        const auto action = static_cast<PlayEventAction>( row.load<uint32_t>( 2 ) );
        const auto fraction = static_cast<float>( row.load<double>( 3 ) );
        Recent r;
        r.genreId = row.load<int64_t>( 0 );
        r.category = row.load<int64_t>( 1 );
        r.enjoyed = action == PlayEventAction::Finished || action == PlayEventAction::ThumbUp ||
                ( action == PlayEventAction::Skipped && fraction >= t.finishedFraction );
        res.push_back( r );
    }
    return res;
}

/* What the last pieces do to the odds of one with this genre and kind of work:
 * mode 1 leans toward what was enjoyed, mode 2 away from what keeps coming.
 * Each piece counts less than the one after it, one neutral piece is added so
 * that a single piece moves little, and the effect is never beyond 1.5 times. */
static double momentumFactor( const std::vector<Recent>& recent, int64_t genreId,
                              int64_t category, uint8_t mode )
{
    if ( mode == 0 || recent.empty() )
        return 1.0;
    double sumW = 1.0, score = 0, w = 1.0;
    for ( const auto& r : recent )
    {
        const int hits = ( genreId != 0 && r.genreId == genreId ? 1 : 0 ) +
                         ( category >= 0 && r.category == category ? 1 : 0 );
        score += w * hits * ( mode == 1 ? ( r.enjoyed ? 1 : -1 ) : 1 );
        sumW += w;
        w *= 0.75;
    }
    score /= 2.0 * sumW;
    return std::pow( 1.5, mode == 1 ? score : -score );
}

static Features currentFeatures( const RadioContext& c, const Tuning& t )
{
    time_t now = c.time != 0 ? static_cast<time_t>( c.time ) : ::time( nullptr );
    struct tm local;
#ifdef _WIN32
    localtime_s( &local, &now );
#else
    localtime_r( &now, &local );
#endif
    auto f = contextFeatures( c.hour >= 0 ? c.hour : local.tm_hour,
                              c.weekday >= 0 ? c.weekday : local.tm_wday,
                              c.month >= 0 ? c.month : local.tm_mon + 1,
                              c.weather, c.warmth, c.device, c.mood, t );
    calendarFeatures( f, c.time != 0 ? c.time : static_cast<int64_t>( now ),
                      c.latitude, c.longitude, t );
    return f;
}

static RadioPick toPick( const Candidate& c, const Recording& r, int64_t stationId )
{
    RadioPick p;
    p.workId = c.workId;
    p.albumId = r.albumId;
    p.stationId = stationId;
    p.mediaIds = r.mediaIds;
    p.workTitle = c.title;
    return p;
}

static const Recording& drawRecording( const Candidate& c, const Tuning& t,
                                       const Recording* exclude )
{
    std::vector<const Recording*> pool;
    for ( const auto& r : c.recordings )
    {
        if ( exclude == nullptr || r.key != exclude->key )
            pool.push_back( &r );
    }
    std::vector<double> w;
    for ( auto r : pool )
        w.push_back( weight( r->score, r->neverPlayed, t ) );
    return *pool[chooseIndex( w, random01() )];
}

void MediaLibrary::setRadioTuning( const RadioTuning& tuning )
{
    auto t = tuning;
    auto clamp = []( float& v, float lo, float hi ) { v = std::min( std::max( v, lo ), hi ); };
    clamp( t.earlySkipFraction, 0.f, 1.f );
    clamp( t.finishedFraction, 0.f, 1.f );
    /* An early skip can't be later than the point where a skip counts as listening */
    if ( t.earlySkipFraction > t.finishedFraction )
        t.earlySkipFraction = t.finishedFraction;
    for ( auto* v : { &t.thumbUp, &t.thumbDown, &t.earlySkip, &t.midSkip,
                      &t.finished, &t.anotherVersion } )
        clamp( *v, -4.f, 4.f );
    clamp( t.defaultScore, 1.f, 5.f );
    clamp( t.noveltyBoost, 0.1f, 10.f );
    clamp( t.sameComposerFactor, 0.f, 1.f );
    t.repeatHours = std::min<uint32_t>( t.repeatHours, 24 * 365 );
    t.repeatWorks = std::min<uint32_t>( t.repeatWorks, 100000 );
    std::lock_guard<compat::Mutex> lock( m_radioTuningMutex );
    m_radioTuning = t;
}

RadioTuning MediaLibrary::radioTuning() const
{
    std::lock_guard<compat::Mutex> lock( m_radioTuningMutex );
    return m_radioTuning;
}

std::vector<StationInfo> MediaLibrary::stations() const
{
    auto res = Station::list( this );
    for ( auto& s : res )
    {
        Filter filter;
        if ( s.filter.empty() == false && parseFilter( s.filter, filter ) == false )
            continue;
        s.nbPieces = static_cast<int64_t>( loadCandidates( this, filter ).size() );
        const std::string req = "SELECT COUNT(*) FROM " + PlayEvent::Table::Name +
                " WHERE station_id = ? AND action IN (" +
                std::to_string( static_cast<int>( PlayEventAction::Finished ) ) + ", " +
                std::to_string( static_cast<int>( PlayEventAction::Skipped ) ) + ")";
        OPEN_READ_CONTEXT( ctx, getConn() );
        sqlite::Statement stmt{ ctx.handle(), req };
        stmt.execute( s.id );
        auto row = stmt.row();
        if ( row != nullptr )
            s.nbPlayed = row.load<int64_t>( 0 );
    }
    return res;
}

RadioPick MediaLibrary::radioNext( int64_t stationId, int64_t previousWorkId,
                                   int64_t previousMediaId,
                                   const RadioContext& context )
{
    /* A piece without a work is known by its single track */
    const auto previousPiece = previousWorkId != 0 ? previousWorkId : -previousMediaId;
    const Tuning t = radioTuning();
    Filter filter;
    if ( stationId != 0 )
    {
        bool found = false;
        for ( const auto& s : Station::list( this ) )
        {
            if ( s.id == stationId )
            {
                found = true;
                if ( parseFilter( s.filter, filter ) == false )
                {
                    LOG_WARN( "Station ", stationId, " has an invalid filter" );
                    return {};
                }
            }
        }
        if ( found == false )
            return {};
    }

    auto candidates = loadCandidates( this, filter );
    if ( candidates.empty() )
        return {};
    scoreRecordings( this, t, candidates );

    /* Keep away from recent works; when that leaves nothing (a small station),
     * only avoid repeating the work that just played */
    auto recent = recentWorks( this, t );
    std::vector<const Candidate*> pool;
    for ( const auto& c : candidates )
    {
        if ( recent.count( c.pieceId ) == 0 )
            pool.push_back( &c );
    }
    if ( pool.empty() )
    {
        for ( const auto& c : candidates )
        {
            if ( c.pieceId != previousPiece )
                pool.push_back( &c );
        }
    }
    if ( pool.empty() )
        for ( const auto& c : candidates )
            pool.push_back( &c );
    /* The caller may not have recorded what just played yet: never follow a
     * work with itself while there is anything else to play, even if the rest
     * was played recently */
    if ( pool.size() == 1 && pool[0]->pieceId == previousPiece && candidates.size() > 1 )
    {
        pool.clear();
        for ( const auto& c : candidates )
        {
            if ( c.pieceId != previousPiece )
                pool.push_back( &c );
        }
    }
    else if ( pool.size() > 1 )
    {
        pool.erase( std::remove_if( pool.begin(), pool.end(),
                    [previousPiece]( const Candidate* c ) {
                        return c->pieceId == previousPiece; } ), pool.end() );
    }

    int64_t previousComposer = 0;
    if ( previousWorkId != 0 )
    {
        auto w = Work::fetch( this, previousWorkId );
        if ( w != nullptr )
            previousComposer = w->composerId();
    }

    const bool useContext = t.contextStrength > 0.f;
    ContextModel model;
    Features now{};
    if ( useContext )
    {
        model = loadContextModel( this, t, context );
        now = currentFeatures( context, t );
    }

    const int64_t nowTs = context.time != 0 ? context.time : static_cast<int64_t>( ::time( nullptr ) );
    const auto session = loadRecent( this, t, nowTs );

    std::vector<double> weights;
    for ( auto c : pool )
    {
        double sum = 0;
        for ( const auto& r : c->recordings )
            sum += weight( r.score, r.neverPlayed, t );
        auto w = sum / c->recordings.size();
        if ( previousComposer != 0 && c->composerId == previousComposer )
            w *= t.sameComposerFactor;
        if ( useContext )
            w *= model.factor( now, c->composerId, c->genreId, t );
        w *= momentumFactor( session, c->genreId, c->category, t.momentum );
        weights.push_back( w );
    }
    const auto& chosen = *pool[chooseIndex( weights, random01() )];
    return toPick( chosen, drawRecording( chosen, t, nullptr ), stationId );
}

RadioExplanation MediaLibrary::radioExplain( int64_t workId, int64_t mediaId,
                                             const RadioContext& context )
{
    RadioExplanation res;
    const Tuning t = radioTuning();
    const auto pieceId = workId != 0 ? workId : -mediaId;
    auto candidates = loadCandidates( this, Filter{} );
    scoreRecordings( this, t, candidates );

    const Candidate* piece = nullptr;
    double total = 0;
    for ( const auto& c : candidates )
    {
        double sum = 0;
        for ( const auto& r : c.recordings )
            sum += weight( r.score, r.neverPlayed, t );
        total += sum / c.recordings.size();
        if ( c.pieceId == pieceId )
            piece = &c;
    }
    if ( piece == nullptr )
        return res;

    const Recording* rec = &piece->recordings[0];
    for ( const auto& r : piece->recordings )
    {
        if ( std::find( r.mediaIds.begin(), r.mediaIds.end(), mediaId ) != r.mediaIds.end() )
            rec = &r;
    }
    res.found = true;
    res.workId = piece->workId;
    res.mediaId = mediaId;
    res.title = piece->title;
    res.nbRecordings = static_cast<uint32_t>( piece->recordings.size() );
    res.stars = rec->score;
    res.neverPlayed = rec->neverPlayed;
    res.ratedStars = mediaId != 0 ? rating( mediaId ) : 0;
    double sum = 0;
    for ( const auto& r : piece->recordings )
        sum += weight( r.score, r.neverPlayed, t );
    res.scoreWeight = sum / piece->recordings.size();
    res.averageWeight = total / candidates.size();

    if ( piece->composerId != 0 )
    {
        auto c = Composer::fetch( this, piece->composerId );
        if ( c != nullptr )
            res.composer = c->name();
    }
    {
        OPEN_READ_CONTEXT( ctx, getConn() );
        if ( piece->genreId != 0 )
        {
            sqlite::Statement stmt{ ctx.handle(),
                "SELECT name FROM Genre WHERE id_genre = ?" };
            stmt.execute( piece->genreId );
            auto row = stmt.row();
            if ( row != nullptr )
                res.genre = row.load<std::string>( 0 );
        }
        sqlite::Statement stmt{ ctx.handle(),
            "SELECT action, COUNT(*), MAX(ts) FROM " + PlayEvent::Table::Name +
            " WHERE " + ( piece->workId != 0 ? "work_id" : "media_id" ) +
            " = ? GROUP BY action" };
        stmt.execute( piece->workId != 0 ? piece->workId : mediaId );
        sqlite::Row row;
        while ( ( row = stmt.row() ) != nullptr )
        {
            const auto n = row.load<uint32_t>( 1 );
            switch ( static_cast<PlayEventAction>( row.load<uint32_t>( 0 ) ) )
            {
                case PlayEventAction::Finished:
                    res.nbFinished = n;
                    res.lastPlayed = std::max( res.lastPlayed, row.load<int64_t>( 2 ) );
                    break;
                case PlayEventAction::Skipped:
                    res.nbSkipped = n;
                    res.lastPlayed = std::max( res.lastPlayed, row.load<int64_t>( 2 ) );
                    break;
                case PlayEventAction::ThumbUp: res.nbThumbsUp = n; break;
                case PlayEventAction::ThumbDown: res.nbThumbsDown = n; break;
                default: break;
            }
        }
    }
    res.recent = piece->workId != 0 ?
            PlayEvent::list( this, "work_id", piece->workId, 10 ) :
            PlayEvent::list( this, "media_id", mediaId, 10 );

    if ( t.contextStrength > 0.f )
    {
        const auto model = loadContextModel( this, t, context );
        res.factors = model.explain( currentFeatures( context, t ), piece->composerId,
                                     piece->genreId, t );
        res.contextFactor = model.factor( currentFeatures( context, t ),
                                          piece->composerId, piece->genreId, t );
    }
    {
        const auto session = loadRecent( this, t, context.time != 0 ? context.time :
                                         static_cast<int64_t>( ::time( nullptr ) ) );
        res.momentumEvents = static_cast<uint32_t>( session.size() );
        res.momentumFactor = momentumFactor( session, piece->genreId, piece->category, t.momentum );
    }
    return res;
}

RadioPick MediaLibrary::radioAnotherVersion( int64_t workId, int64_t currentMediaId )
{
    /* Only a work has several recordings */
    if ( workId == 0 )
        return {};
    const Tuning t = radioTuning();
    auto candidates = loadCandidates( this, Filter{} );
    for ( auto& c : candidates )
    {
        if ( c.workId != workId )
            continue;
        std::vector<Candidate> one{ c };
        scoreRecordings( this, t, one );
        const Recording* current = nullptr;
        for ( const auto& r : one[0].recordings )
        {
            if ( std::find( r.mediaIds.begin(), r.mediaIds.end(), currentMediaId ) !=
                 r.mediaIds.end() )
                current = &r;
        }
        if ( one[0].recordings.size() < 2 || current == nullptr )
            return {};
        return toPick( one[0], drawRecording( one[0], t, current ), 0 );
    }
    return {};
}

}
