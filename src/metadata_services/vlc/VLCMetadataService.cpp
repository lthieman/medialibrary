/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright (C) 2015-2026 Hugo Beauzée-Luyssen, Videolabs, VideoLAN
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

static constexpr auto TIMEOUT = std::chrono::seconds(5);

bool VLCMetadataService::initialize( IMediaLibrary* )
{
    return true;
}

Status VLCMetadataService::run( IItem& item )
{
    {
        std::lock_guard<compat::Mutex> lock{ m_mutex };
        if ( m_parser == nullptr )
            m_parser = std::make_unique<VLC::Parser>( VLCInstance::get(),
                    VLC::Parser::Config().setTimeout( TIMEOUT ) );
    }
    auto mrl = item.mrl();

    // Having a valid media means we're re-executing this parser after the thumbnailer,
    // which isn't expected, as we always mark this task as completed.
    VLC::Media vlcMedia{ mrl, VLC::Media::FromType::FromLocation };
    vlcMedia.addOption( ":no-lua" );

    VLC::Parser::Status status = VLC::Parser::Status::Failed;
    bool done = false;

    VLC::Parser::Request req( vlcMedia );

    VLC::Parser::Callbacks callbacks(
        [&]( VLC::Parser::TaskIdentifier, VLC::Parser::Status s ) {
            std::lock_guard<compat::Mutex> lock( m_mutex );
            status = s;
            done = true;
            m_cond.notify_all();
        });

    callbacks.onAttachmentsAdded(
        [&]( VLC::Parser::TaskIdentifier, const VLC::Picture::List& pics ) {
            if ( pics.count() != 0 )
            {
                item.addEmbeddedThumbnail(
                    std::make_shared<VLCEmbeddedThumbnail4_0>( pics.at( 0 ) ) );
            }
        });

    auto task = m_parser->createParseTask( req, callbacks );
    auto submitted = m_parser->submit( std::move( task ) );

    std::unique_lock<compat::Mutex> lock( m_mutex );
    m_cond.wait( lock, [&done]() { return done == true; } );

    if ( status == VLC::Parser::Status::Failed || status == VLC::Parser::Status::Timeout )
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
    std::unique_lock<compat::Mutex> lock{ m_mutex };
    if ( m_parser == nullptr )
        return;
    auto parser = *m_parser;
    lock.unlock();

    parser.cancelAll();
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
    item.setMeta( IItem::Metadata::Compilation,
                  media.meta( libvlc_meta_Compilation ) );
    item.setMeta( IItem::Metadata::Url,
                  media.meta( libvlc_meta_URL ) );
    item.setMeta( IItem::Metadata::Copyright,
                  media.meta( libvlc_meta_Copyright ) );
    item.setMeta( IItem::Metadata::Language,
                  media.meta( libvlc_meta_Language ) );
    item.setMeta( IItem::Metadata::Season,
                  media.meta( libvlc_meta_Season ) );
    auto showNotes = VLC::wrapCStr(
                libvlc_media_get_meta_extra( media, "content:encoded" ) );
    if ( showNotes != nullptr )
        item.setMeta( IItem::Metadata::ShowNotes, showNotes.get() );
    item.setDuration( std::chrono::duration_cast<std::chrono::milliseconds>(media.duration()).count() );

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
            auto mrl = vlcMedia.mrl();
            mrl = utils::url::encode( utils::url::decode( mrl ) );
            IItem& subItem = item.createLinkedItem( mrl,
                                                    IFile::Type::Main, i );
            mediaToItem( vlcMedia, subItem );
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
    case VLC::Picture::Type::Rgba:
        return "rgba";
    case VLC::Picture::Type::WebP:
        return "webp";
    }
    assert( !"Invalid thumbnail type" );
    return {};
}

}
}
