/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright (C) 2018-2019 Hugo Beauzée-Luyssen, Videolabs, VideoLAN, VideoLAN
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

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "CoreThumbnailer.h"

#include "compat/ConditionVariable.h"
#include "compat/Mutex.h"
#include "utils/VLCInstance.h"

namespace medialibrary
{

static constexpr auto TIMEOUT = std::chrono::seconds(3);

CoreThumbnailer::CoreThumbnailer()
    : m_parser( VLCInstance::get(), VLC::Parser::Config().setTimeout(TIMEOUT) )
{
}

bool CoreThumbnailer::generate( const IMedia&, const std::string& mrl,
                                uint32_t desiredWidth, uint32_t desiredHeight,
                                float position, const std::string& dest )
{
    compat::ConditionVariable cond;
    auto done = false;
    VLC::Picture thumbnail;
    {
        VLC::Media media(mrl, VLC::Media::FromType::FromLocation);

        VLC::Parser::ThumbnailerRequest req(media);
        req.setSize(desiredWidth, desiredHeight, true)
            .setPictureType(VLC::Picture::Type::Jpg)
            .setSeekPosition(position, VLC::Parser::ThumbnailSeekSpeed::Fast);

        VLC::Parser::ThumbnailerCallbacks thumbCbs(
            [&]( VLC::Parser::TaskIdentifier, const VLC::Picture& picture ) {
                std::unique_lock<compat::Mutex> l{ m_mutex };
                thumbnail = picture;
                done = true;
                cond.notify_all();
            });

        auto task = m_parser.createThumbnailTask( req, thumbCbs );
        auto submitted = m_parser.submit( std::move( task ) );

        std::unique_lock<compat::Mutex> l{ m_mutex };
        cond.wait( l, [&done]() { return done == true; } );
    }
    if ( thumbnail.isValid() == false )
        return false;

    return thumbnail.save( dest );
}

void CoreThumbnailer::stop()
{
    m_parser.cancelAll();
}

}
