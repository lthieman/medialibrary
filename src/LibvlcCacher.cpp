/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright © 2022 Hugo Beauzée-Luyssen, Videolabs, VideoLAN
 *
 * Authors: Hugo Beauzée-Luyssen <hugo@beauzee.fr>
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

#include "LibvlcCacher.h"

#include "utils/VLCInstance.h"
#include "utils/Defer.h"
#include "utils/File.h"
#include "logging/Logger.h"
#include "medialibrary/filesystem/Errors.h"

#include <vlcpp/vlc.hpp>

#include <chrono>

namespace medialibrary
{

static constexpr auto STALL_TIMEOUT = std::chrono::seconds( 30 );

static uint64_t cachedSize( const std::string& path )
{
    try
    {
        return utils::fs::fileSize( path );
    }
    catch ( const fs::errors::Exception& )
    {
        return 0;
    }
}

LibvlcCacher::LibvlcCacher()
    : m_currentMp( nullptr )
    , m_interrupted( false )
{
}

CacheStatus LibvlcCacher::cache( const std::string& inputMrl,
                                 const std::string& outputPath )
{
    LOG_INFO( "Caching ", inputMrl, " to ", outputPath );

    VLC::Media m{ inputMrl, VLC::Media::FromLocation };
    m.addOption( ":demux=dump" );
    m.addOption( ":demuxdump-file=" + outputPath );

    std::unique_lock<compat::Mutex> lock{ m_mutex };
    auto done = false;
    auto failed = false;
    m_interrupted = false;

    VLC::MediaPlayer::Callbacks cbs;
    cbs.onStateChanged( [this, &done, &failed]( VLC::MediaPlayer::LibvlcState state ) {
        if ( state != VLC::MediaPlayer::LibvlcState::Stopped &&
             state != VLC::MediaPlayer::LibvlcState::Error )
            return;
        std::unique_lock<compat::Mutex> lock{ m_mutex };
        done = true;
        if ( state == VLC::MediaPlayer::LibvlcState::Error )
            failed = true;
        m_cond.notify_one();
    } );

    VLC::MediaPlayer mp{ VLCInstance::get(), m, cbs };
    m_currentMp = &mp;

    auto d = utils::make_defer([this]() {
        /* /!\ The lock is already held /!\ */
        stop();
        m_currentMp = nullptr;
    });

    mp.play();

    auto isDone = [&done]() { return done; };
    auto lastSize = uint64_t{ 0 };
    auto stalled = false;
    while ( m_cond.wait_for( lock, STALL_TIMEOUT, isDone ) == false )
    {
        if ( stalled == true || m_interrupted == true )
            continue;
        auto size = cachedSize( outputPath );
        if ( size > lastSize )
        {
            lastSize = size;
            continue;
        }
        LOG_WARN( "Caching of ", inputMrl, " didn't progress for ",
                  STALL_TIMEOUT.count(), "s, aborting" );
        stalled = true;
        stop();
    }

    if ( m_interrupted == true )
        return CacheStatus::Cancelled;
    if ( stalled == true )
        return CacheStatus::Timeout;
    return failed == true ? CacheStatus::Failed : CacheStatus::Success;
}

void LibvlcCacher::interrupt()
{
    std::lock_guard<compat::Mutex> lock{ m_mutex };
    m_interrupted = true;
    stop();
}

void LibvlcCacher::stop()
{
    if ( m_currentMp != nullptr )
        m_currentMp->stopAsync();
}

}
