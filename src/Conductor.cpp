#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "Conductor.h"
#include "Settings.h"
#include "Media.h"
#include "database/SqliteTools.h"
#include "database/SqliteQuery.h"
#include "utils/Strings.h"

namespace medialibrary
{

const std::string Conductor::Table::Name = "Conductor";
const std::string Conductor::Table::PrimaryKeyColumn = "id_conductor";
int64_t Conductor::* const Conductor::Table::PrimaryKey = &Conductor::m_id;

Conductor::Conductor( MediaLibraryPtr ml, sqlite::Row& row )
    : m_ml( ml )
    , m_id( row.extract<decltype(m_id)>() )
    , m_name( row.extract<decltype(m_name)>() )
    , m_nbTracks( row.extract<decltype(m_nbTracks)>() )
    , m_nbPresentTracks( row.extract<decltype(m_nbPresentTracks)>() )
{
    /* name_folded is only a lookup key, it isn't kept in memory */
    row.extract<std::string>();

    assert( row.hasRemainingColumns() == false );
}

Conductor::Conductor( MediaLibraryPtr ml, std::string name )
    : m_ml( ml )
    , m_id( 0 )
    , m_name( std::move( name ) )
    , m_nbTracks( 0 )
    , m_nbPresentTracks( 0 )
{
}

int64_t Conductor::id() const { return m_id; }
const std::string& Conductor::name() const { return m_name; }
uint32_t Conductor::nbTracks() const { return m_nbTracks; }
uint32_t Conductor::nbPresentTracks() const { return m_nbPresentTracks; }

void Conductor::createTable( sqlite::Connection* dbConn )
{
    sqlite::Tools::executeRequest( dbConn,
                                   schema( Table::Name, Settings::DbModelVersion ) );
}

std::string Conductor::schema( const std::string& tableName, uint32_t )
{
    assert( tableName == Table::Name );
        return "CREATE TABLE " + Table::Name +
    "("
        "id_conductor INTEGER PRIMARY KEY AUTOINCREMENT,"
        "name TEXT COLLATE NOCASE,"
        "nb_tracks INTEGER NOT NULL DEFAULT 0,"
        "is_present INTEGER NOT NULL DEFAULT 0 "
            "CHECK(is_present <= nb_tracks),"
        "name_folded TEXT UNIQUE ON CONFLICT FAIL"
    ")";
}

void Conductor::createTriggers( sqlite::Connection* dbConn )
{
    for ( auto t : { Triggers::UpdateOnMediaConductorIdChange,
                     Triggers::UpdateIsPresent,
                     Triggers::UpdateOnTrackDelete,
                     Triggers::DeleteEmpty } )
        sqlite::Tools::executeRequest( dbConn,
                                       trigger( t, Settings::DbModelVersion ) );
}

std::string Conductor::trigger( Triggers trigger, uint32_t dbModel )
{
    switch ( trigger )
    {
        case Triggers::UpdateOnMediaConductorIdChange:
            return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
                   " AFTER UPDATE OF conductor_id ON " + Media::Table::Name +
                   " WHEN IFNULL(new.conductor_id, 0) != IFNULL(old.conductor_id, 0)"
                   " BEGIN"
                   " UPDATE " + Table::Name +
                       " SET is_present = is_present -"
                            " IIF(old.is_present != 0, 1, 0),"
                       " nb_tracks = nb_tracks - 1"
                       " WHERE old.conductor_id IS NOT NULL"
                            " AND id_conductor = old.conductor_id;"
                   " UPDATE " + Table::Name +
                       " SET is_present = is_present +"
                            " IIF(new.is_present != 0, 1, 0),"
                       " nb_tracks = nb_tracks + 1"
                       " WHERE new.conductor_id IS NOT NULL"
                            " AND id_conductor = new.conductor_id;"
                   " END";
        case Triggers::UpdateIsPresent:
            return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
                   " AFTER UPDATE OF is_present ON " + Media::Table::Name +
                   " WHEN new.conductor_id IS NOT NULL"
                   " AND old.is_present != new.is_present"
                   " BEGIN"
                   " UPDATE " + Table::Name + " SET is_present = is_present + "
                       "(CASE new.is_present WHEN 0 THEN -1 ELSE 1 END) "
                       "WHERE id_conductor = new.conductor_id;"
                   " END";
        case Triggers::UpdateOnTrackDelete:
            return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
                   " AFTER DELETE ON " + Media::Table::Name +
                   " WHEN old.conductor_id IS NOT NULL"
                   " BEGIN"
                   " UPDATE " + Table::Name +
                       " SET is_present = is_present -"
                            " IIF(old.is_present != 0, 1, 0),"
                       " nb_tracks = nb_tracks - 1"
                       " WHERE id_conductor = old.conductor_id;"
                   " END";
        case Triggers::DeleteEmpty:
            return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
                   " AFTER UPDATE OF nb_tracks ON " + Table::Name +
                   " WHEN new.nb_tracks = 0"
                   " BEGIN"
                   " DELETE FROM " + Table::Name +
                       " WHERE id_conductor = old.id_conductor;"
                   " END";
    }
    assert( !"Invalid trigger provided" );
    return "<invalid request>";
}

std::string Conductor::triggerName( Triggers trigger, uint32_t )
{
    switch ( trigger )
    {
        case Triggers::UpdateOnMediaConductorIdChange:
            return "conductor_update_on_media_conductor_id_change";
        case Triggers::UpdateIsPresent:
            return "conductor_update_is_present";
        case Triggers::UpdateOnTrackDelete:
            return "conductor_update_on_track_deleted";
        case Triggers::DeleteEmpty:
            return "conductor_delete_empty";
    }
    assert( !"Invalid trigger provided" );
    return "<invalid request>";
}

bool Conductor::checkDbModel( MediaLibraryPtr ml )
{
    OPEN_READ_CONTEXT( ctx, ml->getConn() );
    if ( sqlite::Tools::checkTableSchema(
                schema( Table::Name, Settings::DbModelVersion ), Table::Name ) == false )
        return false;
    auto check = []( Triggers t ) {
        return sqlite::Tools::checkTriggerStatement(
                    trigger( t, Settings::DbModelVersion ),
                    triggerName( t, Settings::DbModelVersion ) );
    };
    return check( Triggers::UpdateOnMediaConductorIdChange ) &&
           check( Triggers::UpdateIsPresent ) &&
           check( Triggers::UpdateOnTrackDelete ) &&
           check( Triggers::DeleteEmpty );
}

std::shared_ptr<Conductor> Conductor::create( MediaLibraryPtr ml, std::string name )
{
    static const std::string req = "INSERT INTO " + Table::Name +
            "(name, name_folded) VALUES(?, ?)";
    auto folded = utils::str::foldName( name );
    auto self = std::make_shared<Conductor>( ml, std::move( name ) );
    if ( insert( ml, self, req, self->m_name, folded ) == false )
        return nullptr;
    return self;
}

Query<IMedia> Conductor::tracks( const QueryParameters* params ) const
{
    return Media::tracksFromConductor( m_ml, m_id, params );
}

Query<IConductor> Conductor::listAll( MediaLibraryPtr ml, const QueryParameters* params,
                                   const std::string& pattern )
{
    std::string req = "FROM " + Table::Name;
    if ( params == nullptr || params->includeMissing == false )
        req += " WHERE is_present > 0";
    if ( pattern.empty() == false )
    {
        // Accent- and case-insensitive substring match on the folded name
        req += req.find( " WHERE " ) == std::string::npos ? " WHERE" : " AND";
        req += " name_folded LIKE ? ESCAPE '\\'";
    }

    std::string orderBy = " ORDER BY name COLLATE UTF8_NATURAL";
    if ( params != nullptr )
    {
        if ( params->sort != SortingCriteria::Default && params->sort != SortingCriteria::Alpha )
            LOG_WARN( "Unsupported sorting criteria, falling back to SortingCriteria::Alpha" );
        if ( params->desc == true )
            orderBy += " DESC";
    }
    if ( pattern.empty() == true )
        return make_query<Conductor, IConductor>( ml, "*", std::move( req ),
                                    std::move( orderBy ) ).build();
    return make_query<Conductor, IConductor>( ml, "*", std::move( req ), std::move( orderBy ),
                                utils::str::likePattern( pattern ) ).build();
}

std::shared_ptr<Conductor> Conductor::fromName( MediaLibraryPtr ml, const std::string& name )
{
    static const std::string req = "SELECT * FROM " + Table::Name +
            " WHERE name_folded = ?";
    return fetch( ml, req, utils::str::foldName( name ) );
}

}
