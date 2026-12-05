#pragma once

#include "medialibrary/IConductor.h"
#include "medialibrary/Types.h"
#include "database/DatabaseHelpers.h"

namespace medialibrary
{

class Conductor : public IConductor, public DatabaseHelpers<Conductor>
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

    virtual int64_t id() const override;
    virtual const std::string& name() const override;
    virtual uint32_t nbTracks() const override;
    virtual uint32_t nbPresentTracks() const override;
    virtual Query<IMedia> tracks( const QueryParameters* params ) const override;

    static void createTable( sqlite::Connection* dbConn );
    static void createTriggers( sqlite::Connection* dbConn );
    static std::string trigger( Triggers trigger, uint32_t dbModel );
    static std::string triggerName( Triggers trigger, uint32_t dbModel );
    static std::string schema( const std::string& tableName, uint32_t dbModel );
    static bool checkDbModel( MediaLibraryPtr ml );
    static std::shared_ptr<Conductor> create( MediaLibraryPtr ml, std::string name );
    static std::shared_ptr<Conductor> fromName( MediaLibraryPtr ml, const std::string& name );
    static Query<IConductor> listAll( MediaLibraryPtr ml, const QueryParameters* params,
                                      const std::string& pattern = std::string{} );

private:
    MediaLibraryPtr m_ml;
    int64_t m_id;
    const std::string m_name;
    uint32_t m_nbTracks;
    uint32_t m_nbPresentTracks;

    friend Conductor::Table;
};

}
