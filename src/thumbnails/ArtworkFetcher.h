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

#pragma once

#include "compat/ConditionVariable.h"
#include "compat/Thread.h"
#include "medialibrary/Types.h"
#include "medialibrary/IMediaLibrary.h"
#include "Types.h"

#include <queue>
#include <atomic>
#include <set>

namespace medialibrary
{

class ICacher;
class Media;

class ArtworkFetcher
{
public:
    ArtworkFetcher( MediaLibraryPtr ml, std::shared_ptr<ICacher> cacher );
    ~ArtworkFetcher();
    /**
     * @brief requestMediaThumbnail Queues the download of a media thumbnail
     * @return true if the download was queued, false if we have no cacher to
     *         download it with, in which case no completion callback will be
     *         invoked.
     */
    bool requestMediaThumbnail( std::shared_ptr<Media> media, ThumbnailSizeType sizeType );
    /**
     * @brief requestSubscriptionArtwork Queues the download of a subscription artwork
     * @return true if the download was queued, false if we have no cacher to
     *         download it with, in which case no completion callback will be
     *         invoked.
     */
    bool requestSubscriptionArtwork( int64_t subscriptionId );

private:
    struct Task
    {
        /* Either media is set, or this is a subscription artwork task */
        std::shared_ptr<Media> media;
        int64_t subscriptionId;
        ThumbnailSizeType sizeType;

        bool isMediaTask() const { return media != nullptr; }
    };

private:
    void run();
    void stop();
    bool queueTask( Task task );
    bool fetchMediaThumbnail( const Media& media, ThumbnailSizeType sizeType );
    bool fetchSubscriptionArtwork( int64_t subscriptionId );

private:
    MediaLibraryPtr m_ml;
    compat::Mutex m_mutex;
    compat::ConditionVariable m_cond;
    std::queue<Task> m_tasks;
    std::set<int64_t> m_queuedMedia;
    std::set<int64_t> m_queuedSubscriptions;
    std::atomic_bool m_run;
    std::shared_ptr<ICacher> m_cacher;
    compat::Thread m_thread;
};

}
