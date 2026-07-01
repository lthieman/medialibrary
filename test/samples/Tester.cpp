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

#include "Tester.h"

#include "common/util.h"
#include "parser/Parser.h"
#include "Thumbnail.h"
#include "File.h"
#include "utils/Filename.h"
#include "utils/Url.h"
#include "utils/Directory.h"
#include "factory/DeviceListerFactory.h"
#include "medialibrary/filesystem/IFile.h"
#include "medialibrary/filesystem/IDirectory.h"
#include "medialibrary/IShow.h"
#include "medialibrary/IShowEpisode.h"
#include "medialibrary/IMediaGroup.h"
#include "medialibrary/ISubscription.h"
#include "utils/Directory.h"
#include "filesystem/libvlc/FileSystemFactory.h"

#include <algorithm>

const std::string Tests::Directory = SRC_DIR "/test/samples/";

MockCallback::MockCallback()
    : m_thumbnailDone( false )
    , m_thumbnailSuccess( false )
    , m_parserDone( false )
    , m_discoveryCompleted( false )
    , m_removalCompleted( false )
    , m_nbRootsRemovalExpected( 0 )
{
}

void MockCallback::waitForParsingComplete()
{
    std::unique_lock<compat::Mutex> lock{ m_parsingMutex };
    // Wait for a while, generating snapshots can be heavy...
    m_parsingCompleteVar.wait( lock, [this]() {
        return m_parserDone && m_discoveryCompleted;
    });
}

bool MockCallback::waitForRemovalComplete()
{
    std::unique_lock<compat::Mutex> lock{ m_parsingMutex };
    return m_parsingCompleteVar.wait_for( lock, std::chrono::seconds{ 20 }, [this]() {
        return m_removalCompleted;
    });
}

void MockCallback::reinit()
{
    std::lock_guard<compat::Mutex> lock( m_parsingMutex );
    m_discoveryCompleted = false;
    m_parserDone = false;
}

void MockCallback::prepareWaitForThumbnail( MediaPtr media )
{
    m_thumbnailMutex.lock();
    m_thumbnailDone = false;
    m_thumbnailSuccess = false;
    m_thumbnailTarget = std::move( media );
}

bool MockCallback::waitForThumbnail()
{
    std::unique_lock<compat::Mutex> lock( m_thumbnailMutex, std::adopt_lock );
    if ( m_thumbnailCond.wait_for( lock, std::chrono::seconds{ 20 }, [this]() {
            return m_thumbnailDone;
        }) == false )
        return false;
    return m_thumbnailSuccess;
}


void MockCallback::onDiscoveryStarted()
{
    std::lock_guard<compat::Mutex> lock( m_parsingMutex );
    m_discoveryCompleted = false;
}

void MockCallback::onDiscoveryCompleted()
{
    std::lock_guard<compat::Mutex> lock( m_parsingMutex );
    m_discoveryCompleted = true;
}

void MockCallback::onParsingStatsUpdated( uint32_t done, uint32_t scheduled )
{
    std::lock_guard<compat::Mutex> lock( m_parsingMutex );

    m_parserDone = done == scheduled;
}

void MockCallback::onMediaThumbnailReady( MediaPtr media, ThumbnailSizeType,
                                          bool success )
{
    std::unique_lock<compat::Mutex> lock( m_thumbnailMutex );

    if ( m_thumbnailTarget == nullptr || media->id() != m_thumbnailTarget->id() )
        return;
    m_thumbnailDone = true;
    m_thumbnailSuccess = success;
    m_thumbnailCond.notify_all();
}

void MockCallback::onRootRemoved( const std::string& root, bool )
{
    assert( root.empty() == false ); (void)root;
    std::lock_guard<compat::Mutex> lock( m_parsingMutex );
    assert( m_nbRootsRemovalExpected > 0 );
    if ( --m_nbRootsRemovalExpected > 0 )
        return;
    m_removalCompleted = true;
}

void MockCallback::onBackgroundTasksIdleChanged( bool idle )
{
    if ( idle == false )
        return;
    m_parsingCompleteVar.notify_all();
}

void MockResumeCallback::onDiscoveryCompleted()
{
    std::lock_guard<compat::Mutex> lock( m_parsingMutex );
    m_discoveryCompleted = true;
    m_discoveryCompletedVar.notify_all();
}

void MockResumeCallback::reinit()
{
    std::lock_guard<compat::Mutex> lock( m_parsingMutex );
    m_discoveryCompleted = true;
    m_parserDone = false;
}

void MockResumeCallback::waitForDiscoveryComplete()
{
    std::unique_lock<compat::Mutex> lock{ m_parsingMutex };
    m_discoveryCompletedVar.wait( lock, [this]() {
        return m_discoveryCompleted;
    });
}

void MockResumeCallback::waitForParsingComplete()
{
    std::unique_lock<compat::Mutex> lock{ m_parsingMutex };
    // Reimplement without checking for discovery complete. This class is meant to be used
    // in 2 steps: waiting for discovery completed, then for parsing completed
    assert( m_discoveryCompleted == true );
    m_parsingCompleteVar.wait( lock, [this]() {
        return m_parserDone;
    });
}

void Tests::InitTestCase( const std::string& testName )
{
    auto casePath = Directory + "testcases/" + testName + ".json";
    std::unique_ptr<FILE, int(*)(FILE*)> f( fopen( casePath.c_str(), "rb" ), &fclose );
    ASSERT_NE( nullptr, f );
    char buff[65536];
    auto ret = fread( buff, sizeof(buff[0]), sizeof(buff), f.get() );
    ASSERT_NE( 0u, ret );
    buff[ret] = 0;
    doc = nlohmann::json::parse( buff );

    /*
     * We don't support subscriptions + regular input for now, and since
     * subscriptions don't have an associated discovery phase, we have to cheat
     * a little and force the discovery to be considered as completed.
     */
    ASSERT_TRUE( doc.contains( "input" ) != doc.contains( "subscriptions" ) );

    if ( doc.contains( "banned" ) == true )
    {
        const auto& banned = doc["banned"];
        for ( auto i = 0u; i < banned.size(); ++i )
        {
            auto bannedDir = Directory + "samples/" + banned[i].get<std::string>();
            ASSERT_TRUE( utils::fs::isDirectory( bannedDir ) );
            bannedDir = utils::fs::toAbsolute( bannedDir );
            m_ml->banFolder( utils::file::toMrl( bannedDir ) );
        }
    }

    ASSERT_TRUE( doc.contains( "input" ) || doc.contains( "subscriptions" ) );
    if ( doc.contains( "input" ) )
    {
        input = doc["input"];
        for ( auto i = 0u; i < input.size(); ++i )
        {
            // Quick and dirty check to ensure we're discovering something that exists
            auto samplesDir = Directory + "samples/" + input[i].get<std::string>();
            ASSERT_TRUE( utils::fs::isDirectory( samplesDir ) );
            samplesDir = utils::fs::toAbsolute( samplesDir );

            m_ml->discover( utils::file::toMrl( samplesDir ) );
        }
    }

    if ( doc.contains( "subscriptions" ) )
    {
        subscriptions = doc["subscriptions"];
        for ( auto i = 0u; i < subscriptions.size(); ++i )
        {
            auto& sub = subscriptions[i];
            ASSERT_TRUE( sub.contains( "service" ) && sub.contains( "mrl" ) );
            addSubscription( static_cast<IService::Type>( sub["service"].get<unsigned int>() ),
                    sub["mrl"].get<std::string>() );
        }
        m_cb->onDiscoveryCompleted();
    }
}

void Tests::SetUp( const std::string& testSuite, const std::string& testName )
{
    InitializeCallback();
    m_testDir = getTempPath( testSuite + "." + testName );
    auto dbPath = m_testDir + "/test.db";
    InitializeMediaLibrary( dbPath, m_testDir );

    auto res = m_ml->initialize( m_cb.get() );
    ASSERT_EQ( InitializeResult::Success, res );

    InitTestCase( testName );
}

void Tests::TearDown()
{
    /* Ensure we are closing our database connection before we try to delete it */
    m_ml.reset();
    ASSERT_TRUE( utils::fs::rmdir( m_testDir ) );
}

void Tests::InitializeCallback()
{
    m_cb.reset( new MockCallback );
}

namespace
{
class MediaLibraryTester : public MediaLibrary
{
    using MediaLibrary::MediaLibrary;
    virtual ~MediaLibraryTester()
    {
        stopBackgroundJobs();
    }
    virtual void onDbConnectionReady( sqlite::Connection* dbConn ) override
    {
        sqlite::Connection::DisableForeignKeyContext ctx{ m_dbConnection.get() };
        auto t = m_dbConnection->newTransaction();
        deleteAllTables( dbConn );
        t->commit();
        m_dbConnection->flushAll();
    }
};
}

void Tests::InitializeMediaLibrary( const std::string& dbPath,
                                    const std::string& mlFolderDir )

{
    m_ml.reset( new MediaLibraryTester{ dbPath, mlFolderDir } );
}

void Tests::addSubscription( IService::Type s, std::string mrl )
{
    /*
     * We need an absolute path, and we definitely can't compute it from the json
     * test case, so replace a placeholder from here.
     * The code is sprinkled with some WIN32 specific hacks because we can't use
     * the regular utils::file::toUrl which handles the backward to forward slash
     * conversions and the leading '/' that's expected by VLC from here, as the
     * util function will just overwrite the scheme, and we need the scheme to
     * force the podcast demux (ie. be 'file/podcast:///Z:/path/to/podcast.xml)
     */
    const std::string pattern = "@SAMPLES_DIR@";
    auto pos = mrl.find( pattern );
    if ( pos != std::string::npos )
    {
        auto replacement = utils::fs::toAbsolute( Directory + "/samples/" );
#ifdef _WIN32
        replacement = "/" + replacement;
#endif
        mrl.replace( pos, pattern.size(), replacement );
    }
    mrl = utils::url::encode( mrl );
#ifdef _WIN32
    std::replace( begin( mrl ), end( mrl ), '\\', '/' );
#endif
    auto service = m_ml->service( s );
    service->addSubscription( std::move( mrl ) );
}

void Tests::runChecks()
{
    if ( doc.contains( "expected" ) == false )
    {
        // That's a lousy test case with no assumptions, but ok.
        return;
    }
    const auto& expected = doc["expected"];

    if ( expected.contains( "albums" ) == true )
    {
        checkAlbums( expected["albums" ], m_ml->albums( nullptr )->all() );
    }
    if ( expected.contains( "media" ) == true )
        checkMedias( expected["media"] );
    if ( expected.contains( "nbVideos" ) == true )
    {
        const auto videos = m_ml->videoFiles( nullptr )->all();
        ASSERT_EQ( expected["nbVideos"].get<unsigned int>(), videos.size() );
    }
    if ( expected.contains( "nbAudios" ) == true )
    {
        const auto audios = m_ml->audioFiles( nullptr )->all();
        ASSERT_EQ( expected["nbAudios"].get<unsigned int>(), audios.size() );
    }
    if ( expected.contains( "nbPlaylists" ) == true )
    {
        const auto playlists = m_ml->playlists( PlaylistType::All, nullptr )->all();
        ASSERT_EQ( expected["nbPlaylists"].get<unsigned int>(), playlists.size() );
    }
    if ( expected.contains( "playlists" ) == true )
    {
        checkPlaylists( expected["playlists"], m_ml->playlists( PlaylistType::All,
                                                                nullptr )->all() );
    }
    if ( expected.contains( "artists" ) )
    {
        checkArtists( expected["artists"], m_ml->artists( ArtistIncluded::All, nullptr )->all() );
    }
    if ( expected.contains( "nbThumbnails" ) )
    {
        auto ml = static_cast<MediaLibrary*>( m_ml.get() );
        OPEN_READ_CONTEXT( ctx, ml->getConn() );
        sqlite::Statement stmt{
            "SELECT COUNT(*) FROM " + Thumbnail::Table::Name
        };
        uint32_t nbThumbnails;
        stmt.execute();
        auto row = stmt.row();
        row >> nbThumbnails;
        ASSERT_EQ( expected["nbThumbnails"].get<unsigned int>(), nbThumbnails );
    }
    if ( expected.contains( "shows" ) == true )
    {
        checkShows( expected["shows"], m_ml->shows( nullptr )->all() );
    }
    if ( expected.contains( "mediaGroups" ) == true )
    {
        checkMediaGroups( expected["mediaGroups"],
                m_ml->mediaGroups( IMedia::Type::Unknown, nullptr )->all() );
    }
    if ( expected.contains( "subscriptions" ) == true )
    {
        auto service = m_ml->service( IService::Type::Podcast );
        checkSubscriptions( expected["subscriptions"],
                service->subscriptions( nullptr )->all() );
    }
}

void Tests::checkVideoTracks( const nlohmann::json& expectedTracks, const std::vector<VideoTrackPtr>& tracks )
{
    // There is no reliable way of discriminating between tracks, so we just assume the test case will
    // only check for simple cases... like a single track?
    ASSERT_TRUE( expectedTracks.is_array() );
    ASSERT_EQ( expectedTracks.size(), tracks.size() );
    for ( auto i = 0u; i < expectedTracks.size(); ++i )
    {
        const auto& track = tracks[i];
        const auto& expectedTrack = expectedTracks[i];
        ASSERT_TRUE( expectedTrack.is_object() );
        if ( expectedTrack.contains( "codec" ) )
        {
            ASSERT_EQ( strcasecmp( expectedTrack["codec"].get<std::string>().c_str(),
                                   track->codec().c_str() ), 0 );
        }
        if ( expectedTrack.contains( "width" ) )
        {
            ASSERT_EQ( expectedTrack["width"].get<unsigned int>(), track->width() );
        }
        if ( expectedTrack.contains( "height" ) )
        {
            ASSERT_EQ( expectedTrack["height"].get<unsigned int>(), track->height() );
        }
        if ( expectedTrack.contains( "fps" ) )
        {
            ASSERT_EQ( expectedTrack["fps"].get<double>(), track->fps() );
        }
    }
}

/**
 * Check if a string value occur in a string list delimited by the '|' character.
 */
static bool isInStringList( const std::string& val, const std::string& strList )
{
    static constexpr char DELIMITER = '|';
    std::istringstream input( strList );
    std::string current;
    while ( std::getline( input, current, DELIMITER ) )
        if ( current == val )
            return true;
    return false;
}

void Tests::checkAudioTracks(const nlohmann::json& expectedTracks, const std::vector<AudioTrackPtr>& tracks)
{
    ASSERT_TRUE( expectedTracks.is_array() );
    ASSERT_EQ( expectedTracks.size(), tracks.size() );
    for ( auto i = 0u; i < expectedTracks.size(); ++i )
    {
        const auto& track = tracks[i];
        const auto& expectedTrack = expectedTracks[i];
        ASSERT_TRUE( expectedTrack.is_object() );
        if ( expectedTrack.contains( "codec" ) )
        {
            // XXX: There should be no need to check against a list here. Unfortunately codecs are
            // returned nonhomogeneously between libvlc3 and 4 for some mp3 audio tracks
            // exclusively.
            // TODO: This should be reverted back to a simple string check once we drop libvlc3
            // support.
            ASSERT_TRUE( isInStringList( track->codec(), expectedTrack["codec"].get<std::string>() ) );
        }
        if ( expectedTrack.contains( "sampleRate" ) )
        {
            ASSERT_EQ( expectedTrack["sampleRate"].get<unsigned int>(), track->sampleRate() );
        }
        if ( expectedTrack.contains( "nbChannels" ) )
        {
            ASSERT_EQ( expectedTrack["nbChannels"].get<unsigned int>(), track->nbChannels() );
        }
        if ( expectedTrack.contains( "bitrate" ) )
        {
            ASSERT_EQ( expectedTrack["bitrate"].get<unsigned int>(), track->bitrate() );
        }
    }
}

void Tests::checkSubtitleTracks( const nlohmann::json& expectedTracks,
                                 const std::vector<SubtitleTrackPtr>& tracks )
{
    ASSERT_TRUE( expectedTracks.is_array() );
    ASSERT_EQ( expectedTracks.size(), tracks.size() );
    for ( auto i = 0u; i < expectedTracks.size(); ++i )
    {
        const auto& track = tracks[i];
        const auto& expectedTrack = expectedTracks[i];
        ASSERT_TRUE( expectedTrack.is_object() );
        if ( expectedTrack.contains( "codec" ) )
        {
            ASSERT_EQ( strcasecmp( expectedTrack["codec"].get<std::string>().c_str(),
                                   track->codec().c_str() ), 0 );
        }
        if ( expectedTrack.contains( "encoding" ) )
        {
            ASSERT_EQ( strcasecmp( expectedTrack["encoding"].get<std::string>().c_str(),
                                   track->encoding().c_str() ), 0 );
        }
    }
}

void Tests::checkMediaFiles( const IMedia *media, const nlohmann::json& expectedFiles )
{
    ASSERT_TRUE( expectedFiles.is_array() );
    auto files = media->files();
    ASSERT_EQ( expectedFiles.size(), files.size() );
    for ( auto i = 0u; i < expectedFiles.size(); ++i )
    {
        const auto& expectedFile = expectedFiles[i];
        ASSERT_TRUE( expectedFile.contains( "filename" ) );
        auto it = std::find_if( begin( files ), end( files ), [&expectedFile]( FilePtr f ) {
            return utils::file::fileName( f->mrl() ) == expectedFile["filename"].get<std::string>();
        });
        ASSERT_TRUE( it != end( files ) );

        if ( expectedFile.contains( "type" ) )
        {
            auto expectedType = expectedFile["type"].get<int>();
            ASSERT_EQ( expectedType,
                       static_cast<std::underlying_type_t<IFile::Type>>( (*it)->type() ) );
        }
        files.erase( it );
}
}

void Tests::checkSubscriptions( const nlohmann::json& expectedSubscriptions,
                                std::vector<SubscriptionPtr> subscriptions )
{
    ASSERT_TRUE( expectedSubscriptions.is_array() );
    for ( auto i = 0u; i < expectedSubscriptions.size(); ++i )
    {
        const auto& expectedSubscription = expectedSubscriptions[i];
        ASSERT_TRUE( expectedSubscription.contains( "name" ) );
        auto it = std::find_if( begin( subscriptions ), end( subscriptions ),
                                [&expectedSubscription]( SubscriptionPtr s ) {
            return s->name() == expectedSubscription["name"].get<std::string>();
        });
        ASSERT_TRUE( it != end( subscriptions ) );
        if ( expectedSubscription.contains( "nbItems" ) )
        {
            ASSERT_EQ( expectedSubscription["nbItems"].get<uint64_t>(),
                       (*it)->media( nullptr )->count() );
        }
        subscriptions.erase( it );
    }
}

void Tests::checkMedias(const nlohmann::json& expectedMediaList)
{
    ASSERT_TRUE( expectedMediaList.is_array() );
    auto media_list = m_ml->audioFiles( nullptr )->all();
    auto videos = m_ml->videoFiles( nullptr )->all();
    media_list.insert( begin( media_list ), begin( videos ), end( videos ) );
    for ( auto i = 0u; i < expectedMediaList.size(); ++i )
    {
        const auto& expectedMedia = expectedMediaList[i];
        ASSERT_TRUE( expectedMedia.contains( "title" ) );
        const auto expectedTitle = expectedMedia["title"].get<std::string>();
        auto it = std::find_if( begin( media_list ), end( media_list ), [expectedTitle](const MediaPtr& m) {
            return strcasecmp( expectedTitle.c_str(), m->title().c_str() ) == 0;
        });
        ASSERT_TRUE( end( media_list ) != it );
        const auto media = *it;
        media_list.erase( it );
        if ( expectedMedia.contains( "nbVideoTracks" ) || expectedMedia.contains( "videoTracks" ) )
        {
            auto videoTracks = media->videoTracks()->all();
            if ( expectedMedia.contains( "nbVideoTracks" ) )
            {
                ASSERT_EQ( expectedMedia[ "nbVideoTracks" ].get<unsigned int>(), videoTracks.size() );
            }
            if ( expectedMedia.contains( "videoTracks" ) )
            {
                checkVideoTracks( expectedMedia["videoTracks"], videoTracks );
            }
        }
        if ( expectedMedia.contains( "nbAudioTracks" ) || expectedMedia.contains( "audioTracks" ) )
        {
            auto audioTracks = media->audioTracks()->all();
            if ( expectedMedia.contains( "nbAudioTracks" ) )
            {
                ASSERT_EQ( expectedMedia[ "nbAudioTracks" ].get<unsigned int>(), audioTracks.size() );
            }
            if ( expectedMedia.contains( "audioTracks" ) )
                checkAudioTracks( expectedMedia[ "audioTracks" ], audioTracks );
        }
        if ( expectedMedia.contains( "nbSubtitleTracks" ) || expectedMedia.contains( "subtitleTracks" ) )
        {
            auto subtitleTracks = media->subtitleTracks()->all();
            if ( expectedMedia.contains( "nbSubtitleTracks" ) )
            {
                ASSERT_EQ( expectedMedia[ "nbSubtitleTracks" ].get<unsigned int>(), subtitleTracks.size() );
            }
            if ( expectedMedia.contains( "subtitleTracks" ) )
                checkSubtitleTracks( expectedMedia[ "subtitleTracks" ], subtitleTracks );
        }
        if ( expectedMedia.contains( "snapshotExpected" ) == true )
        {
            auto snapshotExpected = expectedMedia["snapshotExpected"].get<bool>();
            if ( snapshotExpected && media->thumbnailMrl( ThumbnailSizeType::Thumbnail ).empty() == true )
            {
                m_cb->prepareWaitForThumbnail( media );
                media->requestThumbnail( ThumbnailSizeType::Thumbnail, 320, 200, .3f );
                auto res = m_cb->waitForThumbnail();
                ASSERT_TRUE( res );
            }
            ASSERT_EQ( !snapshotExpected, media->thumbnailMrl( ThumbnailSizeType::Thumbnail ).empty() );
        }
        if ( expectedMedia.contains( "files" ) )
        {
            checkMediaFiles( media.get(), expectedMedia["files"] );
        }
    }
}

void Tests::checkPlaylists( const nlohmann::json& expectedPlaylists, std::vector<PlaylistPtr> playlists )
{
    ASSERT_TRUE( expectedPlaylists.is_array() );
    for ( auto i = 0u; i < expectedPlaylists.size(); ++i )
    {
        const auto& expectedPlaylist = expectedPlaylists[i];
        ASSERT_TRUE( expectedPlaylist.contains( "name" ) );
        const auto expectedName = expectedPlaylist["name"].get<std::string>();
        auto it = std::find_if( begin( playlists ), end( playlists ), [expectedName](const PlaylistPtr& p) {
            return strcasecmp( expectedName.c_str(), p->name().c_str() ) == 0;
        });
        ASSERT_TRUE( end( playlists ) != it );

        const auto playlist = *it;
        playlists.erase( it );
        const auto& items = playlist->media( nullptr )->all();

        ASSERT_TRUE( playlist->isReadOnly() );
        ASSERT_FALSE( playlist->mrl().empty() );

        if ( expectedPlaylist.contains( "nbItems" ) )
        {
            ASSERT_EQ( expectedPlaylist["nbItems"].get<unsigned int>(), items.size() );
        }
        if ( expectedPlaylist.contains( "nbAudio" ) )
        {
            ASSERT_EQ( expectedPlaylist["nbAudio"].get<unsigned int>(), playlist->nbAudio() );
        }
        if ( expectedPlaylist.contains( "nbDurationUnknown" ) )
        {
            ASSERT_EQ( expectedPlaylist["nbDurationUnknown"].get<unsigned int>(),
                    playlist->nbDurationUnknown() );
        }

        if ( expectedPlaylist.contains( "items" ) )
        {
            ASSERT_TRUE( expectedPlaylist["items"].is_array() );
            ASSERT_EQ( items.size(), expectedPlaylist["items"].size() );
            for ( auto j = 0u; j < items.size(); ++j )
            {
                if ( expectedPlaylist["items"][j].contains( "index" ) )
                {
                    ASSERT_EQ( expectedPlaylist["items"][j]["index"].get<unsigned int>(), j );
                }
                if ( expectedPlaylist["items"][j].contains( "title" ) )
                {
                    ASSERT_EQ( expectedPlaylist["items"][j]["title"].get<std::string>(), items[j]->title() );
                }
                if ( expectedPlaylist["items"][j].contains( "mrl" ) )
                {
                    auto files = items[j]->files();
                    auto mainFileIt = std::find_if( cbegin( files ), cend( files ),
                        [](const FilePtr& f ) {
                            return f->isMain() == true;
                    });
                    ASSERT_TRUE( mainFileIt != cend( files ) );
                    ASSERT_EQ( expectedPlaylist["items"][j]["mrl"].get<std::string>(),
                            (*mainFileIt)->mrl() );
                }
            }
        }
    }
}

void Tests::checkAlbums( const nlohmann::json& expectedAlbums, std::vector<AlbumPtr> albums )
{
    ASSERT_TRUE( expectedAlbums.is_array() );
    ASSERT_EQ( expectedAlbums.size(), albums.size() );
    for ( auto i = 0u; i < expectedAlbums.size(); ++i )
    {
        const auto& expectedAlbum = expectedAlbums[i];
        ASSERT_TRUE( expectedAlbum.contains( "title" ) );
        // Start by checking if the album was found
        auto it = std::find_if( begin( albums ), end( albums ), [this, &expectedAlbum](const AlbumPtr& a) {
            const auto expectedTitle = expectedAlbum["title"].get<std::string>();
            if ( strcasecmp( a->title().c_str(), expectedTitle.c_str() ) != 0 )
                return false;
            if ( expectedAlbum.contains( "artist" ) )
            {
                const auto expectedArtist = expectedAlbum["artist"].get<std::string>();
                auto artist = a->albumArtist();
                if ( artist != nullptr && strcasecmp( artist->name().c_str(), expectedArtist.c_str() ) != 0 )
                    return false;
            }
            if ( expectedAlbum.contains( "artists" ) )
            {
                const auto& expectedArtists = expectedAlbum["artists"];
                auto artists = a->artists( nullptr )->all();
                if ( expectedArtists.size() != artists.size() )
                    return false;
                for ( auto i = 0u; i < expectedArtists.size(); ++i )
                {
                    auto expectedArtist = expectedArtists[i].get<std::string>();
                    auto it = std::find_if( begin( artists ), end( artists), [expectedArtist](const ArtistPtr& a) {
                        return strcasecmp( expectedArtist.c_str(), a->name().c_str() ) == 0;
                    });
                    if ( it == end( artists ) )
                        return false;
                }
            }
            if ( expectedAlbum.contains( "hasArtwork" ) )
            {
                if ( expectedAlbum["hasArtwork"].get<bool>() ==
                     a->thumbnailMrl( ThumbnailSizeType::Thumbnail ).empty() ||
                     a->thumbnailMrl( ThumbnailSizeType::Thumbnail )
                        .compare( 0, 13, "attachment://") == 0 )
                    return false;
            }
            if ( expectedAlbum.contains( "nbTracks" ) || expectedAlbum.contains( "tracks" ) )
            {
                const auto tracks = a->tracks( nullptr )->all();
                if ( expectedAlbum.contains( "nbTracks" ) )
                {
                    if ( expectedAlbum["nbTracks"].get<unsigned int>() != tracks.size() )
                        return false;
                }
                if ( expectedAlbum.contains( "tracks" ) )
                {
                    bool tracksOk = false;
                    checkAlbumTracks( a.get(), tracks, expectedAlbum["tracks"], tracksOk );
                    if ( tracksOk == false )
                        return false;
                }
            }
            if ( expectedAlbum.contains( "releaseYear" ) )
            {
                const auto releaseYear = expectedAlbum["releaseYear"].get<unsigned int>();
                if ( a->releaseYear() != releaseYear )
                    return false;
            }
            if ( expectedAlbum.contains( "nbDiscs" ) )
            {
                const auto nbDiscs = expectedAlbum["nbDiscs"].get<unsigned int>();
                if ( a->nbDiscs() != nbDiscs )
                    return false;
            }
            return true;
        });
        ASSERT_TRUE( end( albums ) != it );
        albums.erase( it );
    }
}

void Tests::checkArtists(const nlohmann::json& expectedArtists, std::vector<ArtistPtr> artists)
{
    ASSERT_TRUE( expectedArtists.is_array() );
    ASSERT_EQ( expectedArtists.size(), artists.size() );
    for ( auto i = 0u; i < expectedArtists.size(); ++i )
    {
        const auto& expectedArtist = expectedArtists[i];
        auto it = std::find_if( begin( artists ), end( artists ), [&expectedArtist, this](const ArtistPtr& artist) {
            if ( expectedArtist.contains( "name" ) )
            {
                if ( strcasecmp( expectedArtist["name"].get<std::string>().c_str(), artist->name().c_str() ) != 0 )
                    return false;
            }
            if ( expectedArtist.contains( "id" ) )
            {
                if ( expectedArtist["id"].get<unsigned int>() != artist->id() )
                    return false;
            }
            if ( expectedArtist.contains( "nbAlbums" ) )
            {
                if ( artist->nbAlbums() != expectedArtist["nbAlbums"].get<unsigned int>() )
                    return false;
            }
            if ( expectedArtist.contains( "albums" ) )
            {
                auto albums = artist->albums( nullptr )->all();
                checkAlbums( expectedArtist["albums"], albums );
            }
            if ( expectedArtist.contains( "nbTracks" ) )
            {
                auto expectedNbTracks = expectedArtist["nbTracks"].get<unsigned int>();
                auto tracks = artist->tracks( nullptr )->all();
                if ( expectedNbTracks != tracks.size() )
                    return false;
                if ( expectedNbTracks != artist->nbTracks() )
                    return false;
            }
            if ( expectedArtist.contains( "hasArtwork" ) )
            {
                auto artwork = artist->thumbnailMrl( ThumbnailSizeType::Thumbnail );
                if ( artwork.empty() == expectedArtist["hasArtwork"].get<bool>() ||
                     artwork.compare( 0, 13, "attachment://" ) == 0 )
                    return false;
            }
            return true;
        });
        ASSERT_TRUE( it != end( artists ) );
    }
}

void Tests::checkAlbumTracks( const IAlbum* album, const std::vector<MediaPtr>& tracks, const nlohmann::json& expectedTracks, bool& found ) const
{
    found = false;
    // Don't mandate all tracks to be defined
    for ( auto i = 0u; i < expectedTracks.size(); ++i )
    {
        const auto& expectedTrack = expectedTracks[i];
        ASSERT_TRUE( expectedTrack.contains( "title" ) );
        auto expectedTitle = expectedTrack["title"].get<std::string>();
        auto it = std::find_if( begin( tracks ), end( tracks ), [expectedTitle](const MediaPtr& media) {
            return strcasecmp( expectedTitle.c_str(), media->title().c_str() ) == 0;
        });
        if ( it == end( tracks ) )
            return ;
        const auto track = *it;
        ASSERT_NE( nullptr, track );
        if ( expectedTrack.contains( "number" ) )
        {
            if ( expectedTrack["number"].get<unsigned int>() != track->trackNumber() )
                return ;
        }
        if ( expectedTrack.contains( "artist" ) )
        {
            auto artist = track->artist();
            if ( artist == nullptr )
                return ;
            if ( expectedTrack["artist"].get<std::string>().empty() &&
                 artist->id() != UnknownArtistID )
                return ;
            else if ( strcasecmp( expectedTrack["artist"].get<std::string>().c_str(), artist->name().c_str() ) != 0 )
                return ;
        }
        if ( expectedTrack.contains( "genre" ) )
        {
            auto genre = track->genre();
            if ( genre == nullptr || strcasecmp( expectedTrack["genre"].get<std::string>().c_str(), genre->name().c_str() ) != 0 )
                return ;
        }
        if ( expectedTrack.contains( "releaseYear" ) )
        {
            auto releaseDate = track->releaseDate();
            unsigned int releaseYear = 0;
            if ( releaseDate != 0 )
            {
                struct tm t{};
                gmtime_r(&releaseDate, &t);
                releaseYear = t.tm_year + 1900u;
            }
            if ( releaseYear != expectedTrack["releaseYear"].get<unsigned int>() )
                return;
        }
        if ( expectedTrack.contains( "cd" ) )
        {
            if ( expectedTrack["cd"].get<unsigned int>() != track->discNumber() )
                return;
        }
        if ( expectedTrack.contains( "hasArtwork" ) )
        {
            ASSERT_EQ( expectedTrack["hasArtwork"].get<bool>(),
                       track->thumbnailMrl( ThumbnailSizeType::Thumbnail ).empty() == false );
            ASSERT_TRUE( track->thumbnailMrl( ThumbnailSizeType::Thumbnail )
                                    .compare(0, 13, "attachment://") != 0 );
        }
        // Always check if the album link is correct. This isn't part of finding the proper album, so just fail hard
        // if the check fails.
        const auto trackAlbum = track->album();
        ASSERT_NE( nullptr, trackAlbum );
        ASSERT_EQ( album->id(), trackAlbum->id() );
    }
    found = true;
}

void Tests::checkShows(const nlohmann::json& expectedShows, std::vector<ShowPtr> shows)
{
    for ( auto i = 0u; i < expectedShows.size(); ++i )
    {
        auto& expectedShow = expectedShows[i];
        ASSERT_TRUE( expectedShow.contains( "name" ) );
        auto showName = expectedShow["name"].get<std::string>();
        auto showIt = std::find_if( cbegin( shows ), cend( shows ),
                                  [showName]( const ShowPtr& s ) {
            if ( showName.empty() )
                return s->id() == UnknownShowID;
            return s->title() == showName;
        });
        ASSERT_TRUE( showIt != cend( shows ) );
        auto show = *showIt;
        if ( expectedShow.contains( "nbEpisodes" ) == true )
        {
            ASSERT_EQ( expectedShow["nbEpisodes"].get<unsigned int>(), show->nbEpisodes() );
        }
        if ( expectedShow.contains( "episodes" ) == true )
        {
            auto episodes = show->episodes( nullptr )->all();
            ASSERT_FALSE( episodes.empty() );
            checkShowEpisodes( expectedShow["episodes"], std::move( episodes ) );
        }
    }
}

void Tests::checkShowEpisodes( const nlohmann::json& expectedEpisodes,
                               std::vector<MediaPtr> episodes )
{
    for ( auto i = 0u; i < expectedEpisodes.size(); ++i )
    {
        auto& expectedEpisode = expectedEpisodes[i];
        ASSERT_TRUE( expectedEpisode.contains( "seasonId" ) );
        ASSERT_TRUE( expectedEpisode.contains( "episodeId" ) );
        auto seasonId = expectedEpisode["seasonId"].get<unsigned int>();
        auto episodeId = expectedEpisode["episodeId"].get<unsigned int>();
        auto episodeIt = std::find_if( cbegin( episodes ), cend( episodes ),
                                       [seasonId, episodeId](const MediaPtr m) {
            auto showEp = m->showEpisode();
            if ( showEp == nullptr )
                return false;
            return showEp->seasonId() == seasonId && showEp->episodeId() == episodeId;
        });
        ASSERT_TRUE( episodeIt != cend( episodes ) );
        auto media = *episodeIt;
        auto showEp = media->showEpisode();
        if ( expectedEpisode.contains( "title" ) == true )
        {
            ASSERT_EQ( expectedEpisode["title"].get<std::string>(), showEp->title() );
        }
        if ( expectedEpisode.contains( "mediaTitle" ) == true )
        {
            ASSERT_EQ( expectedEpisode["mediaTitle"].get<std::string>(), media->title() );
        }
    }
}

void Tests::checkMediaGroups( const nlohmann::json &expectedMediaGroups,
                              std::vector<MediaGroupPtr> mediaGroups)
{
    ASSERT_EQ( expectedMediaGroups.size(), mediaGroups.size() );
    for ( auto i = 0u; i < expectedMediaGroups.size(); ++i )
    {
        auto& expectedGroup = expectedMediaGroups[i];
        ASSERT_TRUE( expectedGroup.contains( "name" ) );
        auto it = std::find_if( cbegin( mediaGroups ), cend( mediaGroups ),
                                [&expectedGroup]( const MediaGroupPtr grp ) {
            return strcasecmp( grp->name().c_str(), expectedGroup["name"].get<std::string>().c_str() ) == 0;
        });
        ASSERT_TRUE( cend( mediaGroups ) != it );
        auto group = *it;
        if ( expectedGroup.contains( "nbAudio" ) )
        {
            ASSERT_EQ( expectedGroup["nbAudio"].get<unsigned int>(), group->nbPresentAudio() );
        }
        if ( expectedGroup.contains( "nbVideo" ) )
        {
            ASSERT_EQ( expectedGroup["nbVideo"].get<unsigned int>(), group->nbPresentVideo() );
        }
        if ( expectedGroup.contains( "nbUnknown" ) )
        {
            ASSERT_EQ( expectedGroup["nbUnknown"].get<unsigned int>(), group->nbPresentUnknown() );
        }
    }
}

void ResumeTests::InitializeMediaLibrary( const std::string& dbPath,
                                          const std::string& mlFolderDir )
{
    m_ml.reset( new MediaLibraryResumeTest( dbPath, mlFolderDir ) );
}

void ResumeTests::InitializeCallback()
{
    m_cb.reset( new MockResumeCallback );
}

MediaLibraryResumeTest::~MediaLibraryResumeTest()
{
    stopBackgroundJobs();
}

void MediaLibraryResumeTest::forceParserStart()
{
    m_allowParser = true;
    getParser()->start();
}

void MediaLibraryResumeTest::onDbConnectionReady( sqlite::Connection *dbConn )
{
    sqlite::Connection::DisableForeignKeyContext ctx{ m_dbConnection.get() };
    auto t = m_dbConnection->newTransaction();
    deleteAllTables( dbConn );
    t->commit();
    m_dbConnection->flushAll();
}

parser::Parser* MediaLibraryResumeTest::getParser() const
{
    if ( m_allowParser == false )
        return nullptr;
    return MediaLibrary::getParser();
}

void RefreshTests::forceRefresh()
{
    auto ml = static_cast<MediaLibrary*>( m_ml.get() );
    auto files = medialibrary::File::fetchAll( ml );
    for ( auto& f : files )
    {
        if ( f->isExternal() == true )
            continue;
        auto mrl = f->mrl();
        auto folder = Folder::fetch( ml, f->folderId() );
        auto fsFactory = ml->fsFactoryForMrl( mrl );
        auto folderMrl = utils::file::directory( mrl );
        auto fileName = utils::file::fileName( mrl );
        auto folderFs = fsFactory->createDirectory( folderMrl );
        auto filesFs = folderFs->files();
        auto fileFsIt = std::find_if( cbegin( filesFs ), cend( filesFs ),
            [&fileName]( const std::shared_ptr<fs::IFile> f ) {
                return f->name() == fileName;
            });
        assert( fileFsIt != cend( filesFs ) );
        ml->onUpdatedFile( std::move( f ), *fileFsIt, std::move( folder ), std::move( folderFs ) );
    }
    auto service = m_ml->service( IService::Type::Podcast );
    auto subscriptions = service->subscriptions( nullptr )->all();
    for ( auto& s : subscriptions )
        s->refresh();
}

void RefreshTests::InitializeCallback()
{
    m_cb.reset( new MockResumeCallback );
}

void MockCallback::prepareForPlaylistReload()
{
    // We need to force the discover to appear as complete, as we won't do any
    // discovery for this test. Otherwise, we'd receive the parsing completed
    // event and just ignore it.
    std::lock_guard<compat::Mutex> lock{ m_parsingMutex };
    m_discoveryCompleted = true;
    m_parserDone = false;
}

void MockCallback::waitForPlaylistReload()
{
    std::unique_lock<compat::Mutex> lock{ m_parsingMutex };
    // Wait for a while, generating snapshots can be heavy...
    m_parsingCompleteVar.wait( lock, [this]() {
        return m_parserDone;
    });
}

void MockCallback::prepareForRemoval( uint32_t nbRootsRemovalExpected )
{
    std::lock_guard<compat::Mutex> lock{ m_parsingMutex };
    m_nbRootsRemovalExpected = nbRootsRemovalExpected;
    m_removalCompleted = false;
}

void ReplaceExternalMediaByPlaylistTests::InitTestCase( const std::string& )
{
    /*
     * This test is about recovering from a playlist wrongly inserted as an
     * external media, which can happen if the user starts an unimported
     * playlist playback, only to discover the folder containing the playlist at
     * a later time.
     * After the initial playback, VLC will create an external media to save the
     * playback states & preferences.
     * When the playlist should be imported, there's already a file representing
     * that playlist so it fails to get imported.
     * See #400
     */
    auto playlistPath = utils::fs::toAbsolute( SRC_DIR );
    playlistPath += "test/samples/samples/playlist/mixed_content/playlist.xspf";
    playlistMrl = utils::file::toMrl( playlistPath );
    m_ml->addExternalMedia( playlistMrl, -1 );
    Tests::InitTestCase( "playlist_mixed_content" );
}
