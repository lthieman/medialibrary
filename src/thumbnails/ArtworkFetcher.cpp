/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright (C) 2026 Videolabs, VideoLAN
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

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "ArtworkFetcher.h"

#include "Media.h"
#include "Subscription.h"
#include "Thumbnail.h"
#include "MediaLibrary.h"
#include "medialibrary/ICacher.h"
#include "logging/Logger.h"
#include "utils/Url.h"

namespace medialibrary
{

ArtworkFetcher::ArtworkFetcher( MediaLibraryPtr ml, std::shared_ptr<ICacher> cacher )
    : m_ml( ml )
    , m_run( false )
    , m_cacher( std::move( cacher ) )
{
}

ArtworkFetcher::~ArtworkFetcher()
{
    stop();
}

bool ArtworkFetcher::requestMediaThumbnail( std::shared_ptr<Media> media,
                                            ThumbnailSizeType sizeType )
{
    return queueTask( Task{ std::move( media ), 0, sizeType } );
}

bool ArtworkFetcher::requestSubscriptionArtwork( int64_t subscriptionId )
{
    return queueTask( Task{ nullptr, subscriptionId, ThumbnailSizeType::Thumbnail } );
}

bool ArtworkFetcher::queueTask( Task task )
{
    if ( m_cacher == nullptr )
    {
        LOG_WARN( "Can't fetch a remote artwork without a cacher" );
        return false;
    }

    std::unique_lock<compat::Mutex> lock( m_mutex );

    auto& queued = task.isMediaTask() ? m_queuedMedia : m_queuedSubscriptions;
    auto id = task.isMediaTask() ? task.media->id() : task.subscriptionId;
    /* Already queued, the pending task will invoke the completion callback */
    if ( queued.insert( id ).second == false )
        return true;
    m_tasks.push( std::move( task ) );
    if ( m_thread.get_id() == compat::Thread::id{} )
    {
        m_run = true;
        m_thread = compat::Thread( &ArtworkFetcher::run, this );
    }
    else
        m_cond.notify_all();
    return true;
}

void ArtworkFetcher::run()
{
    LOG_INFO( "Starting artwork fetcher thread" );
    while ( m_run == true )
    {
        ML_UNHANDLED_EXCEPTION_INIT
        {
            Task t;
            {
                std::unique_lock<compat::Mutex> lock( m_mutex );
                m_cond.wait( lock, [this]() {
                    return m_tasks.empty() == false || m_run == false;
                });
                if ( m_run == false )
                    break;
                t = std::move( m_tasks.front() );
                m_tasks.pop();
                if ( t.isMediaTask() == true )
                    m_queuedMedia.erase( t.media->id() );
                else
                    m_queuedSubscriptions.erase( t.subscriptionId );
            }
            auto cb = m_ml->getCb();
            if ( t.isMediaTask() == true )
            {
                /* A stale media can trigger a redundant download whose failure deletes the
                 * shared artwork. */
                auto media = Media::fetch( m_ml, t.media->id() );
                auto res = media != nullptr && fetchMediaThumbnail( *media, t.sizeType );
                if ( cb != nullptr )
                    cb->onMediaThumbnailReady( media != nullptr ? media : t.media,
                                               t.sizeType, res );
            }
            else
            {
                auto res = fetchSubscriptionArtwork( t.subscriptionId );
                if ( cb != nullptr )
                    cb->onSubscriptionArtworkReady( t.subscriptionId, res );
            }
        }
        ML_UNHANDLED_EXCEPTION_BODY( "ArtworkFetcher" )
    }
    LOG_INFO( "Exiting artwork fetcher thread" );
}

void ArtworkFetcher::stop()
{
    bool running = true;
    if ( m_run.compare_exchange_strong( running, false ) )
    {
        m_cacher->interrupt();
        {
            std::unique_lock<compat::Mutex> lock( m_mutex );
            while ( m_tasks.empty() == false )
                m_tasks.pop();
            m_queuedMedia.clear();
            m_queuedSubscriptions.clear();
        }
        m_cond.notify_all();
        m_thread.join();
    }
}

bool ArtworkFetcher::fetchMediaThumbnail( const Media& media, ThumbnailSizeType sizeType )
{
    auto thumbnail = media.thumbnail( sizeType );
    if ( thumbnail == nullptr )
        return false;
    /* It might have been downloaded by a previous task in the meantime */
    if ( thumbnail->isOwned() == true )
        return true;
    if ( thumbnail->isRemote() == false )
        return false;
    return thumbnail->fetch( *m_cacher );
}

bool ArtworkFetcher::fetchSubscriptionArtwork( int64_t subscriptionId )
{
    auto subscription = Subscription::fetch( m_ml, subscriptionId );
    if ( subscription == nullptr )
        return false;
    return subscription->fetchArtwork( *m_cacher );
}

}
