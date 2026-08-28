/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright (C) 2026 VideoLabs, VideoLAN
 *
 * Authors: Felix Paul Kühne <fkuehne@videolabs.io>
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston MA 02110-1301, USA.
 *****************************************************************************/

#pragma once

#include <string>

#include "medialibrary/ISubscriptionEpisode.h"
#include "database/DatabaseHelpers.h"

namespace medialibrary
{

class SubscriptionEpisode : public ISubscriptionEpisode,
                            public DatabaseHelpers<SubscriptionEpisode>
{
public:
    struct Table
    {
        static const std::string Name;
        static const std::string PrimaryKeyColumn;
        static int64_t SubscriptionEpisode::*const PrimaryKey;
    };
    enum class Indexes : uint8_t
    {
        MediaId,
    };

    SubscriptionEpisode( MediaLibraryPtr ml, sqlite::Row& row );
    SubscriptionEpisode( MediaLibraryPtr ml, int64_t mediaId, int64_t subscriptionId,
                         uint32_t seasonNumber, uint32_t episodeNumber,
                         std::string author, std::string showNotes );

    virtual int64_t id() const override;
    virtual uint32_t seasonNumber() const override;
    virtual uint32_t episodeNumber() const override;
    virtual const std::string& author() const override;
    virtual const std::string& showNotes() const override;

    static void createTable( sqlite::Connection* dbConnection );
    static void createIndexes( sqlite::Connection* dbConnection );
    static std::string schema( const std::string& tableName, uint32_t dbModel );
    static std::string index( Indexes index, uint32_t dbModel );
    static std::string indexName( Indexes index, uint32_t dbModel );
    static bool checkDbModel( MediaLibraryPtr ml );
    static std::shared_ptr<SubscriptionEpisode> create( MediaLibraryPtr ml,
                                                        int64_t mediaId,
                                                        int64_t subscriptionId,
                                                        uint32_t seasonNumber,
                                                        uint32_t episodeNumber,
                                                        std::string author,
                                                        std::string showNotes );
    static SubscriptionEpisodePtr fromMedia( MediaLibraryPtr ml, int64_t mediaId );
    static bool deleteByMediaId( MediaLibraryPtr ml, int64_t mediaId );

private:
    int64_t m_id;
    const int64_t m_mediaId;
    const int64_t m_subscriptionId;
    const uint32_t m_seasonNumber;
    const uint32_t m_episodeNumber;
    std::string m_author;
    std::string m_showNotes;

    friend struct SubscriptionEpisode::Table;
};

}
