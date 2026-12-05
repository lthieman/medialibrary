#pragma once

#include "medialibrary/IWork.h"
#include "database/DatabaseHelpers.h"

namespace medialibrary
{

    class Work : public IWork, public DatabaseHelpers<Work>
    {
    public:
        struct Table
        {
            static const std::string Name;
            static const std::string PrimaryKeyColumn;
            static int64_t Work::*const PrimaryKey;
        };

        enum class Triggers : uint8_t
    {
        UpdateOnMediaWorkIdChange,
        UpdateIsPresent,
        UpdateOnTrackDelete,
        DeleteEmpty,
    };

    Work( MediaLibraryPtr ml, sqlite::Row& row );
        Work( MediaLibraryPtr ml, int64_t composerId, std::string title );

        virtual int64_t id() const override;
        virtual int64_t composerId() const override;
        virtual const std::string& title() const override;
        virtual std::string catalogueNumber() const override;
        virtual uint32_t category() const override;
        virtual uint32_t nbTracks() const override;
        virtual uint32_t nbPresentTracks() const override;
        virtual Query<IMedia> tracks( const QueryParameters* params ) const override;

        static void createTable( sqlite::Connection* dbConn );
        static void createTriggers( sqlite::Connection* dbConn );
    static std::string trigger( Triggers trigger, uint32_t dbModel );
    static std::string triggerName( Triggers trigger, uint32_t dbModel );
    static std::string schema( const std::string& tableName, uint32_t dbModel );
        static bool checkDbModel( MediaLibraryPtr ml );
        /// Recompute the catalogue columns of a work from its title (migration)
        /// Recompute the category of a work from its title (migration)
        static bool updateCategory( MediaLibraryPtr ml, int64_t workId,
                                    const std::string& title );
        static bool updateCatalogue( MediaLibraryPtr ml, int64_t workId,
                                     const std::string& title );
        static std::shared_ptr<Work> create( MediaLibraryPtr ml, int64_t composerId,
                                             std::string title );
        static std::shared_ptr<Work> fromTitle( MediaLibraryPtr ml, int64_t composerId,
                                                const std::string& title );
        static Query<IWork> listForComposer( MediaLibraryPtr ml, int64_t composerId,
                                             const QueryParameters* params );

    private:
        MediaLibraryPtr m_ml;
        int64_t m_id;
        int64_t m_composerId;
        const std::string m_title;
        uint32_t m_nbTracks;
        uint32_t m_nbPresentTracks;
        std::string m_cataloguePrefix;
        uint32_t m_catalogueMajor;
        uint32_t m_catalogueMinor;
        uint32_t m_category;

        friend Work::Table;
    };

}
