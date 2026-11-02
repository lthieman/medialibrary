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
#include "File.h"
#include "Subscription.h"
#include "medialibrary/ICacher.h"
#include "compat/Mutex.h"
#include "compat/ConditionVariable.h"

#include <fstream>
#include <functional>
#include <unordered_map>

class CacherMock : public ICacher
{
public:
    virtual CacheStatus cache( const std::string& inputMrl,
                               const std::string& outputPath ) override
    {
        auto onCache = takeOnCache();
        if ( onCache != nullptr )
            onCache();
        auto status = statusForMrl( inputMrl );
        if ( status == CacheStatus::Success )
        {
            std::ofstream file{ outputPath };
            file << inputMrl;
        }
        return status;
    }

    virtual void interrupt() override
    {
    }

    void setStatus( const std::string& mrl, CacheStatus status )
    {
        std::lock_guard<compat::Mutex> lock{ m_lock };
        m_statuses[mrl] = status;
    }

    void setOnCache( std::function<void()> onCache )
    {
        std::lock_guard<compat::Mutex> lock{ m_lock };
        m_onCache = std::move( onCache );
    }

private:
    CacheStatus statusForMrl( const std::string& mrl )
    {
        std::lock_guard<compat::Mutex> lock{ m_lock };
        auto it = m_statuses.find( mrl );
        if ( it == cend( m_statuses ) )
            return CacheStatus::Success;
        return it->second;
    }

    std::function<void()> takeOnCache()
    {
        std::lock_guard<compat::Mutex> lock{ m_lock };
        std::function<void()> onCache;
        std::swap( onCache, m_onCache );
        return onCache;
    }

private:
    compat::Mutex m_lock;
    std::unordered_map<std::string, CacheStatus> m_statuses;
    std::function<void()> m_onCache;
};

class CacheWorkerCallback : public mock::NoopCallback
{
public:
    virtual void onMediaCacheCompleted( int64_t, CacheOperation,
                                        CacheStatus status ) override
    {
        std::lock_guard<compat::Mutex> lock{ m_lock };
        m_cacheStatus = status;
    }

    CacheStatus cacheStatus()
    {
        std::lock_guard<compat::Mutex> lock{ m_lock };
        return m_cacheStatus;
    }

    virtual void onCacheIdleChanged( bool idle ) override
    {
        std::lock_guard<compat::Mutex> lock{ m_lock };
        m_idleChanges.push_back( idle );
        m_cond.notify_all();
    }

    void resetIdleChanges()
    {
        std::lock_guard<compat::Mutex> lock{ m_lock };
        m_idleChanges.clear();
    }

    bool waitForIdle()
    {
        std::unique_lock<compat::Mutex> lock{ m_lock };
        return m_cond.wait_for( lock, std::chrono::seconds{ 5 }, [this]() {
            return m_idleChanges.empty() == false && m_idleChanges.back() == true;
        } );
    }

    std::vector<bool> idleChanges()
    {
        std::lock_guard<compat::Mutex> lock{ m_lock };
        return m_idleChanges;
    }

private:
    compat::Mutex m_lock;
    compat::ConditionVariable m_cond;
    std::vector<bool> m_idleChanges;
    CacheStatus m_cacheStatus = CacheStatus::Failed;
};

struct CacheWorkerTests : public UnitTests<CacheWorkerCallback>
{
    std::shared_ptr<CacherMock> cacher;
    std::string cacheFolder;

    virtual void InstantiateMediaLibrary( const std::string& dbPath,
                                          const std::string& mlFolderDir,
                                          const SetupConfig* cfg ) override
    {
        cacher = std::make_shared<CacherMock>();
        cacheFolder = mlFolderDir + "custom_cache/";
        auto config = *cfg;
        config.cacher = cacher;
        config.cachePath = mlFolderDir + "custom_cache";
        ml.reset( new MediaLibraryTester( dbPath, mlFolderDir, &config ) );
    }

    virtual void SetupMockFileSystem() override
    {
        fsMock->addDevice( utils::file::toMrl( ml->cachePath() ),
                           "{cache-device}", false );
    }
};

static std::shared_ptr<Media> addEpisode( CacheWorkerTests* T, Subscription& s,
                                          const std::string& mrl, time_t releaseDate )
{
    auto m = std::static_pointer_cast<Media>( T->ml->addExternalMedia( mrl, -1 ) );
    ASSERT_NON_NULL( m );
    ASSERT_TRUE( m->setReleaseDate( releaseDate ) );
    ASSERT_TRUE( s.addMedia( *m ) );
    return m;
}

static bool isCached( CacheWorkerTests* T, const Media& m )
{
    return T->ml->media( m.id() )->isCached();
}

static void runCachePass( CacheWorkerTests* T )
{
    T->cbMock->resetIdleChanges();
    T->ml->cacheNewSubscriptionMedia();
    ASSERT_TRUE( T->cbMock->waitForIdle() );
}

static void addCacheFile( CacheWorkerTests* T, const std::string& path )
{
    std::ofstream file{ path };
    file << path;
    auto mrl = utils::file::toMrl( path );
    T->fsMock->addFile( mrl );
    auto fsFile = std::static_pointer_cast<mock::File>( T->fsMock->file( mrl ) );
    fsFile->setSize( 1 );
}

static bool fileExists( const std::string& path )
{
    return std::ifstream{ path }.good();
}

static void CacheFolderFromConfig( CacheWorkerTests* T )
{
    ASSERT_EQ( T->cacheFolder, T->ml->cachePath() );
    ASSERT_TRUE( utils::fs::isDirectory( T->cacheFolder ) );
}

static void SignalBusyOnStart( CacheWorkerTests* T )
{
    T->ml->cacheNewSubscriptionMedia();
    ASSERT_TRUE( T->cbMock->waitForIdle() );

    auto idleChanges = T->cbMock->idleChanges();
    ASSERT_TRUE( ( idleChanges == std::vector<bool>{ false, true } ) );
}

static void RetryCancelledPass( CacheWorkerTests* T )
{
    auto s1 = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub1",
                                    "artwork", 0 );
    ASSERT_NON_NULL( s1 );
    auto s2 = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub2",
                                    "artwork", 0 );
    ASSERT_NON_NULL( s2 );

    auto older = addEpisode( T, *s1, "https://pod.ca/st/older.mp3", 1 );
    auto newest = addEpisode( T, *s1, "https://pod.ca/st/newest.mp3", 2 );
    auto other = addEpisode( T, *s2, "https://pod.ca/other/episode.mp3", 1 );

    T->cacher->setStatus( "https://pod.ca/st/older.mp3", CacheStatus::Cancelled );
    runCachePass( T );

    ASSERT_TRUE( isCached( T, *newest ) );
    ASSERT_FALSE( isCached( T, *older ) );
    ASSERT_FALSE( isCached( T, *other ) );

    T->cacher->setStatus( "https://pod.ca/st/older.mp3", CacheStatus::Success );
    runCachePass( T );

    ASSERT_TRUE( isCached( T, *newest ) );
    ASSERT_TRUE( isCached( T, *older ) );
    ASSERT_TRUE( isCached( T, *other ) );
}

static void RetryTimedOutEpisode( CacheWorkerTests* T )
{
    auto s1 = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub1",
                                    "artwork", 0 );
    ASSERT_NON_NULL( s1 );
    auto s2 = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub2",
                                    "artwork", 0 );
    ASSERT_NON_NULL( s2 );

    auto older = addEpisode( T, *s1, "https://pod.ca/st/older.mp3", 1 );
    auto newest = addEpisode( T, *s1, "https://pod.ca/st/newest.mp3", 2 );
    auto other = addEpisode( T, *s2, "https://pod.ca/other/episode.mp3", 1 );

    T->cacher->setStatus( "https://pod.ca/st/newest.mp3", CacheStatus::Timeout );
    runCachePass( T );

    ASSERT_FALSE( isCached( T, *newest ) );
    ASSERT_TRUE( isCached( T, *older ) );
    ASSERT_TRUE( isCached( T, *other ) );

    T->cacher->setStatus( "https://pod.ca/st/newest.mp3", CacheStatus::Success );
    runCachePass( T );

    ASSERT_TRUE( isCached( T, *newest ) );
    ASSERT_TRUE( isCached( T, *older ) );
}

static void CacheEpisodeLinkedDuringPass( CacheWorkerTests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub",
                                   "artwork", 0 );
    ASSERT_NON_NULL( s );

    auto older = addEpisode( T, *s, "https://pod.ca/st/older.mp3", 1 );
    std::shared_ptr<Media> linked;
    T->cacher->setOnCache( [T, &s, &linked]() {
        linked = addEpisode( T, *s, "https://pod.ca/st/linked.mp3", 2 );
    } );
    runCachePass( T );

    ASSERT_TRUE( isCached( T, *older ) );
    ASSERT_NON_NULL( linked );
    ASSERT_FALSE( isCached( T, *linked ) );

    runCachePass( T );

    ASSERT_TRUE( isCached( T, *linked ) );
    ASSERT_TRUE( isCached( T, *older ) );
}

static void KeepCachedFilesOnStart( CacheWorkerTests* T )
{
    auto cached = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/cached.mp3", -1 ) );
    ASSERT_NON_NULL( cached );
    auto mainFile = std::static_pointer_cast<File>( cached->mainFile() );
    auto cachedPath = T->ml->cachePath() + mainFile->cachedFileName();
    addCacheFile( T, cachedPath );
    ASSERT_TRUE( cached->cache( utils::file::toMrl( cachedPath ),
                                IFile::CacheType::Manual, 1 ) );

    auto missing = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/missing.mp3", -1 ) );
    ASSERT_NON_NULL( missing );
    mainFile = std::static_pointer_cast<File>( missing->mainFile() );
    auto missingPath = T->ml->cachePath() + mainFile->cachedFileName();
    ASSERT_TRUE( missing->cache( utils::file::toMrl( missingPath ),
                                 IFile::CacheType::Manual, 1 ) );

    auto stalePath = T->ml->cachePath() + "stale.mp3";
    addCacheFile( T, stalePath );

    runCachePass( T );

    ASSERT_TRUE( isCached( T, *cached ) );
    ASSERT_TRUE( fileExists( cachedPath ) );
    ASSERT_FALSE( isCached( T, *missing ) );
    ASSERT_FALSE( fileExists( stalePath ) );
}

static void KeepCacheOnRepeatedRequest( CacheWorkerTests* T )
{
    const std::string mrl = "https://pod.ca/st/manual.mp3";
    auto first = T->ml->addExternalMedia( mrl, -1 );
    ASSERT_NON_NULL( first );
    auto stale = T->ml->media( first->id() );
    auto file = std::static_pointer_cast<File>( stale->mainFile() );
    ASSERT_NON_NULL( file );
    auto path = T->ml->cachePath() + file->cachedFileName();

    ASSERT_TRUE( T->ml->cacheMedia( first ) );
    ASSERT_TRUE( T->cbMock->waitForIdle() );
    ASSERT_EQ( CacheStatus::Success, T->cbMock->cacheStatus() );
    ASSERT_TRUE( fileExists( path ) );

    T->cacher->setStatus( mrl, CacheStatus::Failed );
    T->cbMock->resetIdleChanges();
    ASSERT_TRUE( T->ml->cacheMedia( stale ) );
    ASSERT_TRUE( T->cbMock->waitForIdle() );
    ASSERT_EQ( CacheStatus::AlreadyCached, T->cbMock->cacheStatus() );
    ASSERT_TRUE( T->ml->media( first->id() )->isCached() );
    ASSERT_TRUE( fileExists( path ) );
}

int main( int ac, char** av )
{
    INIT_TESTS_C( CacheWorkerTests );

    ADD_TEST( SignalBusyOnStart );
    ADD_TEST( RetryCancelledPass );
    ADD_TEST( RetryTimedOutEpisode );
    ADD_TEST( CacheEpisodeLinkedDuringPass );
    ADD_TEST( KeepCachedFilesOnStart );
    ADD_TEST( KeepCacheOnRepeatedRequest );
    ADD_TEST( CacheFolderFromConfig );

    END_TESTS
}
