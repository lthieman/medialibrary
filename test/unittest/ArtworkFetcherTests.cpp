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

#include "UnitTests.h"

#include "Media.h"
#include "Subscription.h"
#include "Thumbnail.h"
#include "medialibrary/ICacher.h"
#include "compat/Mutex.h"
#include "compat/ConditionVariable.h"

#include <fstream>
#include <atomic>
#include <unordered_map>

class ArtworkCacherMock : public ICacher
{
public:
    std::atomic_bool fail{ false };

    virtual CacheStatus cache( const std::string& inputMrl,
                               const std::string& outputPath ) override
    {
        if ( fail.load() == true )
            return CacheStatus::Failed;
        std::ofstream file{ outputPath };
        file << inputMrl;
        return CacheStatus::Success;
    }

    virtual void interrupt() override
    {
    }
};

class ArtworkFetcherCallback : public mock::NoopCallback
{
public:
    virtual void onMediaThumbnailReady( MediaPtr media, ThumbnailSizeType,
                                        bool success ) override
    {
        std::lock_guard<compat::Mutex> lock{ m_lock };
        m_results[media->id()] = { media, success };
        m_cond.notify_all();
    }

    MediaPtr waitForThumbnail( int64_t mediaId, bool& success )
    {
        std::unique_lock<compat::Mutex> lock{ m_lock };
        auto res = m_cond.wait_for( lock, std::chrono::seconds{ 5 }, [this, mediaId]() {
            return m_results.count( mediaId ) != 0;
        } );
        if ( res == false )
            return nullptr;
        success = m_results[mediaId].second;
        return m_results[mediaId].first;
    }

private:
    compat::Mutex m_lock;
    compat::ConditionVariable m_cond;
    std::unordered_map<int64_t, std::pair<MediaPtr, bool>> m_results;
};

struct ArtworkFetcherTests : public UnitTests<ArtworkFetcherCallback>
{
    std::shared_ptr<ArtworkCacherMock> cacher;

    virtual void InstantiateMediaLibrary( const std::string& dbPath,
                                          const std::string& mlFolderDir,
                                          const SetupConfig* cfg ) override
    {
        auto config = *cfg;
        cacher = std::make_shared<ArtworkCacherMock>();
        config.artworkCacher = cacher;
        ml.reset( new MediaLibraryTester( dbPath, mlFolderDir, &config ) );
    }
};

static std::shared_ptr<Media> addEpisode( ArtworkFetcherTests* T, Subscription& s,
                                          const std::string& mrl )
{
    auto m = std::static_pointer_cast<Media>( T->ml->addExternalMedia( mrl, -1 ) );
    ASSERT_NON_NULL( m );
    ASSERT_TRUE( s.addMedia( *m ) );
    return std::static_pointer_cast<Media>( T->ml->media( m->id() ) );
}

static MediaPtr requestThumbnail( ArtworkFetcherTests* T, Media& m, bool expectedSuccess )
{
    ASSERT_TRUE( m.requestThumbnail( ThumbnailSizeType::Thumbnail, 0, 0, 0.f ) );
    bool success;
    auto media = T->cbMock->waitForThumbnail( m.id(), success );
    ASSERT_NON_NULL( media );
    ASSERT_EQ( expectedSuccess, success );
    return media;
}

static void KeepSharedEpisodeArtwork( ArtworkFetcherTests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub",
                                   "artwork", 0 );
    ASSERT_NON_NULL( s );
    auto first = addEpisode( T, *s, "https://pod.ca/st/first.mp3" );
    auto second = addEpisode( T, *s, "https://pod.ca/st/second.mp3" );

    auto artwork = std::make_shared<Thumbnail>( T->ml.get(), "https://pod.ca/st/artwork.jpg",
                                                Thumbnail::Origin::Media,
                                                ThumbnailSizeType::Thumbnail, false );
    ASSERT_TRUE( first->setThumbnail( artwork ) );
    ASSERT_TRUE( second->setThumbnail( artwork ) );

    first = std::static_pointer_cast<Media>( T->ml->media( first->id() ) );
    second = std::static_pointer_cast<Media>( T->ml->media( second->id() ) );
    ASSERT_TRUE( first->thumbnail( ThumbnailSizeType::Thumbnail )->isRemote() );
    ASSERT_TRUE( second->thumbnail( ThumbnailSizeType::Thumbnail )->isRemote() );
    requestThumbnail( T, *first, true );

    auto downloaded = T->ml->media( first->id() );
    auto path = utils::url::toLocalPath( downloaded->thumbnailMrl( ThumbnailSizeType::Thumbnail ) );
    ASSERT_TRUE( std::ifstream{ path }.good() );
    T->cacher->fail = true;
    auto notified = requestThumbnail( T, *second, true );
    ASSERT_EQ( ThumbnailStatus::Available,
               notified->thumbnailStatus( ThumbnailSizeType::Thumbnail ) );
    ASSERT_EQ( downloaded->thumbnailMrl( ThumbnailSizeType::Thumbnail ),
               notified->thumbnailMrl( ThumbnailSizeType::Thumbnail ) );
    ASSERT_TRUE( std::ifstream{ path }.good() );

    first = std::static_pointer_cast<Media>( T->ml->media( first->id() ) );
    second = std::static_pointer_cast<Media>( T->ml->media( second->id() ) );
    ASSERT_EQ( ThumbnailStatus::Available,
               first->thumbnailStatus( ThumbnailSizeType::Thumbnail ) );
    ASSERT_EQ( ThumbnailStatus::Available,
               second->thumbnailStatus( ThumbnailSizeType::Thumbnail ) );
    ASSERT_EQ( first->thumbnailMrl( ThumbnailSizeType::Thumbnail ),
               second->thumbnailMrl( ThumbnailSizeType::Thumbnail ) );
}

static void NoGeneratedEpisodeThumbnail( ArtworkFetcherTests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub",
                                   "artwork", 0 );
    ASSERT_NON_NULL( s );
    auto episode = addEpisode( T, *s, "https://pod.ca/st/episode.mp3" );

    requestThumbnail( T, *episode, false );

    episode = std::static_pointer_cast<Media>( T->ml->media( episode->id() ) );
    ASSERT_EQ( ThumbnailStatus::Missing,
               episode->thumbnailStatus( ThumbnailSizeType::Thumbnail ) );
}

static void DeletedEpisode( ArtworkFetcherTests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub",
                                   "artwork", 0 );
    ASSERT_NON_NULL( s );
    auto episode = addEpisode( T, *s, "https://pod.ca/st/episode.mp3" );
    ASSERT_TRUE( Media::destroy( T->ml.get(), episode->id() ) );

    auto notified = requestThumbnail( T, *episode, false );
    ASSERT_EQ( episode, notified );
}

int main( int ac, char** av )
{
    INIT_TESTS_C( ArtworkFetcherTests );

    ADD_TEST( KeepSharedEpisodeArtwork );
    ADD_TEST( NoGeneratedEpisodeThumbnail );
    ADD_TEST( DeletedEpisode );

    END_TESTS
}
