/*****************************************************************************
 * Media Library - LJT-Classical radio mode: play events and stations
 *****************************************************************************
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#pragma once

#include <vector>

#include "medialibrary/IRadio.h"
#include "medialibrary/Types.h"
#include "database/DatabaseHelpers.h"

namespace medialibrary
{

/// Append-only history of what happened to the pieces a user listened to
class PlayEvent
{
public:
    struct Table
    {
        static const std::string Name;
    };
    enum class Indexes : uint8_t
    {
        Work,
        Media,
        Station,
    };

    static void createTable( sqlite::Connection* dbConn );
    static void createIndexes( sqlite::Connection* dbConn );
    static std::string schema( const std::string& tableName, uint32_t dbModel );
    static std::string index( Indexes index, uint32_t dbModel );
    static std::string indexName( Indexes index, uint32_t dbModel );
    static bool checkDbModel( MediaLibraryPtr ml );

    static bool record( MediaLibraryPtr ml, int64_t mediaId, int64_t workId,
                        int64_t stationId, PlayEventAction action, float fraction,
                        const RadioContext& context = RadioContext{} );
    static std::vector<PlayEventInfo> list( MediaLibraryPtr ml,
                                            const char* column, int64_t id,
                                            uint32_t limit );
};

/// A saved filter ("channel") for the radio mode
class Station
{
public:
    struct Table
    {
        static const std::string Name;
    };

    static void createTable( sqlite::Connection* dbConn );
    static std::string schema( const std::string& tableName, uint32_t dbModel );
    static bool checkDbModel( MediaLibraryPtr ml );
    /// Inserts the built-in "Surprise me" station
    static bool createBuiltin( sqlite::Connection* dbConn );

    static int64_t create( MediaLibraryPtr ml, const std::string& name,
                           const std::string& filter );
    static bool update( MediaLibraryPtr ml, int64_t id, const std::string& name,
                        const std::string& filter );
    static bool remove( MediaLibraryPtr ml, int64_t id );
    static std::vector<StationInfo> list( MediaLibraryPtr ml );
};

}
