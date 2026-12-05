#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "Work.h"
#include "utils/Catalogue.h"
#include "utils/WorkCategory.h"
#include "Settings.h"
#include "Media.h"
#include "database/SqliteTools.h"
#include "database/SqliteQuery.h"
#include "utils/Strings.h"

namespace medialibrary
{

const std::string Work::Table::Name = "Work";
const std::string Work::Table::PrimaryKeyColumn = "id_work";
int64_t Work::* const Work::Table::PrimaryKey = &Work::m_id;

Work::Work( MediaLibraryPtr ml, sqlite::Row& row )
    : m_ml( ml )
    , m_id( row.extract<decltype(m_id)>() )
    , m_composerId( row.extract<decltype(m_composerId)>() )
    , m_title( row.extract<decltype(m_title)>() )
    , m_nbTracks( row.extract<decltype(m_nbTracks)>() )
    , m_nbPresentTracks( row.extract<decltype(m_nbPresentTracks)>() )
{
    /* title_folded is only a lookup key, it isn't kept in memory */
    row.extract<std::string>();
    m_cataloguePrefix = row.extract<std::string>();
    m_catalogueMajor = row.extract<uint32_t>();
    m_catalogueMinor = row.extract<uint32_t>();
    m_category = row.extract<uint32_t>();

    assert( row.hasRemainingColumns() == false );
}

Work::Work( MediaLibraryPtr ml, int64_t composerId, std::string title )
    : m_ml( ml )
    , m_id( 0 )
    , m_composerId( composerId )
    , m_title( std::move( title ) )
    , m_nbTracks( 0 )
    , m_nbPresentTracks( 0 )
    , m_catalogueMajor( 0 )
    , m_catalogueMinor( 0 )
    , m_category( static_cast<uint32_t>( utils::category::classify( m_title ) ) )
{
    utils::catalogue::Number n;
    if ( utils::catalogue::parse( m_title, n ) == true )
    {
        m_cataloguePrefix = std::move( n.prefix );
        m_catalogueMajor = n.major;
        m_catalogueMinor = n.minor;
    }
}

int64_t Work::id() const { return m_id; }
int64_t Work::composerId() const { return m_composerId; }
const std::string& Work::title() const { return m_title; }

std::string Work::catalogueNumber() const
{
    utils::catalogue::Number n;
    n.prefix = m_cataloguePrefix;
    n.major = m_catalogueMajor;
    n.minor = m_catalogueMinor;
    return utils::catalogue::format( n );
}
uint32_t Work::category() const { return m_category; }
uint32_t Work::nbTracks() const { return m_nbTracks; }
uint32_t Work::nbPresentTracks() const { return m_nbPresentTracks; }

Query<IMedia> Work::tracks( const QueryParameters* params ) const
{
    return Media::tracksFromWork( m_ml, m_id, params );
}

void Work::createTable( sqlite::Connection* dbConn )
{
    sqlite::Tools::executeRequest( dbConn,
                                   schema( Table::Name, Settings::DbModelVersion ) );
}

std::string Work::schema( const std::string& tableName, uint32_t dbModel )
{
    assert( tableName == Table::Name );
    return "CREATE TABLE " + Table::Name +
    "("
        "id_work INTEGER PRIMARY KEY AUTOINCREMENT,"
        "composer_id UNSIGNED INTEGER NOT NULL,"
        "title TEXT COLLATE NOCASE,"
        "nb_tracks INTEGER NOT NULL DEFAULT 0,"
        "is_present INTEGER NOT NULL DEFAULT 0 "
            "CHECK(is_present <= nb_tracks),"
        "title_folded TEXT NOT NULL" +
        /* Columns added by ALTER TABLE end up before the table constraints */
        std::string( dbModel >= 46 ?
            ", catalogue_prefix TEXT"
            ", catalogue_major UNSIGNED INTEGER"
            ", catalogue_minor UNSIGNED INTEGER" : "" ) +
        std::string( dbModel >= 49 ? ", category UNSIGNED INTEGER" : "" ) +
        ",UNIQUE(composer_id, title_folded) ON CONFLICT FAIL"
    ")";
}

void Work::createTriggers( sqlite::Connection* dbConn )
{
    for ( auto t : { Triggers::UpdateOnMediaWorkIdChange,
                     Triggers::UpdateIsPresent,
                     Triggers::UpdateOnTrackDelete,
                     Triggers::DeleteEmpty } )
        sqlite::Tools::executeRequest( dbConn,
                                       trigger( t, Settings::DbModelVersion ) );
}

std::string Work::trigger( Triggers trigger, uint32_t dbModel )
{
    switch ( trigger )
    {
        case Triggers::UpdateOnMediaWorkIdChange:
            return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
                   " AFTER UPDATE OF work_id ON " + Media::Table::Name +
                   " WHEN IFNULL(new.work_id, 0) != IFNULL(old.work_id, 0)"
                   " BEGIN"
                   " UPDATE " + Table::Name +
                       " SET is_present = is_present -"
                            " IIF(old.is_present != 0, 1, 0),"
                       " nb_tracks = nb_tracks - 1"
                       " WHERE old.work_id IS NOT NULL"
                            " AND id_work = old.work_id;"
                   " UPDATE " + Table::Name +
                       " SET is_present = is_present +"
                            " IIF(new.is_present != 0, 1, 0),"
                       " nb_tracks = nb_tracks + 1"
                       " WHERE new.work_id IS NOT NULL"
                            " AND id_work = new.work_id;"
                   " END";
        case Triggers::UpdateIsPresent:
            return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
                   " AFTER UPDATE OF is_present ON " + Media::Table::Name +
                   " WHEN new.work_id IS NOT NULL"
                   " AND old.is_present != new.is_present"
                   " BEGIN"
                   " UPDATE " + Table::Name + " SET is_present = is_present + "
                       "(CASE new.is_present WHEN 0 THEN -1 ELSE 1 END) "
                       "WHERE id_work = new.work_id;"
                   " END";
        case Triggers::UpdateOnTrackDelete:
            return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
                   " AFTER DELETE ON " + Media::Table::Name +
                   " WHEN old.work_id IS NOT NULL"
                   " BEGIN"
                   " UPDATE " + Table::Name +
                       " SET is_present = is_present -"
                            " IIF(old.is_present != 0, 1, 0),"
                       " nb_tracks = nb_tracks - 1"
                       " WHERE id_work = old.work_id;"
                   " END";
        case Triggers::DeleteEmpty:
            return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
                   " AFTER UPDATE OF nb_tracks ON " + Table::Name +
                   " WHEN new.nb_tracks = 0"
                   " BEGIN"
                   " DELETE FROM " + Table::Name +
                       " WHERE id_work = old.id_work;"
                   " END";
    }
    assert( !"Invalid trigger provided" );
    return "<invalid request>";
}
std::string Work::triggerName( Triggers trigger, uint32_t )
{
    switch ( trigger )
    {
        case Triggers::UpdateOnMediaWorkIdChange:
            return "work_update_on_media_work_id_change";
        case Triggers::UpdateIsPresent:
            return "work_update_is_present";
        case Triggers::UpdateOnTrackDelete:
            return "work_update_on_track_deleted";
        case Triggers::DeleteEmpty:
            return "work_delete_empty";
    }
    assert( !"Invalid trigger provided" );
    return "<invalid request>";
}

bool Work::checkDbModel( MediaLibraryPtr ml )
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
    return check( Triggers::UpdateOnMediaWorkIdChange ) &&
           check( Triggers::UpdateIsPresent ) &&
           check( Triggers::UpdateOnTrackDelete ) &&
           check( Triggers::DeleteEmpty );
}

bool Work::updateCatalogue( MediaLibraryPtr ml, int64_t workId,
                            const std::string& title )
{
    static const std::string req = "UPDATE " + Table::Name +
            " SET catalogue_prefix = ?, catalogue_major = ?, catalogue_minor = ?"
            " WHERE id_work = ?";
    utils::catalogue::Number n;
    if ( utils::catalogue::parse( title, n ) == false )
        return true;
    return sqlite::Tools::executeUpdate( ml->getConn(), req, n.prefix, n.major,
                                         n.minor, workId );
}

bool Work::updateCategory( MediaLibraryPtr ml, int64_t workId, const std::string& title )
{
    static const std::string req = "UPDATE " + Table::Name +
            " SET category = ? WHERE id_work = ?";
    return sqlite::Tools::executeUpdate(
                ml->getConn(), req,
                static_cast<uint32_t>( utils::category::classify( title ) ), workId );
}

std::shared_ptr<Work> Work::create( MediaLibraryPtr ml, int64_t composerId,
                                    std::string title )
{
    static const std::string req = "INSERT INTO " + Table::Name +
            "(composer_id, title, title_folded, catalogue_prefix, catalogue_major,"
            " catalogue_minor, category) VALUES(?, ?, ?, NULLIF(?, ''), ?, ?, ?)";
    auto folded = utils::str::foldName( title );
    auto self = std::make_shared<Work>( ml, composerId, std::move( title ) );
    if ( insert( ml, self, req, composerId, self->m_title, folded,
                 self->m_cataloguePrefix,
                 self->m_catalogueMajor, self->m_catalogueMinor,
                 self->m_category ) == false )
        return nullptr;
    return self;
}

std::shared_ptr<Work> Work::fromTitle( MediaLibraryPtr ml, int64_t composerId,
                                       const std::string& title )
{
    static const std::string req = "SELECT * FROM " + Table::Name +
            " WHERE composer_id = ? AND title_folded = ?";
    return fetch( ml, req, composerId, utils::str::foldName( title ) );
}

Query<IWork> Work::listForComposer( MediaLibraryPtr ml, int64_t composerId,
                                   const QueryParameters* params )
{
    std::string req = "FROM " + Table::Name + " WHERE composer_id = ?";
    if ( params == nullptr || params->includeMissing == false )
        req += " AND is_present > 0";

    std::string orderBy;
    if ( params != nullptr && params->sort == SortingCriteria::Category )
    {
        /* Grouped by category, alphabetically inside a group (the catalogue
         * numbers of different forms and instruments don't mix well) */
        const char* dir = params->desc == true ? " DESC" : "";
        orderBy = " ORDER BY category" + std::string( dir ) +
                  ", title COLLATE UTF8_NATURAL" + dir;
    }
    else if ( params != nullptr && params->sort == SortingCriteria::CatalogueNumber )
    {
        /* Works without a catalogue number go last, in either direction.
         * A composer's main catalogue (the prefix shared by most of their
         * works, e.g. Op. for Beethoven) comes first, then the others
         * alphabetically (Hess, WoO), each by number. */
        const char* dir = params->desc == true ? " DESC" : "";
        orderBy = " ORDER BY catalogue_prefix IS NULL,"
                  " (SELECT COUNT(*) FROM " + Table::Name + " w2"
                  " WHERE w2.composer_id = " + Table::Name + ".composer_id"
                  " AND w2.catalogue_prefix = " + Table::Name + ".catalogue_prefix) " +
                  ( params->desc == true ? "ASC" : "DESC" ) +
                  ", catalogue_prefix" + std::string( dir ) +
                  ", catalogue_major" + dir +
                  ", catalogue_minor" + dir + ", title COLLATE UTF8_NATURAL";
    }
    else
    {
        orderBy = " ORDER BY title COLLATE UTF8_NATURAL";
        if ( params != nullptr )
        {
            if ( params->sort != SortingCriteria::Default && params->sort != SortingCriteria::Alpha )
                LOG_WARN( "Unsupported sorting criteria, falling back to SortingCriteria::Alpha" );
            if ( params->desc == true )
                orderBy += " DESC";
        }
    }
    return make_query<Work, IWork>( ml, "*", std::move( req ),
                                    std::move( orderBy ), composerId ).build();
}

}
