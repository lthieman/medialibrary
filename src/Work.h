#pragma once

#include "medialibrary/Types.h"
#include "database/DatabaseHelpers.h"

namespace medialibrary
{

    class Work : public DatabaseHelpers<Work>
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

        int64_t id() const;
        int64_t composerId() const;
        const std::string& title() const;
        uint32_t nbTracks() const;
        uint32_t nbPresentTracks() const;

        static void createTable( sqlite::Connection* dbConn );
        static void createTriggers( sqlite::Connection* dbConn );
    static std::string trigger( Triggers trigger, uint32_t dbModel );
    static std::string triggerName( Triggers trigger, uint32_t dbModel );
    static std::string schema( const std::string& tableName, uint32_t dbModel );
        static bool checkDbModel( MediaLibraryPtr ml );
        static std::shared_ptr<Work> create( MediaLibraryPtr ml, int64_t composerId,
                                             std::string title );
        static std::shared_ptr<Work> fromTitle( MediaLibraryPtr ml, int64_t composerId,
                                                const std::string& title );

    private:
        MediaLibraryPtr m_ml;
        int64_t m_id;
        int64_t m_composerId;
        const std::string m_title;
        uint32_t m_nbTracks;
        uint32_t m_nbPresentTracks;

        friend Work::Table;
    };

}
