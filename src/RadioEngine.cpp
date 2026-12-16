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
        " m.id_media FROM " + Media::Table::Name +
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
                                   int64_t previousMediaId )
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
     * work with itself while there is anything else to play */
    if ( pool.size() > 1 )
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

    std::vector<double> weights;
    for ( auto c : pool )
    {
        double sum = 0;
        for ( const auto& r : c->recordings )
            sum += weight( r.score, r.neverPlayed, t );
        auto w = sum / c->recordings.size();
        if ( previousComposer != 0 && c->composerId == previousComposer )
            w *= t.sameComposerFactor;
        weights.push_back( w );
    }
    const auto& chosen = *pool[chooseIndex( weights, random01() )];
    return toPick( chosen, drawRecording( chosen, t, nullptr ), stationId );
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
