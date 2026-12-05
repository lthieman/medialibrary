#pragma once

#include "medialibrary/IComposer.h"
#include "database/DatabaseHelpers.h"

namespace medialibrary
{

class Composer : public IComposer, public DatabaseHelpers<Composer>
{
public:
    struct Table
    {
        static const std::string Name;
        static const std::string PrimaryKeyColumn;
        static int64_t Composer::*const PrimaryKey;
    };

    enum class Triggers : uint8_t
    {
        UpdateOnMediaComposerIdChange,
        UpdateIsPresent,
        UpdateOnTrackDelete,
        DeleteEmpty,
    };

    Composer( MediaLibraryPtr ml, sqlite::Row& row );
    Composer( MediaLibraryPtr ml, std::string name );

    virtual int64_t id() const override;
    virtual const std::string& name() const override;
    virtual std::string displayName() const override;
    virtual uint32_t nbTracks() const override;
    virtual uint32_t nbPresentTracks() const override;
    virtual Query<IWork> works( const QueryParameters* params ) const override;
    virtual Query<IMedia> tracks( const QueryParameters* params ) const override;
    virtual Query<IMedia> tracksWithoutWork( const QueryParameters* params ) const override;

    static void createTable( sqlite::Connection* dbConn );
    static void createTriggers( sqlite::Connection* dbConn );
    static std::string trigger( Triggers trigger, uint32_t dbModel );
    static std::string triggerName( Triggers trigger, uint32_t dbModel );
    static std::string schema( const std::string& tableName, uint32_t dbModel );
    static bool checkDbModel( MediaLibraryPtr ml );
    static std::shared_ptr<Composer> create( MediaLibraryPtr ml, std::string name,
                                             const std::string& mbid = {} );
    static bool updateSortName( MediaLibraryPtr ml, int64_t id, const std::string& name );
    static std::shared_ptr<Composer> fromMbid( MediaLibraryPtr ml, const std::string& mbid );
    const std::string& mbid() const;
    bool setMbid( const std::string& mbid );
    static std::shared_ptr<Composer> fromName( MediaLibraryPtr ml, const std::string& name );
    static Query<IComposer> listAll( MediaLibraryPtr ml, const QueryParameters* params,
                                      const std::string& pattern = std::string{} );

private:
    MediaLibraryPtr m_ml;
    int64_t m_id;
    const std::string m_name;
    uint32_t m_nbTracks;
    uint32_t m_nbPresentTracks;
    std::string m_mbid;

    friend Composer::Table;
};

}
