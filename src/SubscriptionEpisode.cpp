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

#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "SubscriptionEpisode.h"
#include "database/SqliteTools.h"
#include "database/SqliteQuery.h"
#include "Media.h"
#include "Subscription.h"

namespace medialibrary
{

const std::string SubscriptionEpisode::Table::Name = "SubscriptionEpisode";
const std::string SubscriptionEpisode::Table::PrimaryKeyColumn = "id_episode";
int64_t SubscriptionEpisode::* const SubscriptionEpisode::Table::PrimaryKey =
        &SubscriptionEpisode::m_id;

SubscriptionEpisode::SubscriptionEpisode( MediaLibraryPtr, sqlite::Row& row )
    : m_id( row.extract<decltype(m_id)>() )
    , m_mediaId( row.extract<decltype(m_mediaId)>() )
    , m_subscriptionId( row.extract<decltype(m_subscriptionId)>() )
    , m_seasonNumber( row.extract<decltype(m_seasonNumber)>() )
    , m_episodeNumber( row.extract<decltype(m_episodeNumber)>() )
    , m_author( row.extract<decltype(m_author)>() )
    , m_showNotes( row.extract<decltype(m_showNotes)>() )
{
    assert( row.hasRemainingColumns() == false );
}

SubscriptionEpisode::SubscriptionEpisode( MediaLibraryPtr, int64_t mediaId,
                                          int64_t subscriptionId,
                                          uint32_t seasonNumber,
                                          uint32_t episodeNumber,
                                          std::string author,
                                          std::string showNotes )
    : m_id( 0 )
    , m_mediaId( mediaId )
    , m_subscriptionId( subscriptionId )
    , m_seasonNumber( seasonNumber )
    , m_episodeNumber( episodeNumber )
    , m_author( std::move( author ) )
    , m_showNotes( std::move( showNotes ) )
{
}

int64_t SubscriptionEpisode::id() const
{
    return m_id;
}

uint32_t SubscriptionEpisode::seasonNumber() const
{
    return m_seasonNumber;
}

uint32_t SubscriptionEpisode::episodeNumber() const
{
    return m_episodeNumber;
}

const std::string& SubscriptionEpisode::author() const
{
    return m_author;
}

const std::string& SubscriptionEpisode::showNotes() const
{
    return m_showNotes;
}

void SubscriptionEpisode::createTable( sqlite::Connection* dbConnection )
{
    sqlite::Tools::executeRequest( dbConnection,
                                   schema( Table::Name, Settings::DbModelVersion ) );
}

void SubscriptionEpisode::createIndexes( sqlite::Connection* dbConnection )
{
    sqlite::Tools::executeRequest( dbConnection,
                                   index( Indexes::MediaId, Settings::DbModelVersion ) );
}

std::string SubscriptionEpisode::schema( const std::string& tableName, uint32_t dbModel )
{
    UNUSED_IN_RELEASE( tableName );
    UNUSED_IN_RELEASE( dbModel );

    assert( tableName == Table::Name );
    assert( dbModel >= 40 );
    return "CREATE TABLE " + Table::Name +
    "("
        "id_episode INTEGER PRIMARY KEY AUTOINCREMENT,"
        "media_id UNSIGNED INTEGER NOT NULL,"
        "subscription_id UNSIGNED INTEGER NOT NULL,"
        "season_number UNSIGNED INTEGER,"
        "episode_number UNSIGNED INTEGER,"
        "author TEXT,"
        "show_notes TEXT,"
        "FOREIGN KEY(media_id) REFERENCES " + Media::Table::Name
            + "(id_media) ON DELETE CASCADE,"
        "FOREIGN KEY(subscription_id) REFERENCES " + Subscription::Table::Name
            + "(id_subscription) ON DELETE CASCADE"
    ")";
}

std::string SubscriptionEpisode::index( Indexes index, uint32_t dbModel )
{
    switch ( index )
    {
        case Indexes::MediaId:
            return "CREATE UNIQUE INDEX " + indexName( index, dbModel ) +
                   " ON " + Table::Name + "(media_id, subscription_id)";
    }
    return "<invalid request>";
}

std::string SubscriptionEpisode::indexName( Indexes index, uint32_t dbModel )
{
    UNUSED_IN_RELEASE( dbModel );

    switch ( index )
    {
        case Indexes::MediaId:
            assert( dbModel >= 40 );
            return "subscription_episode_media_idx";
    }
    return "<invalid request>";
}

bool SubscriptionEpisode::checkDbModel( MediaLibraryPtr ml )
{
    OPEN_READ_CONTEXT( ctx, ml->getConn() );

    return sqlite::Tools::checkTableSchema(
                                       schema( Table::Name, Settings::DbModelVersion ),
                                       Table::Name ) &&
           sqlite::Tools::checkIndexStatement(
                index( Indexes::MediaId, Settings::DbModelVersion ),
                indexName( Indexes::MediaId, Settings::DbModelVersion ) );
}

std::shared_ptr<SubscriptionEpisode>
SubscriptionEpisode::create( MediaLibraryPtr ml, int64_t mediaId,
                             int64_t subscriptionId, uint32_t seasonNumber,
                             uint32_t episodeNumber, std::string author,
                             std::string showNotes )
{
    auto episode = std::make_shared<SubscriptionEpisode>( ml, mediaId, subscriptionId,
                                                          seasonNumber, episodeNumber,
                                                          std::move( author ),
                                                          std::move( showNotes ) );
    static const std::string req = "INSERT INTO " + Table::Name
            + "(media_id, subscription_id, season_number, episode_number, author,"
              " show_notes) VALUES(?, ?, ?, ?, ?, ?)";
    if ( insert( ml, episode, req, mediaId, subscriptionId, seasonNumber,
                 episodeNumber, episode->author(), episode->showNotes() ) == false )
        return nullptr;
    return episode;
}

SubscriptionEpisodePtr SubscriptionEpisode::fromMedia( MediaLibraryPtr ml, int64_t mediaId )
{
    static const std::string req = "SELECT * FROM " + Table::Name + " WHERE media_id = ?";
    return fetch( ml, req, mediaId );
}

bool SubscriptionEpisode::deleteByMediaId( MediaLibraryPtr ml, int64_t mediaId )
{
    const std::string req = "DELETE FROM " + Table::Name + " WHERE media_id = ?";
    return sqlite::Tools::executeDelete( ml->getConn(), req, mediaId );
}

}
