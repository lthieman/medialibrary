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
    : m_interrupted( false )
{
}

CacheStatus LibvlcCacher::cache( const std::string& inputMrl,
                                 const std::string& outputPath )
{
    LOG_INFO( "Caching ", inputMrl, " to ", outputPath );

    {
        std::lock_guard<compat::Mutex> lock{ m_mutex };
        m_interrupted = false;
    }

    VLC::Media m{ inputMrl, VLC::Media::FromLocation };
    m.addOption( ":demux=dump" );
    m.addOption( ":demuxdump-file=" + outputPath );

    auto done = false;
    auto failed = false;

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
    // Declare cleanup before the lock so callbacks can run during stop/destruction.
    auto d = utils::make_defer([&mp]() {
        mp.stopAsync();
    });

    auto started = mp.play();
    std::unique_lock<compat::Mutex> lock{ m_mutex };
    if ( started == false )
        return m_interrupted == true ? CacheStatus::Cancelled : CacheStatus::Failed;

    auto isDone = [this, &done]() { return done || m_interrupted; };
    auto lastSize = uint64_t{ 0 };
    auto stalled = false;
    while ( m_cond.wait_for( lock, STALL_TIMEOUT, isDone ) == false )
    {
        auto size = cachedSize( outputPath );
        if ( size > lastSize )
        {
            lastSize = size;
            continue;
        }
        LOG_WARN( "Caching of ", inputMrl, " didn't progress for ",
                  STALL_TIMEOUT.count(), "s, aborting" );
        stalled = true;
        break;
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
    m_cond.notify_one();
}

}
