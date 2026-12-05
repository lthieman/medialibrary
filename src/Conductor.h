#pragma once

#include "medialibrary/Types.h"
#include "database/DatabaseHelpers.h"

namespace medialibrary
{

class Conductor : public DatabaseHelpers<Conductor>
{
public:
    struct Table
    {
        static const std::string Name;
        static const std::string PrimaryKeyColumn;
        static int64_t Conductor::*const PrimaryKey;
    };

    enum class Triggers : uint8_t
    {
        UpdateOnMediaConductorIdChange,
        UpdateIsPresent,
        UpdateOnTrackDelete,
        DeleteEmpty,
    };

    Conductor( MediaLibraryPtr ml, sqlite::Row& row );
    Conductor( MediaLibraryPtr ml, std::string name );

    int64_t id() const;
    const std::string& name() const;
    uint32_t nbTracks() const;
    uint32_t nbPresentTracks() const;

    static void createTable( sqlite::Connection* dbConn );
    static void createTriggers( sqlite::Connection* dbConn );
    static std::string trigger( Triggers trigger, uint32_t dbModel );
    static std::string triggerName( Triggers trigger, uint32_t dbModel );
    static std::string schema( const std::string& tableName, uint32_t dbModel );
    static bool checkDbModel( MediaLibraryPtr ml );
    static std::shared_ptr<Conductor> create( MediaLibraryPtr ml, std::string name );
    static std::shared_ptr<Conductor> fromName( MediaLibraryPtr ml, const std::string& name );

private:
    MediaLibraryPtr m_ml;
    int64_t m_id;
    const std::string m_name;
    uint32_t m_nbTracks;
    uint32_t m_nbPresentTracks;

    friend Conductor::Table;
};

}
