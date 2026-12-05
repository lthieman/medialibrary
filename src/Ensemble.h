#pragma once

#include "medialibrary/IEnsemble.h"
#include "medialibrary/Types.h"
#include "database/DatabaseHelpers.h"

namespace medialibrary
{

class Ensemble : public IEnsemble, public DatabaseHelpers<Ensemble>
{
public:
    struct Table
    {
        static const std::string Name;
        static const std::string PrimaryKeyColumn;
        static int64_t Ensemble::*const PrimaryKey;
    };

    enum class Triggers : uint8_t
    {
        UpdateOnMediaEnsembleIdChange,
        UpdateIsPresent,
        UpdateOnTrackDelete,
        DeleteEmpty,
    };

    Ensemble( MediaLibraryPtr ml, sqlite::Row& row );
    Ensemble( MediaLibraryPtr ml, std::string name );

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
    static std::shared_ptr<Ensemble> create( MediaLibraryPtr ml, std::string name );
    static std::shared_ptr<Ensemble> fromName( MediaLibraryPtr ml, const std::string& name );
    static Query<IEnsemble> listAll( MediaLibraryPtr ml, const QueryParameters* params,
                                      const std::string& pattern = std::string{} );

private:
    MediaLibraryPtr m_ml;
    int64_t m_id;
    const std::string m_name;
    uint32_t m_nbTracks;
    uint32_t m_nbPresentTracks;

    friend Ensemble::Table;
};

}
