#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "Composer.h"
#include "Settings.h"
#include "Media.h"
#include "Work.h"
#include "database/SqliteTools.h"
#include "database/SqliteQuery.h"
#include "utils/Strings.h"

namespace medialibrary
{

const std::string Composer::Table::Name = "Composer";
const std::string Composer::Table::PrimaryKeyColumn = "id_composer";
int64_t Composer::* const Composer::Table::PrimaryKey = &Composer::m_id;

Composer::Composer( MediaLibraryPtr ml, sqlite::Row& row )
    : m_ml( ml )
    , m_id( row.extract<decltype(m_id)>() )
    , m_name( row.extract<decltype(m_name)>() )
    , m_nbTracks( row.extract<decltype(m_nbTracks)>() )
    , m_nbPresentTracks( row.extract<decltype(m_nbPresentTracks)>() )
{
    /* name_folded is only a lookup key, it isn't kept in memory */
    row.extract<std::string>();
    m_mbid = row.extract<std::string>();
    /* sort_name is only used for ordering */
    row.extract<std::string>();

    assert( row.hasRemainingColumns() == false );
}

Composer::Composer( MediaLibraryPtr ml, std::string name )
    : m_ml( ml )
    , m_id( 0 )
    , m_name( std::move( name ) )
    , m_nbTracks( 0 )
    , m_nbPresentTracks( 0 )
{
}

int64_t Composer::id() const { return m_id; }
const std::string& Composer::name() const { return m_name; }
std::string Composer::displayName() const { return utils::str::surnameFirst( m_name ); }
uint32_t Composer::nbTracks() const { return m_nbTracks; }
uint32_t Composer::nbPresentTracks() const { return m_nbPresentTracks; }

Query<IWork> Composer::works( const QueryParameters* params ) const
{
    return Work::listForComposer( m_ml, m_id, params );
}

Query<IMedia> Composer::tracks( const QueryParameters* params ) const
{
    return Media::tracksFromComposer( m_ml, m_id, params );
}

Query<IMedia> Composer::tracksWithoutWork( const QueryParameters* params ) const
{
    return Media::tracksFromComposerWithoutWork( m_ml, m_id, params );
}

void Composer::createTable( sqlite::Connection* dbConn )
{
    sqlite::Tools::executeRequest( dbConn,
                                   schema( Table::Name, Settings::DbModelVersion ) );
}

std::string Composer::schema( const std::string& tableName, uint32_t dbModel )
{
    assert( tableName == Table::Name );
        return "CREATE TABLE " + Table::Name +
    "("
        "id_composer INTEGER PRIMARY KEY AUTOINCREMENT,"
        "name TEXT COLLATE NOCASE,"
        "nb_tracks INTEGER NOT NULL DEFAULT 0,"
        "is_present INTEGER NOT NULL DEFAULT 0 "
            "CHECK(is_present <= nb_tracks),"
        "name_folded TEXT UNIQUE ON CONFLICT FAIL" +
        std::string( dbModel >= 47 ? ", mbid TEXT" : "" ) +
        std::string( dbModel >= 48 ? ", sort_name TEXT" : "" ) +
    ")";
}

void Composer::createTriggers( sqlite::Connection* dbConn )
{
    for ( auto t : { Triggers::UpdateOnMediaComposerIdChange,
                     Triggers::UpdateIsPresent,
                     Triggers::UpdateOnTrackDelete,
                     Triggers::DeleteEmpty } )
        sqlite::Tools::executeRequest( dbConn,
                                       trigger( t, Settings::DbModelVersion ) );
}

std::string Composer::trigger( Triggers trigger, uint32_t dbModel )
{
    switch ( trigger )
    {
        case Triggers::UpdateOnMediaComposerIdChange:
            return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
                   " AFTER UPDATE OF composer_id ON " + Media::Table::Name +
                   " WHEN IFNULL(new.composer_id, 0) != IFNULL(old.composer_id, 0)"
                   " BEGIN"
                   " UPDATE " + Table::Name +
                       " SET is_present = is_present -"
                            " IIF(old.is_present != 0, 1, 0),"
                       " nb_tracks = nb_tracks - 1"
                       " WHERE old.composer_id IS NOT NULL"
                            " AND id_composer = old.composer_id;"
                   " UPDATE " + Table::Name +
                       " SET is_present = is_present +"
                            " IIF(new.is_present != 0, 1, 0),"
                       " nb_tracks = nb_tracks + 1"
                       " WHERE new.composer_id IS NOT NULL"
                            " AND id_composer = new.composer_id;"
                   " END";
        case Triggers::UpdateIsPresent:
            return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
                   " AFTER UPDATE OF is_present ON " + Media::Table::Name +
                   " WHEN new.composer_id IS NOT NULL"
                   " AND old.is_present != new.is_present"
                   " BEGIN"
                   " UPDATE " + Table::Name + " SET is_present = is_present + "
                       "(CASE new.is_present WHEN 0 THEN -1 ELSE 1 END) "
                       "WHERE id_composer = new.composer_id;"
                   " END";
        case Triggers::UpdateOnTrackDelete:
            return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
                   " AFTER DELETE ON " + Media::Table::Name +
                   " WHEN old.composer_id IS NOT NULL"
                   " BEGIN"
                   " UPDATE " + Table::Name +
                       " SET is_present = is_present -"
                            " IIF(old.is_present != 0, 1, 0),"
                       " nb_tracks = nb_tracks - 1"
                       " WHERE id_composer = old.composer_id;"
                   " END";
        case Triggers::DeleteEmpty:
            return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
                   " AFTER UPDATE OF nb_tracks ON " + Table::Name +
                   " WHEN new.nb_tracks = 0"
                   " BEGIN"
                   " DELETE FROM " + Table::Name +
                       " WHERE id_composer = old.id_composer;"
                   " END";
    }
    assert( !"Invalid trigger provided" );
    return "<invalid request>";
}

std::string Composer::triggerName( Triggers trigger, uint32_t )
{
    switch ( trigger )
    {
        case Triggers::UpdateOnMediaComposerIdChange:
            return "composer_update_on_media_composer_id_change";
        case Triggers::UpdateIsPresent:
            return "composer_update_is_present";
        case Triggers::UpdateOnTrackDelete:
            return "composer_update_on_track_deleted";
        case Triggers::DeleteEmpty:
            return "composer_delete_empty";
    }
    assert( !"Invalid trigger provided" );
    return "<invalid request>";
}

bool Composer::checkDbModel( MediaLibraryPtr ml )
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
    return check( Triggers::UpdateOnMediaComposerIdChange ) &&
           check( Triggers::UpdateIsPresent ) &&
           check( Triggers::UpdateOnTrackDelete ) &&
           check( Triggers::DeleteEmpty );
}

std::shared_ptr<Composer> Composer::create( MediaLibraryPtr ml, std::string name,
                                            const std::string& mbid )
{
    static const std::string req = "INSERT INTO " + Table::Name +
            "(name, name_folded, mbid, sort_name) VALUES(?, ?, NULLIF(?, ''), ?)";
    auto folded = utils::str::foldName( name );
    auto self = std::make_shared<Composer>( ml, std::move( name ) );
    self->m_mbid = mbid;
    if ( insert( ml, self, req, self->m_name, folded, mbid,
                utils::str::sortName( self->m_name ) ) == false )
        return nullptr;
    return self;
}

std::shared_ptr<Composer> Composer::fromMbid( MediaLibraryPtr ml, const std::string& mbid )
{
    if ( mbid.empty() == true )
        return nullptr;
    static const std::string req = "SELECT * FROM " + Table::Name +
            " WHERE mbid = ?";
    return fetch( ml, req, mbid );
}

bool Composer::updateSortName( MediaLibraryPtr ml, int64_t id, const std::string& name )
{
    static const std::string req = "UPDATE " + Table::Name +
            " SET sort_name = ? WHERE id_composer = ?";
    return sqlite::Tools::executeUpdate( ml->getConn(), req,
                                         utils::str::sortName( name ), id );
}

const std::string& Composer::mbid() const { return m_mbid; }

bool Composer::setMbid( const std::string& mbid )
{
    static const std::string req = "UPDATE " + Table::Name +
            " SET mbid = NULLIF(?, '') WHERE id_composer = ?";
    if ( m_mbid == mbid )
        return true;
    if ( sqlite::Tools::executeUpdate( m_ml->getConn(), req, mbid, m_id ) == false )
        return false;
    m_mbid = mbid;
    return true;
}

std::shared_ptr<Composer> Composer::fromName( MediaLibraryPtr ml, const std::string& name )
{
    static const std::string req = "SELECT * FROM " + Table::Name +
            " WHERE name_folded = ?";
    return fetch( ml, req, utils::str::foldName( name ) );
}

Query<IComposer> Composer::listAll( MediaLibraryPtr ml, const QueryParameters* params,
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

    /* By surname, see utils::str::sortName */
    const char* dir = "";
    if ( params != nullptr )
    {
        if ( params->sort != SortingCriteria::Default && params->sort != SortingCriteria::Alpha )
            LOG_WARN( "Unsupported sorting criteria, falling back to SortingCriteria::Alpha" );
        if ( params->desc == true )
            dir = " DESC";
    }
    std::string orderBy = " ORDER BY sort_name COLLATE UTF8_NATURAL" + std::string( dir ) +
                          ", name COLLATE UTF8_NATURAL" + dir;
    if ( pattern.empty() == true )
        return make_query<Composer, IComposer>( ml, "*", std::move( req ),
                                    std::move( orderBy ) ).build();
    return make_query<Composer, IComposer>( ml, "*", std::move( req ), std::move( orderBy ),
                                utils::str::likePattern( pattern ) ).build();
}

}
