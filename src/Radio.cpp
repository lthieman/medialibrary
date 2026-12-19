/*****************************************************************************
 * Media Library - LJT-Classical radio mode: play events and stations
 *****************************************************************************
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#if HAVE_CONFIG_H
# include "config.h"
#endif

#include <limits>
#include "Radio.h"

#include <ctime>

#include "Media.h"
#include "Work.h"
#include "Composer.h"
#include "Settings.h"
#include "MediaLibrary.h"
#include "database/SqliteQuery.h"
#include "database/SqliteTools.h"

namespace medialibrary
{

const std::string PlayEvent::Table::Name = "PlayEvent";
const std::string Station::Table::Name = "Station";

/* ---------------------------------------------------------------- Station */

std::string Station::schema( const std::string& tableName, uint32_t dbModel )
{
    UNUSED_IN_RELEASE( tableName );
    UNUSED_IN_RELEASE( dbModel );
    assert( tableName == Table::Name );
    assert( dbModel >= 50 );
    return "CREATE TABLE " + Table::Name +
    "("
        "id_station INTEGER PRIMARY KEY AUTOINCREMENT,"
        "name TEXT NOT NULL,"
        "filter TEXT NOT NULL DEFAULT '',"
        "is_builtin BOOLEAN NOT NULL DEFAULT 0,"
        "creation_date UNSIGNED INTEGER NOT NULL,"
        "UNIQUE(name) ON CONFLICT FAIL"
    ")";
}

void Station::createTable( sqlite::Connection* dbConn )
{
    sqlite::Tools::executeRequest( dbConn, schema( Table::Name,
                                                   Settings::DbModelVersion ) );
}

bool Station::checkDbModel( MediaLibraryPtr ml )
{
    OPEN_READ_CONTEXT( ctx, ml->getConn() );
    return sqlite::Tools::checkTableSchema(
                schema( Table::Name, Settings::DbModelVersion ), Table::Name );
}

bool Station::createBuiltin( sqlite::Connection* dbConn )
{
    const std::string req = "INSERT INTO " + Table::Name +
            "(name, filter, is_builtin, creation_date) VALUES(?, '', 1, ?)";
    return sqlite::Tools::executeInsert( dbConn, req, std::string{ "Surprise me" },
                                         static_cast<int64_t>( ::time( nullptr ) ) ) != 0;
}

/* A station can be changed or removed if it exists and isn't built in */
static bool isEditable( MediaLibraryPtr ml, int64_t id )
{
    OPEN_READ_CONTEXT( ctx, ml->getConn() );
    sqlite::Statement stmt{ ctx.handle(),
        "SELECT is_builtin FROM " + Station::Table::Name + " WHERE id_station = ?" };
    stmt.execute( id );
    auto row = stmt.row();
    return row != nullptr && row.load<bool>( 0 ) == false;
}

int64_t Station::create( MediaLibraryPtr ml, const std::string& name,
                         const std::string& filter )
{
    if ( name.empty() )
        return 0;
    const std::string req = "INSERT INTO " + Table::Name +
            "(name, filter, is_builtin, creation_date) VALUES(?, ?, 0, ?)";
    try
    {
        return sqlite::Tools::executeInsert( ml->getConn(), req, name, filter,
                                             static_cast<int64_t>( ::time( nullptr ) ) );
    }
    catch ( const sqlite::errors::ConstraintUnique& )
    {
        return 0;
    }
}

bool Station::update( MediaLibraryPtr ml, int64_t id, const std::string& name,
                      const std::string& filter )
{
    if ( name.empty() || isEditable( ml, id ) == false )
        return false;
    const std::string req = "UPDATE " + Table::Name +
            " SET name = ?, filter = ? WHERE id_station = ? AND is_builtin = 0";
    try
    {
        return sqlite::Tools::executeUpdate( ml->getConn(), req, name, filter, id );
    }
    catch ( const sqlite::errors::ConstraintUnique& )
    {
        return false;
    }
}

bool Station::remove( MediaLibraryPtr ml, int64_t id )
{
    if ( isEditable( ml, id ) == false )
        return false;
    const std::string req = "DELETE FROM " + Table::Name +
            " WHERE id_station = ? AND is_builtin = 0";
    return sqlite::Tools::executeDelete( ml->getConn(), req, id );
}

std::vector<StationInfo> Station::list( MediaLibraryPtr ml )
{
    std::vector<StationInfo> res;
    OPEN_READ_CONTEXT( ctx, ml->getConn() );
    sqlite::Statement stmt{ ctx.handle(),
        "SELECT id_station, name, filter, is_builtin, creation_date FROM " +
        Table::Name + " ORDER BY is_builtin DESC, name COLLATE NOCASE" };
    stmt.execute();
    sqlite::Row row;
    while ( ( row = stmt.row() ) != nullptr )
    {
        StationInfo s;
        s.id = row.load<int64_t>( 0 );
        s.name = row.load<std::string>( 1 );
        s.filter = row.load<std::string>( 2 );
        s.builtin = row.load<bool>( 3 );
        s.creationDate = row.load<int64_t>( 4 );
        res.push_back( std::move( s ) );
    }
    return res;
}

/* -------------------------------------------------------------- PlayEvent */

std::string PlayEvent::schema( const std::string& tableName, uint32_t dbModel )
{
    UNUSED_IN_RELEASE( tableName );
    UNUSED_IN_RELEASE( dbModel );
    assert( tableName == Table::Name );
    assert( dbModel >= 50 );
    /* SET NULL: the history outlives the media, work or station it refers to */
    return "CREATE TABLE " + Table::Name +
    "("
        "id_event INTEGER PRIMARY KEY AUTOINCREMENT,"
        "media_id UNSIGNED INTEGER,"
        "work_id UNSIGNED INTEGER,"
        "station_id UNSIGNED INTEGER,"
        "ts UNSIGNED INTEGER NOT NULL,"
        "local_hour UNSIGNED INTEGER NOT NULL,"
        "weekday UNSIGNED INTEGER NOT NULL,"
        "month UNSIGNED INTEGER NOT NULL,"
        "action UNSIGNED INTEGER NOT NULL,"
        "fraction REAL NOT NULL,"
        "media_title TEXT,"
        "work_title TEXT" +
        /* Model 51: what the weather and the listening device were. The
         * spaces are how SQLite writes down a column added by ALTER TABLE,
         * which the schema check compares to. */
        std::string( dbModel >= 51 ?
            ", weather UNSIGNED INTEGER NOT NULL DEFAULT 0"
            ", warmth UNSIGNED INTEGER NOT NULL DEFAULT 0"
            ", device UNSIGNED INTEGER NOT NULL DEFAULT 0" : "" ) +
        /* Model 52: the mood the listener had declared */
        std::string( dbModel >= 52 ?
            ", mood UNSIGNED INTEGER NOT NULL DEFAULT 0" : "" ) + ","
        "FOREIGN KEY(media_id) REFERENCES " + Media::Table::Name +
            "(id_media) ON DELETE SET NULL,"
        "FOREIGN KEY(work_id) REFERENCES " + Work::Table::Name +
            "(id_work) ON DELETE SET NULL,"
        "FOREIGN KEY(station_id) REFERENCES " + Station::Table::Name +
            "(id_station) ON DELETE SET NULL"
    ")";
}

std::string PlayEvent::index( Indexes index, uint32_t dbModel )
{
    switch ( index )
    {
        case Indexes::Work:
            return "CREATE INDEX " + indexName( index, dbModel ) + " ON " +
                    Table::Name + "(work_id, ts)";
        case Indexes::Media:
            return "CREATE INDEX " + indexName( index, dbModel ) + " ON " +
                    Table::Name + "(media_id, ts)";
        case Indexes::Station:
            return "CREATE INDEX " + indexName( index, dbModel ) + " ON " +
                    Table::Name + "(station_id)";
    }
    return "<invalid request>";
}

std::string PlayEvent::indexName( Indexes index, uint32_t dbModel )
{
    UNUSED_IN_RELEASE( dbModel );
    assert( dbModel >= 50 );
    switch ( index )
    {
        case Indexes::Work:
            return "play_event_work_idx";
        case Indexes::Media:
            return "play_event_media_idx";
        case Indexes::Station:
            return "play_event_station_idx";
    }
    return "<invalid request>";
}

void PlayEvent::createTable( sqlite::Connection* dbConn )
{
    sqlite::Tools::executeRequest( dbConn, schema( Table::Name,
                                                   Settings::DbModelVersion ) );
}

void PlayEvent::createIndexes( sqlite::Connection* dbConn )
{
    for ( auto i : { Indexes::Work, Indexes::Media, Indexes::Station } )
        sqlite::Tools::executeRequest( dbConn, index( i, Settings::DbModelVersion ) );
}

bool PlayEvent::checkDbModel( MediaLibraryPtr ml )
{
    OPEN_READ_CONTEXT( ctx, ml->getConn() );
    if ( sqlite::Tools::checkTableSchema(
             schema( Table::Name, Settings::DbModelVersion ), Table::Name ) == false )
        return false;
    for ( auto i : { Indexes::Work, Indexes::Media, Indexes::Station } )
    {
        if ( sqlite::Tools::checkIndexStatement(
                 index( i, Settings::DbModelVersion ),
                 indexName( i, Settings::DbModelVersion ) ) == false )
            return false;
    }
    return true;
}

static sqlite::ForeignKey nullable( int64_t id )
{
    return sqlite::ForeignKey{ id };
}

bool PlayEvent::record( MediaLibraryPtr ml, int64_t mediaId, int64_t workId,
                        int64_t stationId, PlayEventAction action, float fraction,
                        const RadioContext& context )
{
    if ( fraction < 0.f )
        fraction = 0.f;
    else if ( fraction > 1.f )
        fraction = 1.f;
    const int64_t now = context.time != 0 ? context.time : ::time( nullptr );
    time_t t = static_cast<time_t>( now );
    struct tm local;
#ifdef _WIN32
    localtime_s( &local, &t );
#else
    localtime_r( &t, &local );
#endif
    const std::string req = "INSERT INTO " + Table::Name +
            "(media_id, work_id, station_id, ts, local_hour, weekday, month,"
            " action, fraction, media_title, work_title, weather, warmth, device, mood)"
            " VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";
    /* Snapshot the titles, the media and work can disappear later */
    std::string mediaTitle, workTitle;
    if ( mediaId != 0 )
    {
        auto m = Media::fetch( ml, mediaId );
        if ( m != nullptr )
            mediaTitle = m->title();
    }
    if ( workId != 0 )
    {
        auto w = Work::fetch( ml, workId );
        if ( w != nullptr )
            workTitle = w->title();
    }
    try
    {
        return sqlite::Tools::executeInsert( ml->getConn(), req,
                    nullable( mediaId ), nullable( workId ), nullable( stationId ),
                    now,
                    context.hour >= 0 ? context.hour : local.tm_hour,
                    context.weekday >= 0 ? context.weekday : local.tm_wday,
                    context.month >= 0 ? context.month : local.tm_mon + 1,
                    static_cast<uint32_t>( action ),
                    static_cast<double>( fraction ),
                    mediaTitle, workTitle,
                    static_cast<uint32_t>( context.weather ),
                    static_cast<uint32_t>( context.warmth ),
                    static_cast<uint32_t>( context.device ),
                    static_cast<uint32_t>( context.mood ) ) != 0;
    }
    catch ( const sqlite::errors::ConstraintForeignKey& )
    {
        return false;
    }
}

std::vector<PlayEventInfo> PlayEvent::list( MediaLibraryPtr ml, const char* column,
                                            int64_t id, uint32_t limit )
{
    std::vector<PlayEventInfo> res;
    OPEN_READ_CONTEXT( ctx, ml->getConn() );
    /* column is one of our own literals, never user input */
    sqlite::Statement stmt{ ctx.handle(),
        "SELECT id_event, media_id, work_id, station_id, ts, local_hour,"
        " weekday, month, action, fraction, media_title, work_title, weather,"
        " warmth, device,"
        " (SELECT c.name FROM " + Work::Table::Name + " w JOIN " + Composer::Table::Name +
        " c ON c.id_composer = w.composer_id WHERE w.id_work = " + Table::Name +
        ".work_id), mood FROM " + Table::Name +
        ( column != nullptr ? std::string{ " WHERE " } + column + " = ?" : std::string{} ) +
        ( column != nullptr ? " ORDER BY ts DESC, id_event DESC LIMIT ?"
                            : " ORDER BY ts ASC, id_event ASC LIMIT ?" ) };
    if ( column != nullptr )
        stmt.execute( id, limit );
    else
        stmt.execute( limit );
    sqlite::Row row;
    while ( ( row = stmt.row() ) != nullptr )
    {
        PlayEventInfo e;
        e.id = row.load<int64_t>( 0 );
        e.mediaId = row.load<int64_t>( 1 );
        e.workId = row.load<int64_t>( 2 );
        e.stationId = row.load<int64_t>( 3 );
        e.timestamp = row.load<int64_t>( 4 );
        e.localHour = static_cast<uint8_t>( row.load<uint32_t>( 5 ) );
        e.weekday = static_cast<uint8_t>( row.load<uint32_t>( 6 ) );
        e.month = static_cast<uint8_t>( row.load<uint32_t>( 7 ) );
        e.action = static_cast<PlayEventAction>( row.load<uint32_t>( 8 ) );
        e.fraction = static_cast<float>( row.load<double>( 9 ) );
        e.mediaTitle = row.load<std::string>( 10 );
        e.workTitle = row.load<std::string>( 11 );
        e.weather = static_cast<uint8_t>( row.load<uint32_t>( 12 ) );
        e.warmth = static_cast<uint8_t>( row.load<uint32_t>( 13 ) );
        e.device = static_cast<uint8_t>( row.load<uint32_t>( 14 ) );
        e.composer = row.load<std::string>( 15 );
        e.mood = static_cast<uint8_t>( row.load<uint32_t>( 16 ) );
        res.push_back( e );
    }
    return res;
}

/* ------------------------------------------------- MediaLibrary front end */

bool MediaLibrary::recordPlayEvent( int64_t mediaId, int64_t workId,
                                    int64_t stationId, PlayEventAction action,
                                    float fraction, const RadioContext& context )
{
    return PlayEvent::record( this, mediaId, workId, stationId, action, fraction,
                              context );
}

std::vector<PlayEventInfo> MediaLibrary::playEventsForWork( int64_t workId,
                                                            uint32_t limit ) const
{
    return PlayEvent::list( this, "work_id", workId, limit );
}

std::vector<PlayEventInfo> MediaLibrary::playEventsForMedia( int64_t mediaId,
                                                             uint32_t limit ) const
{
    return PlayEvent::list( this, "media_id", mediaId, limit );
}

std::vector<PlayEventInfo> MediaLibrary::allPlayEvents() const
{
    return PlayEvent::list( this, nullptr, 0, std::numeric_limits<int32_t>::max() );
}

namespace
{
/* Ids of the rows a query finds; the parameters are bound, never pasted */
template <typename... Args>
std::vector<int64_t> findIds( MediaLibraryPtr ml, const std::string& sql, Args&&... args )
{
    std::vector<int64_t> ids;
    OPEN_READ_CONTEXT( ctx, ml->getConn() );
    sqlite::Statement stmt{ ctx.handle(), sql };
    stmt.execute( std::forward<Args>( args )... );
    sqlite::Row row;
    while ( ( row = stmt.row() ) != nullptr )
        ids.push_back( row.load<int64_t>( 0 ) );
    return ids;
}
}

PlayEventImportResult MediaLibrary::importPlayEvents( const std::vector<PlayEventImport>& events )
{
    PlayEventImportResult res;
    const std::string eventTable = PlayEvent::Table::Name;
    auto t = getConn()->newTransaction();
    for ( const auto& in : events )
    {
        const auto& e = in.event;
        if ( e.timestamp <= 0 || e.localHour > 23 || e.weekday > 6 ||
             e.month < 1 || e.month > 12 || e.weather > 6 || e.warmth > 5 ||
             e.device > 2 || e.mood > 6 || static_cast<int>( e.action ) < 1 ||
             static_cast<int>( e.action ) > 6 || !( e.fraction >= 0.f ) )
        {
            ++res.rejected;
            continue;
        }
        const float fraction = e.fraction > 1.f ? 1.f : e.fraction;
        auto same = findIds( this, "SELECT id_event FROM " + eventTable +
                " WHERE ts = ? AND action = ? AND COALESCE(work_title, '') = ?"
                " AND COALESCE(media_title, '') = ?",
                e.timestamp, static_cast<uint32_t>( e.action ), e.workTitle, e.mediaTitle );
        if ( same.empty() == false )
        {
            ++res.duplicates;
            continue;
        }

        int64_t workId = 0, mediaId = 0, stationId = 0;
        if ( e.workTitle.empty() == false )
        {
            std::vector<int64_t> found;
            if ( e.composer.empty() == false )
                found = findIds( this, "SELECT w.id_work FROM " + Work::Table::Name +
                        " w JOIN " + Composer::Table::Name + " c ON c.id_composer = w.composer_id"
                        " WHERE w.title = ? AND c.name = ?", e.workTitle, e.composer );
            if ( found.empty() )
                found = findIds( this, "SELECT id_work FROM " + Work::Table::Name +
                        " WHERE title = ?", e.workTitle );
            if ( found.size() == 1 )
                workId = found[0];
        }
        if ( e.mediaTitle.empty() == false )
        {
            std::vector<int64_t> found;
            if ( workId != 0 )
                found = findIds( this, "SELECT id_media FROM " + Media::Table::Name +
                        " WHERE title = ? AND work_id = ?", e.mediaTitle, workId );
            else
                found = findIds( this, "SELECT id_media FROM " + Media::Table::Name +
                        " WHERE title = ?", e.mediaTitle );
            if ( found.size() == 1 )
                mediaId = found[0];
        }
        if ( in.station.empty() == false )
        {
            auto found = findIds( this, "SELECT id_station FROM " + Station::Table::Name +
                    " WHERE name = ?", in.station );
            if ( found.size() == 1 )
                stationId = found[0];
        }

        const std::string req = "INSERT INTO " + eventTable +
                "(media_id, work_id, station_id, ts, local_hour, weekday, month,"
                " action, fraction, media_title, work_title, weather, warmth, device, mood)"
                " VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";
        try
        {
            sqlite::Tools::executeInsert( getConn(), req,
                    nullable( mediaId ), nullable( workId ), nullable( stationId ),
                    e.timestamp, static_cast<uint32_t>( e.localHour ),
                    static_cast<uint32_t>( e.weekday ), static_cast<uint32_t>( e.month ),
                    static_cast<uint32_t>( e.action ), static_cast<double>( fraction ),
                    e.mediaTitle, e.workTitle, static_cast<uint32_t>( e.weather ),
                    static_cast<uint32_t>( e.warmth ), static_cast<uint32_t>( e.device ),
                    static_cast<uint32_t>( e.mood ) );
        }
        catch ( const sqlite::errors::ConstraintForeignKey& )
        {
            ++res.rejected;
            continue;
        }
        ++res.added;
        if ( workId != 0 || mediaId != 0 )
            ++res.linked;
    }
    t->commit();
    return res;
}

bool MediaLibrary::setRating( int64_t mediaId, uint8_t stars )
{
    if ( stars > 5 )
        return false;
    auto m = Media::fetch( this, mediaId );
    if ( m == nullptr )
        return false;
    auto ok = stars == 0 ? m->unsetMetadata( IMedia::MetadataType::Rating )
                         : m->setMetadata( IMedia::MetadataType::Rating,
                                           static_cast<int64_t>( stars ) );
    if ( ok == false )
        return false;
    return PlayEvent::record( this, mediaId, m->workId(), 0,
                              PlayEventAction::Rated, stars / 5.f );
}

uint8_t MediaLibrary::rating( int64_t mediaId ) const
{
    auto m = Media::fetch( this, mediaId );
    if ( m == nullptr )
        return 0;
    const auto& md = m->metadata( IMedia::MetadataType::Rating );
    if ( md.isSet() == false )
        return 0;
    auto v = md.asInt();
    return v < 1 || v > 5 ? 0 : static_cast<uint8_t>( v );
}

int64_t MediaLibrary::createStation( const std::string& name,
                                     const std::string& filter )
{
    return Station::create( this, name, filter );
}

bool MediaLibrary::updateStation( int64_t stationId, const std::string& name,
                                  const std::string& filter )
{
    return Station::update( this, stationId, name, filter );
}

bool MediaLibrary::deleteStation( int64_t stationId )
{
    return Station::remove( this, stationId );
}

}
