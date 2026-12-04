#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "Composer.h"
#include "Settings.h"
#include "database/SqliteTools.h"
#include "database/SqliteQuery.h"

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
uint32_t Composer::nbTracks() const { return m_nbTracks; }
uint32_t Composer::nbPresentTracks() const { return m_nbPresentTracks; }

void Composer::createTable( sqlite::Connection* dbConn )
{
    sqlite::Tools::executeRequest( dbConn,
                                   schema( Table::Name, Settings::DbModelVersion ) );
}

std::string Composer::schema( const std::string& tableName, uint32_t )
{
    assert( tableName == Table::Name );
    return "CREATE TABLE " + Table::Name +
    "("
        "id_composer INTEGER PRIMARY KEY AUTOINCREMENT,"
        "name TEXT COLLATE NOCASE UNIQUE ON CONFLICT FAIL,"
        "nb_tracks INTEGER NOT NULL DEFAULT 0,"
        "is_present INTEGER NOT NULL DEFAULT 0 "
            "CHECK(is_present <= nb_tracks)"
    ")";
}

bool Composer::checkDbModel( MediaLibraryPtr ml )
{
    OPEN_READ_CONTEXT( ctx, ml->getConn() );
    return sqlite::Tools::checkTableSchema(
                schema( Table::Name, Settings::DbModelVersion ), Table::Name );
}

std::shared_ptr<Composer> Composer::create( MediaLibraryPtr ml, std::string name )
{
    static const std::string req = "INSERT INTO " + Table::Name + "(name) VALUES(?)";
    auto self = std::make_shared<Composer>( ml, std::move( name ) );
    if ( insert( ml, self, req, self->m_name ) == false )
        return nullptr;
    return self;
}

std::shared_ptr<Composer> Composer::fromName( MediaLibraryPtr ml, const std::string& name )
{
    static const std::string req = "SELECT * FROM " + Table::Name + " WHERE name = ?";
    return fetch( ml, req, name );
}

}
