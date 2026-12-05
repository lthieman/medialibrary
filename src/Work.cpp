#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "Work.h"
#include "Settings.h"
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

    assert( row.hasRemainingColumns() == false );
}

Work::Work( MediaLibraryPtr ml, int64_t composerId, std::string title )
    : m_ml( ml )
    , m_id( 0 )
    , m_composerId( composerId )
    , m_title( std::move( title ) )
    , m_nbTracks( 0 )
    , m_nbPresentTracks( 0 )
{
}

int64_t Work::id() const { return m_id; }
int64_t Work::composerId() const { return m_composerId; }
const std::string& Work::title() const { return m_title; }
uint32_t Work::nbTracks() const { return m_nbTracks; }
uint32_t Work::nbPresentTracks() const { return m_nbPresentTracks; }

void Work::createTable( sqlite::Connection* dbConn )
{
    sqlite::Tools::executeRequest( dbConn,
                                   schema( Table::Name, Settings::DbModelVersion ) );
}

std::string Work::schema( const std::string& tableName, uint32_t )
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
        "title_folded TEXT NOT NULL,"
        "UNIQUE(composer_id, title_folded) ON CONFLICT FAIL"
    ")";
}

bool Work::checkDbModel( MediaLibraryPtr ml )
{
    OPEN_READ_CONTEXT( ctx, ml->getConn() );
    return sqlite::Tools::checkTableSchema(
                schema( Table::Name, Settings::DbModelVersion ), Table::Name );
}

std::shared_ptr<Work> Work::create( MediaLibraryPtr ml, int64_t composerId,
                                    std::string title )
{
    static const std::string req = "INSERT INTO " + Table::Name +
            "(composer_id, title, title_folded) VALUES(?, ?, ?)";
    auto folded = utils::str::foldName( title );
    auto self = std::make_shared<Work>( ml, composerId, std::move( title ) );
    if ( insert( ml, self, req, composerId, self->m_title, folded ) == false )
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

}
