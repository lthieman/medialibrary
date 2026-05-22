/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright (C) 2015-2019 Hugo Beauzée-Luyssen, Videolabs, VideoLAN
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

#ifndef HAVE_LIBVLC
# error This file requires libvlc
#endif

#include "VLCMetadataService.h"
#include "utils/VLCInstance.h"
#include "metadata_services/vlc/Common.hpp"
#include "utils/Filename.h"
#include "logging/Logger.h"
#include "utils/Url.h"
#include "utils/XxHasher.h"

#include "medialibrary/parser/Parser.h"

namespace medialibrary
{
namespace parser
{

bool VLCMetadataService::initialize( IMediaLibrary* )
{
    return true;
}

Status VLCMetadataService::run( IItem& item )
{
    auto mrl = item.mrl();

    // Having a valid media means we're re-executing this parser after the thumbnailer,
    // which isn't expected, as we always mark this task as completed.
    auto instance = VLCInstance::get();
    VLC::Media vlcMedia{ mrl, VLC::Media::FromType::FromLocation };
    vlcMedia.addOption( ":no-lua" );

    VLC::Media::ParsedStatus status;
    bool done = false;

    {
        /*
         * Store a copy of the event manager. When the instance falls out of
         * scope, all events registered through it will be unregistered
         * automatically
         */
        auto em = vlcMedia.eventManager();
        em.onParsedChanged( [this, &status, &done](VLC::Media::ParsedStatus s ) {
            std::lock_guard<compat::Mutex> lock( m_mutex );
            status = s;
            done = true;
            m_cond.notify_all();
        });
        em.onAttachedThumbnailsFound( [&item]( const std::vector<VLC::Picture>& pics ) {
            if ( pics.empty() == false )
            {
                item.addEmbeddedThumbnail(
                            std::make_shared<VLCEmbeddedThumbnail4_0>( pics[0] ) );
            }
        });

        {
            // We need m_currentMedia to be updated from a locked context
            // but we also need parseWithOption to be called with the lock
            // unlocked, to avoid a potential lock inversion with VLC's internal
            // mutexes.
            std::unique_lock<compat::Mutex> lock( m_mutex );
            m_currentMedia = vlcMedia;
            m_currentInstance = std::move( instance );
        }

        if ( vlcMedia.parseRequest( m_currentInstance,
                                    VLC::Media::ParseFlags::Local |
                                    VLC::Media::ParseFlags::Network, 5000 ) == false )
        {
            std::unique_lock<compat::Mutex> lock( m_mutex );
            m_currentInstance = VLC::Instance{};
            m_currentMedia = VLC::Media{};
            return Status::Fatal;
        }
        std::unique_lock<compat::Mutex> lock( m_mutex );
        m_cond.wait( lock, [&done]() {
            return done == true;
        });
        m_currentInstance = VLC::Instance{};
        m_currentMedia = VLC::Media{};
    }
    if ( status == VLC::Media::ParsedStatus::Failed || status == VLC::Media::ParsedStatus::Timeout )
        return Status::Fatal;
    if ( ( item.fileType() == IFile::Type::Playlist ||
           item.fileType() == IFile::Type::Subscription ) &&
         vlcMedia.subitems()->count() == 0 )
    {
        LOG_DEBUG( "Discarding ",
                   ( item.fileType() == IFile::Type::Playlist ? "playlist file"
                                                              : "subscription" ),
                   " with no subitem: ", mrl );
        return Status::Fatal;
    }
    mediaToItem( vlcMedia, item );
    return Status::Success;
}

const char* VLCMetadataService::name() const
{
    return "VLC";
}

void VLCMetadataService::onFlushing()
{
}

void VLCMetadataService::onRestarted()
{
}

Step VLCMetadataService::targetedStep() const
{
    return Step::MetadataExtraction;
}

void VLCMetadataService::stop()
{
    std::lock_guard<compat::Mutex> lock{ m_mutex };
    if ( m_currentMedia.isValid() )
        m_currentMedia.parseStop( m_currentInstance );
}

void VLCMetadataService::mediaToItem( VLC::Media& media, IItem& item )
{
    item.setMeta( IItem::Metadata::Title,
                  media.meta( libvlc_meta_Title ) );
    item.setMeta( IItem::Metadata::ArtworkUrl,
                  media.meta( libvlc_meta_ArtworkURL ) );
    item.setMeta( IItem::Metadata::ShowName,
                  media.meta( libvlc_meta_ShowName ) );
    item.setMeta( IItem::Metadata::Episode,
                  media.meta( libvlc_meta_Episode ) );
    item.setMeta( IItem::Metadata::Album,
                  media.meta( libvlc_meta_Album ) );
    item.setMeta( IItem::Metadata::Genre,
                  media.meta( libvlc_meta_Genre ) );
    item.setMeta( IItem::Metadata::Date,
                  media.meta( libvlc_meta_Date ) );
    item.setMeta( IItem::Metadata::AlbumArtist,
                  media.meta( libvlc_meta_AlbumArtist ) );
    item.setMeta( IItem::Metadata::Artist,
                  media.meta( libvlc_meta_Artist ) );
    item.setMeta( IItem::Metadata::TrackNumber,
                  media.meta( libvlc_meta_TrackNumber ) );
    item.setMeta( IItem::Metadata::DiscNumber,
                  media.meta( libvlc_meta_DiscNumber ) );
    item.setMeta( IItem::Metadata::DiscTotal,
                  media.meta( libvlc_meta_DiscTotal ) );
    item.setMeta( IItem::Metadata::Description,
                  media.meta( libvlc_meta_Description ) );
    item.setMeta( IItem::Metadata::Rating,
                  media.meta( libvlc_meta_Rating ) );
    item.setDuration( media.duration() );

    std::vector<VLC::MediaTrack> tracks;
    auto trackList = media.tracks( VLC::MediaTrack::Type::Audio );
    std::move( begin( trackList ), end( trackList ), std::back_inserter( tracks ) );
    trackList = media.tracks( VLC::MediaTrack::Type::Video );
    std::move( begin( trackList ), end( trackList ), std::back_inserter( tracks ) );
    trackList = media.tracks( VLC::MediaTrack::Type::Subtitle );
    std::move( begin( trackList ), end( trackList ), std::back_inserter( tracks ) );
    for ( const auto& track : tracks )
    {
        IItem::Track t;

        if ( track.type() == VLC::MediaTrack::Type::Audio )
        {
            t.type = IItem::Track::Type::Audio;
            t.u.a.nbChannels = track.channels();
            t.u.a.rate = track.rate();
        }
        else if ( track.type() == VLC::MediaTrack::Type::Video )
        {
            t.type = IItem::Track::Type::Video;
            t.u.v.fpsNum = track.fpsNum();
            t.u.v.fpsDen = track.fpsDen();
            t.u.v.width = track.width();
            t.u.v.height = track.height();
            t.u.v.sarNum = track.sarNum();
            t.u.v.sarDen = track.sarDen();
        }
        else if ( track.type() == VLC::MediaTrack::Type::Subtitle )
        {
            t.type = IItem::Track::Type::Subtitle;
            t.language = track.language();
            t.description = track.description();
            const auto& enc = track.encoding();
            strncpy( t.u.s.encoding, enc.c_str(), sizeof(t.u.s.encoding) - 1 );
        }
        else
            continue;
        auto codec = track.codec();
        std::string fcc( reinterpret_cast<const char*>( &codec ), 4 );
        t.codec = std::move( fcc );

        t.bitrate = track.bitrate();
        t.language = track.language();
        t.description = track.description();

        item.addTrack( std::move( t ) );
    }

    auto subItems = media.subitems();
    if ( subItems != nullptr )
    {
        for ( auto i = 0; i < subItems->count(); ++i )
        {
            auto vlcMedia = subItems->itemAtIndex( i );
            assert( vlcMedia != nullptr );
            auto mrl = vlcMedia->mrl();
            mrl = utils::url::encode( utils::url::decode( mrl ) );
            IItem& subItem = item.createLinkedItem( mrl,
                                                    IFile::Type::Main, i );
            mediaToItem( *vlcMedia, subItem );
        }
    }
}

VLCEmbeddedThumbnail4_0::VLCEmbeddedThumbnail4_0( VLC::Picture pic )
    : m_pic( std::move( pic ) )
{
}

bool VLCEmbeddedThumbnail4_0::save( const std::string& path )
{
    return m_pic.save( path );
}

size_t VLCEmbeddedThumbnail4_0::size() const
{
    size_t size;
    m_pic.buffer( &size );
    return size;
}

std::string VLCEmbeddedThumbnail4_0::hash() const
{
    size_t size;
    auto buff = m_pic.buffer( &size );
    return utils::hash::toString( utils::hash::xxFromBuff( buff, size ) );
}

std::string VLCEmbeddedThumbnail4_0::extension() const
{
    switch ( m_pic.type() )
    {
    case VLC::Picture::Type::Argb:
        return "bmp";
    case VLC::Picture::Type::Jpg:
        return "jpg";
    case VLC::Picture::Type::Png:
        return "png";
    }
    assert( !"Invalid thumbnail type" );
    return {};
}

}
}
