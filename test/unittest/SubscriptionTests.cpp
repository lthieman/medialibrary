/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright (C) 2022-2026 Hugo Beauzée-Luyssen, Videolabs, VideoLAN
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

#include "UnitTests.h"

#include "Subscription.h"
#include "Media.h"
#include "File.h"
#include "parser/Task.h"
#include "metadata_services/MetadataParser.h"

#include <algorithm>

namespace
{
class MetadataAnalyzerTester : public parser::MetadataAnalyzer
{
public:
    using parser::MetadataAnalyzer::initialize;
    using parser::MetadataAnalyzer::run;
};
}

static void Create( Tests* T )
{
    auto c = Subscription::create( T->ml.get(), IService::Type::Podcast, "collection",
                                   "artwork", 0 );
    ASSERT_NON_NULL( c );
    ASSERT_EQ( c->name(), "collection" );
    ASSERT_EQ( c->artworkMRL(), "artwork" );
    ASSERT_EQ( c->description(), "" );
    ASSERT_EQ( c->author(), "" );
    ASSERT_EQ( c->website(), "" );
    ASSERT_EQ( c->copyright(), "" );
    ASSERT_EQ( c->language(), "" );
}

static void FeedMetadata( Tests* T )
{
    Subscription::Metadata metadata{ "description", "author", "website",
                                     "copyright", "language" };
    auto c = Subscription::create( T->ml.get(), IService::Type::Podcast, "collection",
                                   "artwork", 0, std::move( metadata ) );
    ASSERT_NON_NULL( c );

    auto checkMetadata = []( const std::shared_ptr<Subscription>& s ) {
        ASSERT_EQ( s->description(), "description" );
        ASSERT_EQ( s->author(), "author" );
        ASSERT_EQ( s->website(), "website" );
        ASSERT_EQ( s->copyright(), "copyright" );
        ASSERT_EQ( s->language(), "language" );
    };
    checkMetadata( c );

    c = Subscription::fetch( T->ml.get(), c->id() );
    ASSERT_NON_NULL( c );
    checkMetadata( c );

    /* An incomplete refresh must not discard the metadata we already have */
    auto res = c->updateMetadata( Subscription::Metadata{} );
    ASSERT_TRUE( res );
    checkMetadata( c );

    res = c->updateMetadata( Subscription::Metadata{ "new description", "", "", "", "" } );
    ASSERT_TRUE( res );
    ASSERT_EQ( c->description(), "new description" );
    ASSERT_EQ( c->author(), "author" );

    c = Subscription::fetch( T->ml.get(), c->id() );
    ASSERT_NON_NULL( c );
    ASSERT_EQ( c->description(), "new description" );
    ASSERT_EQ( c->author(), "author" );
}

static void ListFromService( Tests* T )
{
    auto service = T->ml->service( IService::Type::Podcast );
    auto collectionQuery = service->subscriptions( nullptr );
    ASSERT_EQ( 0u, collectionQuery->count() );
    auto collections = collectionQuery->all();
    ASSERT_TRUE( collections.empty() );

    auto c = Subscription::create( T->ml.get(), IService::Type::Podcast, "Z collection",
                                   "artwork", 0 );
    ASSERT_NON_NULL( c );
    auto c2 = Subscription::create( T->ml.get(), IService::Type::Podcast, "A collection",
                                    "artwork", 0 );
    ASSERT_NON_NULL( c2 );

    collectionQuery = service->subscriptions( nullptr );
    ASSERT_EQ( 2u, collectionQuery->count() );
    collections = collectionQuery->all();
    ASSERT_EQ( 2u, collections.size() );

    ASSERT_EQ( c2->id(), collections[0]->id() );
    ASSERT_EQ( c->id(), collections[1]->id() );

    QueryParameters params{};
    params.desc = true;

    collectionQuery = service->subscriptions( &params );
    ASSERT_EQ( 2u, collectionQuery->count() );
    collections = collectionQuery->all();
    ASSERT_EQ( 2u, collections.size() );

    ASSERT_EQ( c->id(), collections[0]->id() );
    ASSERT_EQ( c2->id(), collections[1]->id() );
}

static void ListFromMedia( Tests* T )
{
    auto c =
        Subscription::create( T->ml.get(), IService::Type::Podcast, "A collection", "artwork", 0 );
    ASSERT_NON_NULL( c );

    auto m1 = std::static_pointer_cast<Media>(
        T->ml->addMedia( "file:///path/to/movie.mkv", IMedia::Type::Video ) );
    ASSERT_NON_NULL( m1 );

    auto res = m1->linkedSubscriptions( nullptr )->all();
    ASSERT_TRUE( res.empty() );

    c->addMedia( *m1 );

    res = m1->linkedSubscriptions( nullptr )->all();
    ASSERT_EQ( res.size(), 1u );
    ASSERT_EQ( res[0]->id(), c->id() );

    auto c2 =
        Subscription::create( T->ml.get(), IService::Type::Podcast, "Z collection", "artwork", 0 );
    ASSERT_NON_NULL( c2 );

    c2->addMedia( *m1 );
    res = m1->linkedSubscriptions( nullptr )->all();
    ASSERT_EQ( res.size(), 2u );
    ASSERT_EQ( res[0]->id(), c->id() );
    ASSERT_EQ( res[1]->id(), c2->id() );

    QueryParameters params{};
    params.desc = true;
    res = m1->linkedSubscriptions( &params )->all();
    ASSERT_EQ( res.size(), 2u );
    ASSERT_EQ( res[0]->id(), c2->id() );
    ASSERT_EQ( res[1]->id(), c->id() );

    c->removeMedia( m1->id() );
    c2->removeMedia( m1->id() );
    res = m1->linkedSubscriptions( nullptr )->all();
    ASSERT_TRUE( res.empty() );
}

static void ChildSubscriptions( Tests* T )
{
    auto c = Subscription::create( T->ml.get(), IService::Type::Podcast, "collection",
                                   "artwork", 0 );
    ASSERT_NON_NULL( c );
    auto scQuery = c->childSubscriptions( nullptr );
    ASSERT_EQ( 0u, scQuery->count() );
    auto sc = scQuery->all();
    ASSERT_EQ( 0u, sc.size() );

    auto sc1 = c->addChildSubscription( "Z", "https://child1.png" );
    ASSERT_NON_NULL( sc1 );
    auto sc2 = c->addChildSubscription( "A", "https://child2.jpg" );
    ASSERT_NON_NULL( sc2 );

    ASSERT_EQ( 2u, scQuery->count() );
    sc = scQuery->all();
    ASSERT_EQ( 2u, sc.size() );
    ASSERT_EQ( sc2->id(), sc[0]->id() );
    ASSERT_EQ( sc1->id(), sc[1]->id() );

    auto parent = sc1->parent();
    ASSERT_NON_NULL( parent );
    ASSERT_EQ( parent->id(), c->id() );
    parent = sc2->parent();
    ASSERT_NON_NULL( parent );
    ASSERT_EQ( parent->id(), c->id() );

    /* Ensure sub collections aren't listed as 1st level collections */
    auto service = T->ml->service( IService::Type::Podcast );
    auto collections = service->subscriptions( nullptr )->all();
    ASSERT_EQ( 1u, collections.size() );
    ASSERT_EQ( c->id(), collections[0]->id() );

    sc2 = Subscription::fetch( T->ml.get(), sc2->id() );
    ASSERT_NON_NULL( sc2 );

    /* Ensure that sub collections are removed with their parent */
    auto res = T->ml->removeSubscription( c->id() );
    ASSERT_TRUE( res );
    sc2 = Subscription::fetch( T->ml.get(), sc2->id() );
    ASSERT_EQ( nullptr, sc2 );
    sc1 = Subscription::fetch( T->ml.get(), sc1->id() );
    ASSERT_EQ( nullptr, sc1 );
}

static void ListMedia( Tests* T )
{
    auto c1 = Subscription::create( T->ml.get(), IService::Type::Podcast, "collection",
                                    "artwork", 0 );
    ASSERT_NON_NULL( c1 );
    auto m1 = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "http://youtu.be/media1", -1 ) );
    ASSERT_NON_NULL( m1 );
    auto m2 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "file:///path/to/movie.mkv", IMedia::Type::Video ) );
    ASSERT_NON_NULL( m2 );
    c1->addMedia( *m1 );
    c1->addMedia( *m2 );

    auto c2 = Subscription::create( T->ml.get(), IService::Type::Podcast, "another collection",
                                    "artwork", 0 );
    ASSERT_NON_NULL( c2 );
    auto m3 = T->ml->addExternalMedia( "http://podcast.io/something.mp3", -1 );
    ASSERT_NON_NULL( m3 );

    auto mediaQuery = c1->media( nullptr );
    ASSERT_EQ( 2u, mediaQuery->count() );
    auto media = mediaQuery->all();
    ASSERT_EQ( 2u, media.size() );
}

static void SearchMedia( Tests* T )
{
    auto c1 =
        Subscription::create( T->ml.get(), IService::Type::Podcast, "collection", "artwork", 0 );
    ASSERT_NON_NULL( c1 );
    auto m1 = std::static_pointer_cast<Media>( T->ml->addExternalMedia( "m1.mkv", -1 ) );
    ASSERT_NON_NULL( m1 );
    m1->setTitle( "title 1", true );

    auto m2 = std::static_pointer_cast<Media>( T->ml->addMedia( "m2.mkv", IMedia::Type::Video ) );
    ASSERT_NON_NULL( m2 );
    m2->setTitle( "title 2", true );

    c1->addMedia( *m1 );
    c1->addMedia( *m2 );

    auto c2 = Subscription::create( T->ml.get(), IService::Type::Podcast, "another collection",
                                    "artwork", 0 );
    ASSERT_NON_NULL( c2 );
    auto m3 = std::static_pointer_cast<Media>( T->ml->addExternalMedia( "m3.mp3", -1 ) );
    ASSERT_NON_NULL( m3 );
    m3->setTitle( "title 3", true );
    c2->addMedia( *m3 );

    auto r = c1->search( "1", nullptr )->all();
    ASSERT_EQ( 1u, r.size() );
    ASSERT_EQ( r[0]->fileName(), m1->fileName() );

    r = c1->search( "title", nullptr )->all();
    ASSERT_EQ( 2u, r.size() );
    ASSERT_EQ( r[0]->fileName(), m1->fileName() );
    ASSERT_EQ( r[1]->fileName(), m2->fileName() );

    r = c2->search( "title", nullptr )->all();
    ASSERT_EQ( 1u, r.size() );
    ASSERT_EQ( r[0]->fileName(), m3->fileName() );

    r = c2->search( "won't match", nullptr )->all();
    ASSERT_TRUE( r.empty() );
}

static void CheckDbModel( Tests* T )
{
    auto res = Subscription::checkDbModel( T->ml.get() );
    ASSERT_TRUE( res );
}

static void CachedSize( Tests* T )
{
    auto s1 = Subscription::create( T->ml.get(), IService::Type::Podcast, "collection",
                                    "artwork", 0 );
    ASSERT_EQ( s1->cachedSize(), 0u );

    ASSERT_NON_NULL( s1 );
    auto m1 = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "http://youtu.be/media1", -1 ) );
    ASSERT_NON_NULL( m1 );
    auto m2 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "file:///path/to/movie.mkv", IMedia::Type::Video ) );
    ASSERT_NON_NULL( m2 );
    auto m3 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "file:///path/to/episiode.mkv", IMedia::Type::Video ) );
    ASSERT_NON_NULL( m3 );

    /* Mock files have a default size of 321 */
    auto f1 = std::static_pointer_cast<File>( m1->mainFile() );
    ASSERT_NON_NULL( f1 );
    auto f2 = std::static_pointer_cast<File>( m2->mainFile() );
    ASSERT_NON_NULL( f2 );

    auto res = s1->addMedia( *m1 );
    ASSERT_TRUE( res );
    res = s1->addMedia( *m2 );
    ASSERT_TRUE( res );
    res = s1->addMedia( *m3 );
    ASSERT_TRUE( res );

    s1 = Subscription::fetch( T->ml.get(), s1->id() );
    ASSERT_EQ( s1->cachedSize(), 0u );

    /* Since media1 is external, it doesn't have a size, let's fix this */
    res = f1->updateFsInfo( 0, 123 );
    ASSERT_TRUE( res );

    res = m1->cache( utils::file::toMrl( T->ml->cachePath() + "media1.mkv" ),
                     IFile::CacheType::Manual, f1->size() );
    ASSERT_TRUE( res );

    s1 = Subscription::fetch( T->ml.get(), s1->id() );
    ASSERT_EQ( s1->cachedSize(), 123u );

    /* Ensure we reject caching a file without a size */
    res = f2->updateFsInfo( 0, 0 );
    ASSERT_TRUE( res );

    res = m2->cache( utils::file::toMrl( T->ml->cachePath() + "media2.mkv" ),
                     IFile::CacheType::Manual, f2->size() );
    ASSERT_FALSE( res );

    s1 = Subscription::fetch( T->ml.get(), s1->id() );
    ASSERT_EQ( s1->cachedSize(), 123u );

    res = f2->updateFsInfo( 0, 987 );
    ASSERT_TRUE( res );

    res = m2->cache( utils::file::toMrl( T->ml->cachePath() + "media2.mkv" ),
                     IFile::CacheType::Manual, f2->size() );
    ASSERT_TRUE( res );

    s1 = Subscription::fetch( T->ml.get(), s1->id() );
    ASSERT_EQ( s1->cachedSize(), 123u + 987u );

    res = s1->removeMedia( m1->id() );
    ASSERT_TRUE( res );

    s1 = Subscription::fetch( T->ml.get(), s1->id() );
    ASSERT_EQ( s1->cachedSize(), 987u );

    T->ml->deleteMedia( m2->id() );
    s1 = Subscription::fetch( T->ml.get(), s1->id() );
    ASSERT_EQ( s1->cachedSize(), 0u );

    /* Ensure everything works fine when removing an uncached media */
    res = s1->removeMedia( m3->id() );
    ASSERT_TRUE( res );

    s1 = Subscription::fetch( T->ml.get(), s1->id() );
    ASSERT_EQ( s1->cachedSize(), 0u );
}

static void FetchUncached( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "collection",
                                   "artwork", 0 );
    ASSERT_NON_NULL( s );

    auto m1 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "file:///path/to.mkv", Media::Type::Video ) );
    auto m2 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "file:///path/to.avi", Media::Type::Video ) );
    auto m3 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "file:///path/to.asf", Media::Type::Video ) );
    ASSERT_NON_NULL( m1 );
    ASSERT_NON_NULL( m2 );
    ASSERT_NON_NULL( m3 );

    s->addMedia( *m1 );
    s->addMedia( *m2 );

    // Cache m3 but don't add it to the collection
    auto res = m3->cache( utils::file::toMrl( T->ml->cachePath() + "irrelevant.mkv" ),
                          IFile::CacheType::Manual, 1 );
    ASSERT_TRUE( res );

    auto uncached = s->uncachedMedia( false );
    ASSERT_EQ( 2u, uncached.size() );

    res = m1->cache( utils::file::toMrl( T->ml->cachePath() + "cache.mkv" ),
                     IFile::CacheType::Manual, 1 );
    ASSERT_TRUE( res );

    uncached = s->uncachedMedia( false );
    ASSERT_EQ( 1u, uncached.size() );
    ASSERT_EQ( m2->id(), uncached[0]->id() );

    res = m1->removeCached();
    ASSERT_TRUE( res );

    uncached = s->uncachedMedia( false );
    ASSERT_EQ( 2u, uncached.size() );
}

static void FetchUncachedAmongNewest( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub",
                                   "artwork", 0 );
    ASSERT_NON_NULL( s );

    auto oldest = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/oldest.mp3", -1 ) );
    ASSERT_NON_NULL( oldest );
    auto older = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/older.mp3", -1 ) );
    ASSERT_NON_NULL( older );
    auto newest = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/newest.mp3", -1 ) );
    ASSERT_NON_NULL( newest );

    ASSERT_TRUE( oldest->setReleaseDate( 1 ) );
    ASSERT_TRUE( older->setReleaseDate( 2 ) );
    ASSERT_TRUE( newest->setReleaseDate( 3 ) );

    ASSERT_TRUE( s->addMedia( *oldest ) );
    ASSERT_TRUE( s->addMedia( *older ) );
    ASSERT_TRUE( s->addMedia( *newest ) );

    ASSERT_TRUE( newest->cache( utils::file::toMrl( T->ml->cachePath() + "newest.mp3" ),
                                IFile::CacheType::Automatic, 1 ) );

    auto uncached = s->uncachedMedia( true );
    ASSERT_EQ( 1u, uncached.size() );
    ASSERT_EQ( older->id(), uncached[0]->id() );
}

static void MaxCachedMedia( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "collection",
                                   "artwork", 0 );
    ASSERT_NON_NULL( s );

    ASSERT_EQ( -1, s->maxCachedMedia() );

    auto res = s->setMaxCachedMedia( 123 );
    ASSERT_TRUE( res );

    ASSERT_EQ( 123, s->maxCachedMedia() );

    s = Subscription::fetch( T->ml.get(), s->id() );
    ASSERT_EQ( 123, s->maxCachedMedia() );

    res = s->setMaxCachedMedia( -123 );
    ASSERT_TRUE( res );
    ASSERT_EQ( -1, s->maxCachedMedia() );

    s = Subscription::fetch( T->ml.get(), s->id() );
    ASSERT_EQ( -1, s->maxCachedMedia() );
}

static void MaxCachedSize( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "collection",
                                    "artwork", 0 );
    ASSERT_NON_NULL( s );

    ASSERT_EQ( -1, s->maxCacheSize() );

    auto res = s->setMaxCacheSize( 123 );
    ASSERT_TRUE( res );

    ASSERT_EQ( 123, s->maxCacheSize() );

    s = Subscription::fetch( T->ml.get(), s->id() );
    ASSERT_EQ( 123, s->maxCacheSize() );

    res = s->setMaxCacheSize( -123 );
    ASSERT_TRUE( res );
    ASSERT_EQ( -1, s->maxCacheSize() );

    s = Subscription::fetch( T->ml.get(), s->id() );
    ASSERT_EQ( -1, s->maxCacheSize() );
}

static void NewMediaNotify( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "collection",
                                   "artwork", 0 );
    ASSERT_NON_NULL( s );

    ASSERT_EQ( -1, s->newMediaNotification() );

    auto res = s->setNewMediaNotification( 124 );
    ASSERT_TRUE( res );
    ASSERT_EQ( 1, s->newMediaNotification() );

    s = Subscription::fetch( T->ml.get(), s->id() );
    ASSERT_EQ( 1, s->newMediaNotification() );

    res = s->setNewMediaNotification( 0 );
    ASSERT_TRUE( res );
    ASSERT_EQ( 0, s->newMediaNotification() );

    s = Subscription::fetch( T->ml.get(), s->id() );
    ASSERT_EQ( 0, s->newMediaNotification() );

    res = s->setNewMediaNotification( -123 );
    ASSERT_TRUE( res );
    ASSERT_EQ( -1, s->newMediaNotification() );

    s = Subscription::fetch( T->ml.get(), s->id() );
    ASSERT_EQ( -1, s->newMediaNotification() );
}

static void NbMedia( Tests* T )
{
    auto m1 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "http://pod.ca/st/episode1.mp3", IMedia::Type::Audio ) );
    auto m2 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "http://pod.ca/st/episode2.mp3", IMedia::Type::Audio ) );
    ASSERT_NON_NULL( m1 );
    ASSERT_NON_NULL( m2 );

    auto sub = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub",
                                     "artwork", 0 );
    ASSERT_NON_NULL( sub );
    ASSERT_EQ( 0u, sub->nbUnplayedMedia() );
    ASSERT_EQ( 0u, sub->nbMedia() );

    // Add a simple unplayed media
    auto res = sub->addMedia( *m1 );
    ASSERT_TRUE( res );
    ASSERT_EQ( 1u, sub->nbUnplayedMedia() );
    ASSERT_EQ( 1u, sub->nbMedia() );
    sub = Subscription::fetch( T->ml.get(), sub->id() );
    ASSERT_EQ( 1u, sub->nbUnplayedMedia() );
    ASSERT_EQ( 1u, sub->nbMedia() );

    // Add an already played media and remove it
    res = m2->markAsPlayed();
    ASSERT_TRUE( res );
    res = sub->addMedia( *m2 );
    ASSERT_TRUE( res );
    ASSERT_EQ( 1u, sub->nbUnplayedMedia() );
    ASSERT_EQ( 2u, sub->nbMedia() );
    sub = Subscription::fetch( T->ml.get(), sub->id() );
    ASSERT_EQ( 1u, sub->nbUnplayedMedia() );
    ASSERT_EQ( 2u, sub->nbMedia() );

    res = sub->removeMedia( m2->id() );
    ASSERT_TRUE( res );
    ASSERT_EQ( 1u, sub->nbMedia() );

    res = m2->removeFromHistory();
    ASSERT_TRUE( res );

    // Now insert it as unplayed
    res = sub->addMedia( *m2 );
    ASSERT_TRUE( res );
    ASSERT_EQ( 2u, sub->nbUnplayedMedia() );
    ASSERT_EQ( 2u, sub->nbMedia() );
    sub = Subscription::fetch( T->ml.get(), sub->id() );
    ASSERT_EQ( 2u, sub->nbUnplayedMedia() );
    ASSERT_EQ( 2u, sub->nbMedia() );

    // Check that updating the media play_count update the subscription
    res = m1->markAsPlayed();
    ASSERT_TRUE( res );

    sub = Subscription::fetch( T->ml.get(), sub->id() );
    ASSERT_EQ( 1u, sub->nbUnplayedMedia() );
    ASSERT_EQ( 2u, sub->nbMedia() );

    res = m1->removeFromHistory();
    ASSERT_TRUE( res );

    sub = Subscription::fetch( T->ml.get(), sub->id() );
    ASSERT_EQ( 2u, sub->nbUnplayedMedia() );
    ASSERT_EQ( 2u, sub->nbMedia() );

    res = Media::destroy( T->ml.get(), m1->id() );
    ASSERT_TRUE( res );

    sub = Subscription::fetch( T->ml.get(), sub->id() );
    ASSERT_EQ( 1u, sub->nbUnplayedMedia() );
    ASSERT_EQ( 1u, sub->nbMedia() );

    res = sub->removeMedia( m2->id() );
    ASSERT_TRUE( res );

    sub = Subscription::fetch( T->ml.get(), sub->id() );
    ASSERT_EQ( 0u, sub->nbUnplayedMedia() );
    ASSERT_EQ( 0u, sub->nbMedia() );
}

static void SearchAllMedia( Tests* T )
{
    auto m1 = std::static_pointer_cast<Media>(
        T->ml->addMedia( "http://pod.ca/st/episode1.mp3", IMedia::Type::Audio ) );
    auto m2 = std::static_pointer_cast<Media>(
        T->ml->addMedia( "http://pod.ca/st/episode2.mp3", IMedia::Type::Audio ) );
    ASSERT_NON_NULL( m1 );
    ASSERT_NON_NULL( m2 );

    auto sub = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub", "artwork", 0 );
    ASSERT_NON_NULL( sub );
    auto sub2 = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub2", "artwork", 0 );
    ASSERT_NON_NULL( sub );

    auto res = T->ml->searchSubscriptionMedia( "epi" )->all();
    ASSERT_TRUE( res.empty() );

    sub->addMedia( *m1 );
    sub->addMedia( *m2 );

    res = T->ml->searchSubscriptionMedia( "epi" )->all();
    ASSERT_EQ( res.size(), 2u );
    ASSERT_EQ( res[0]->id(), m1->id() );
    ASSERT_EQ( res[1]->id(), m2->id() );
}

static void Mrl( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub", "artwork", 0 );
    ASSERT_NON_NULL( s );
    ASSERT_EQ( s->mrl(), "" );

    auto f = File::createFromSubscription( T->ml.get(), "https://pod.ca/st/feed.xml", s->id() );
    ASSERT_NON_NULL( f );
    ASSERT_EQ( s->mrl(), "https://pod.ca/st/feed.xml" );

    s = Subscription::fetch( T->ml.get(), s->id() );
    ASSERT_NON_NULL( s );
    ASSERT_EQ( s->mrl(), "https://pod.ca/st/feed.xml" );
}

static void EvictableMedia( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub", "artwork", 0 );
    ASSERT_NON_NULL( s );

    auto playedUncached = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/played.mp3", -1 ) );
    ASSERT_NON_NULL( playedUncached );
    auto autoCached = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/auto.mp3", -1 ) );
    ASSERT_NON_NULL( autoCached );
    auto manualUnplayed = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/manual.mp3", -1 ) );
    ASSERT_NON_NULL( manualUnplayed );
    auto manualPlayed = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/manual_played.mp3", -1 ) );
    ASSERT_NON_NULL( manualPlayed );

    ASSERT_TRUE( s->addMedia( *playedUncached ) );
    ASSERT_TRUE( s->addMedia( *autoCached ) );
    ASSERT_TRUE( s->addMedia( *manualUnplayed ) );
    ASSERT_TRUE( s->addMedia( *manualPlayed ) );

    ASSERT_TRUE( playedUncached->setPlayCount( 1 ) );
    ASSERT_TRUE( manualPlayed->setPlayCount( 1 ) );

    ASSERT_TRUE( autoCached->cache( utils::file::toMrl( T->ml->cachePath() + "auto.mp3" ),
                                    IFile::CacheType::Automatic, 1 ) );
    ASSERT_TRUE( manualUnplayed->cache( utils::file::toMrl( T->ml->cachePath() + "manual.mp3" ),
                                        IFile::CacheType::Manual, 1 ) );
    ASSERT_TRUE( manualPlayed->cache( utils::file::toMrl( T->ml->cachePath() + "manual_played.mp3" ),
                                      IFile::CacheType::Manual, 1 ) );

    auto evictable = s->cachedMedia( true )->all();
    ASSERT_EQ( 2u, evictable.size() );
    ASSERT_EQ( manualPlayed->id(), evictable[0]->id() );
    ASSERT_EQ( autoCached->id(), evictable[1]->id() );
}

static void RefreshAlreadyScheduled( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub", "artwork", 0 );
    ASSERT_NON_NULL( s );
    auto f = File::createFromSubscription( T->ml.get(), "https://pod.ca/st/feed.xml", s->id() );
    ASSERT_NON_NULL( f );

    s->refresh();
    auto tasks = parser::Task::fetchUncompleted( T->ml.get() );
    ASSERT_EQ( 1u, tasks.size() );
    auto taskId = tasks[0]->id();

    ASSERT_TRUE( s->refresh() );
    tasks = parser::Task::fetchUncompleted( T->ml.get() );
    ASSERT_EQ( 1u, tasks.size() );
    ASSERT_EQ( taskId, tasks[0]->id() );
}

static void RefreshStaleTask( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub", "artwork", 0 );
    ASSERT_NON_NULL( s );
    auto f = File::createFromSubscription( T->ml.get(), "https://pod.ca/st/feed.xml", s->id() );
    ASSERT_NON_NULL( f );

    s->refresh();
    ASSERT_EQ( 1u, T->ml->countNbTasks() );

    const std::string exhaustReq = "UPDATE " + parser::Task::Table::Name +
            " SET attempts_left = 0";
    auto res = sqlite::Tools::executeUpdate( T->ml->getConn(), exhaustReq );
    ASSERT_TRUE( res );
    ASSERT_EQ( 0u, parser::Task::fetchUncompleted( T->ml.get() ).size() );

    s->refresh();
    ASSERT_EQ( 1u, T->ml->countNbTasks() );
    ASSERT_EQ( 1u, parser::Task::fetchUncompleted( T->ml.get() ).size() );

    const std::string completeReq = "UPDATE " + parser::Task::Table::Name +
            " SET step = ?";
    res = sqlite::Tools::executeUpdate( T->ml->getConn(), completeReq,
                                        parser::Step::Completed );
    ASSERT_TRUE( res );
    ASSERT_EQ( 0u, parser::Task::fetchUncompleted( T->ml.get() ).size() );

    s->refresh();
    ASSERT_EQ( 1u, T->ml->countNbTasks() );
    ASSERT_EQ( 1u, parser::Task::fetchUncompleted( T->ml.get() ).size() );
}

static void RefreshKeepsEpisodes( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub", "artwork", 0 );
    ASSERT_NON_NULL( s );
    auto f = File::createFromSubscription( T->ml.get(), "https://pod.ca/st/feed.xml", s->id() );
    ASSERT_NON_NULL( f );

    auto current = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/current.mp3", -1 ) );
    ASSERT_NON_NULL( current );
    auto dropped = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/dropped.mp3", -1 ) );
    ASSERT_NON_NULL( dropped );
    auto inProgress = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/in_progress.mp3", -1 ) );
    ASSERT_NON_NULL( inProgress );
    auto cached = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/cached.mp3", -1 ) );
    ASSERT_NON_NULL( cached );

    ASSERT_TRUE( s->addMedia( *current ) );
    ASSERT_TRUE( s->addMedia( *dropped ) );
    ASSERT_TRUE( s->addMedia( *inProgress ) );
    ASSERT_TRUE( s->addMedia( *cached ) );

    ASSERT_EQ( IMedia::ProgressResult::AsIs, inProgress->setLastPosition( 0.5f ) );
    auto cachedFile = std::static_pointer_cast<File>( cached->mainFile() );
    ASSERT_NON_NULL( cachedFile );
    ASSERT_TRUE( cachedFile->updateFsInfo( 0, 123 ) );
    ASSERT_TRUE( cached->cache( utils::file::toMrl( T->ml->cachePath() + "cached.mp3" ),
                                IFile::CacheType::Manual, cachedFile->size() ) );

    auto task = parser::Task::createRefreshTask( T->ml.get(), f );
    ASSERT_NON_NULL( task );
    task->createLinkedItem( "https://pod.ca/st/current.mp3", IFile::Type::Main, 0 );
    task->createLinkedItem( "https://pod.ca/st/new.mp3", IFile::Type::Main, 1 );

    MetadataAnalyzerTester analyzer;
    ASSERT_TRUE( analyzer.initialize( T->ml.get() ) );
    ASSERT_EQ( parser::Status::Completed, analyzer.run( *task ) );

    s = Subscription::fetch( T->ml.get(), s->id() );
    ASSERT_NON_NULL( s );
    ASSERT_EQ( 3u, s->nbMedia() );
    auto media = s->media( nullptr )->all();
    ASSERT_EQ( 3u, media.size() );
    auto contains = [&media]( int64_t mediaId ) {
        return std::any_of( cbegin( media ), cend( media ),
                            [mediaId]( const MediaPtr& m ) {
            return m->id() == mediaId;
        } );
    };
    ASSERT_TRUE( contains( current->id() ) );
    ASSERT_TRUE( contains( inProgress->id() ) );
    ASSERT_TRUE( contains( cached->id() ) );
}

static void RefreshOnlyLinksNewEpisodes( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub", "artwork", 0 );
    ASSERT_NON_NULL( s );
    auto f = File::createFromSubscription( T->ml.get(), "https://pod.ca/st/feed.xml", s->id() );
    ASSERT_NON_NULL( f );

    auto current = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/current.mp3", -1 ) );
    ASSERT_NON_NULL( current );
    ASSERT_TRUE( s->addMedia( *current ) );

    auto task = parser::Task::createRefreshTask( T->ml.get(), f );
    ASSERT_NON_NULL( task );
    task->createLinkedItem( "https://pod.ca/st/current.mp3", IFile::Type::Main, 0 );
    task->createLinkedItem( "https://pod.ca/st/new.mp3", IFile::Type::Main, 1 );

    MetadataAnalyzerTester analyzer;
    ASSERT_TRUE( analyzer.initialize( T->ml.get() ) );
    ASSERT_EQ( parser::Status::Completed, analyzer.run( *task ) );

    std::vector<std::string> linkedMrls;
    for ( const auto& t : parser::Task::fetchUncompleted( T->ml.get() ) )
    {
        if ( t->linkType() == parser::IItem::LinkType::Subscription )
            linkedMrls.push_back( t->mrl() );
    }
    ASSERT_EQ( 1u, linkedMrls.size() );
    ASSERT_EQ( "https://pod.ca/st/new.mp3", linkedMrls[0] );
}

static void RefreshUpdatesEpisodeMetadata( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub", "artwork", 0 );
    ASSERT_NON_NULL( s );
    auto f = File::createFromSubscription( T->ml.get(), "https://pod.ca/st/feed.xml", s->id() );
    ASSERT_NON_NULL( f );

    auto episode = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/episode.mp3", -1 ) );
    ASSERT_NON_NULL( episode );
    ASSERT_TRUE( episode->setTitle( "old title", false ) );
    ASSERT_TRUE( episode->setDescription( "old description" ) );
    ASSERT_TRUE( s->addMedia( *episode ) );

    auto renamed = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/renamed.mp3", -1 ) );
    ASSERT_NON_NULL( renamed );
    ASSERT_TRUE( renamed->setTitle( "user title", true ) );
    ASSERT_TRUE( s->addMedia( *renamed ) );

    auto task = parser::Task::createRefreshTask( T->ml.get(), f );
    ASSERT_NON_NULL( task );
    auto& episodeItem = task->createLinkedItem( "https://pod.ca/st/episode.mp3",
                                                IFile::Type::Main, 0 );
    episodeItem.setMeta( parser::IItem::Metadata::Title, "new title" );
    episodeItem.setMeta( parser::IItem::Metadata::Description, "new description" );
    auto& renamedItem = task->createLinkedItem( "https://pod.ca/st/renamed.mp3",
                                                IFile::Type::Main, 1 );
    renamedItem.setMeta( parser::IItem::Metadata::Title, "feed title" );

    MetadataAnalyzerTester analyzer;
    ASSERT_TRUE( analyzer.initialize( T->ml.get() ) );
    ASSERT_EQ( parser::Status::Completed, analyzer.run( *task ) );

    auto m = T->ml->media( episode->id() );
    ASSERT_NON_NULL( m );
    ASSERT_EQ( "new title", m->title() );
    ASSERT_EQ( "new description", m->description() );

    m = T->ml->media( renamed->id() );
    ASSERT_NON_NULL( m );
    ASSERT_EQ( "user title", m->title() );
}

static void RefreshRepublishedEpisode( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub", "artwork", 0 );
    ASSERT_NON_NULL( s );
    ASSERT_TRUE( s->setMaxCachedMedia( 3 ) );
    auto f = File::createFromSubscription( T->ml.get(), "https://pod.ca/st/feed.xml", s->id() );
    ASSERT_NON_NULL( f );

    auto rerun = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/rerun.mp3", -1 ) );
    ASSERT_NON_NULL( rerun );
    auto unchanged = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/unchanged.mp3", -1 ) );
    ASSERT_NON_NULL( unchanged );
    auto backdated = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/backdated.mp3", -1 ) );
    ASSERT_NON_NULL( backdated );

    ASSERT_TRUE( rerun->setReleaseDate( 1789663200 ) );
    ASSERT_TRUE( unchanged->setReleaseDate( 1791996000 ) );
    ASSERT_TRUE( backdated->setReleaseDate( 1792168800 ) );

    ASSERT_TRUE( s->addMedia( *rerun ) );
    ASSERT_TRUE( s->addMedia( *unchanged ) );
    ASSERT_TRUE( s->addMedia( *backdated ) );
    ASSERT_TRUE( s->markCacheAsHandled( *rerun ) );
    ASSERT_TRUE( s->markCacheAsHandled( *unchanged ) );
    ASSERT_TRUE( s->markCacheAsHandled( *backdated ) );
    ASSERT_TRUE( rerun->cache( utils::file::toMrl( T->ml->cachePath() + "rerun.mp3" ),
                               IFile::CacheType::Automatic, 1 ) );
    ASSERT_TRUE( unchanged->cache( utils::file::toMrl( T->ml->cachePath() + "unchanged.mp3" ),
                                   IFile::CacheType::Automatic, 1 ) );
    ASSERT_EQ( 0u, s->uncachedMedia( true ).size() );
    ASSERT_TRUE( rerun->markAsPlayed() );
    ASSERT_TRUE( unchanged->markAsPlayed() );

    auto task = parser::Task::createRefreshTask( T->ml.get(), f );
    ASSERT_NON_NULL( task );
    auto& rerunItem = task->createLinkedItem( "https://pod.ca/st/rerun.mp3",
                                              IFile::Type::Main, 0 );
    rerunItem.setMeta( parser::IItem::Metadata::Date, "Sun, 18 Oct 2026 18:40:00 +0200" );
    rerunItem.setDuration( 1800000 );
    auto& unchangedItem = task->createLinkedItem( "https://pod.ca/st/unchanged.mp3",
                                                  IFile::Type::Main, 1 );
    unchangedItem.setMeta( parser::IItem::Metadata::Date, "Wed, 14 Oct 2026 18:40:00 +0200" );
    unchangedItem.setDuration( 1800000 );
    auto& backdatedItem = task->createLinkedItem( "https://pod.ca/st/backdated.mp3",
                                                  IFile::Type::Main, 2 );
    backdatedItem.setMeta( parser::IItem::Metadata::Date, "Thu, 15 Oct 2026 18:40:00 +0200" );

    MetadataAnalyzerTester analyzer;
    ASSERT_TRUE( analyzer.initialize( T->ml.get() ) );
    ASSERT_EQ( parser::Status::Completed, analyzer.run( *task ) );

    auto m = T->ml->media( rerun->id() );
    ASSERT_NON_NULL( m );
    ASSERT_EQ( 1792341600, m->releaseDate() );
    ASSERT_EQ( 1800000, m->duration() );
    ASSERT_EQ( 0u, m->playCount() );
    ASSERT_EQ( 0, m->lastPlayedDate() );
    ASSERT_FALSE( m->isCached() );
    m = T->ml->media( unchanged->id() );
    ASSERT_NON_NULL( m );
    ASSERT_EQ( 1791996000, m->releaseDate() );
    ASSERT_EQ( -1, m->duration() );
    ASSERT_EQ( 1u, m->playCount() );
    ASSERT_TRUE( m->isCached() );
    m = T->ml->media( backdated->id() );
    ASSERT_NON_NULL( m );
    ASSERT_EQ( 1792168800, m->releaseDate() );

    s = Subscription::fetch( T->ml.get(), s->id() );
    ASSERT_NON_NULL( s );
    ASSERT_EQ( 2u, s->nbUnplayedMedia() );
    auto uncached = s->uncachedMedia( true );
    ASSERT_EQ( 1u, uncached.size() );
    ASSERT_EQ( rerun->id(), uncached[0]->id() );
}

static void RemoveMediaIfStaleKeepsMediaWithProgress( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub", "artwork", 0 );
    ASSERT_NON_NULL( s );
    auto m = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/ep.mp3", -1 ) );
    ASSERT_NON_NULL( m );
    ASSERT_TRUE( s->addMedia( *m ) );

    ASSERT_EQ( IMedia::ProgressResult::AsIs, m->setLastPosition( 0.5f ) );
    ASSERT_TRUE( s->removeMediaIfStale( m->id() ) );

    ASSERT_EQ( 1u, s->mediaIds().count( m->id() ) );
    s = Subscription::fetch( T->ml.get(), s->id() );
    ASSERT_NON_NULL( s );
    ASSERT_EQ( 1u, s->nbMedia() );
}

static void RemoveMediaIfStaleKeepsCachedMedia( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub", "artwork", 0 );
    ASSERT_NON_NULL( s );
    auto m = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/ep.mp3", -1 ) );
    ASSERT_NON_NULL( m );
    ASSERT_TRUE( s->addMedia( *m ) );

    ASSERT_TRUE( m->cache( utils::file::toMrl( T->ml->cachePath() + "ep.mp3" ),
                           IFile::CacheType::Manual, 123 ) );
    ASSERT_TRUE( s->removeMediaIfStale( m->id() ) );

    ASSERT_EQ( 1u, s->mediaIds().count( m->id() ) );
    s = Subscription::fetch( T->ml.get(), s->id() );
    ASSERT_NON_NULL( s );
    ASSERT_EQ( 1u, s->nbMedia() );
}

static void RemoveStaleMediaUpdatesCounters( Tests* T )
{
    auto s = Subscription::create( T->ml.get(), IService::Type::Podcast, "sub", "artwork", 0 );
    ASSERT_NON_NULL( s );
    auto current = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/current.mp3", -1 ) );
    ASSERT_NON_NULL( current );
    auto stale = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "https://pod.ca/st/stale.mp3", -1 ) );
    ASSERT_NON_NULL( stale );
    ASSERT_TRUE( s->addMedia( *current ) );
    ASSERT_TRUE( s->addMedia( *stale ) );
    ASSERT_EQ( 2u, s->nbMedia() );
    ASSERT_EQ( 2u, s->nbUnplayedMedia() );

    ASSERT_TRUE( s->removeStaleMedia( { current->id() } ) );

    ASSERT_EQ( 1u, s->nbMedia() );
    ASSERT_EQ( 1u, s->nbUnplayedMedia() );
    auto ids = s->mediaIds();
    ASSERT_EQ( 1u, ids.size() );
    ASSERT_EQ( 1u, ids.count( current->id() ) );
    s = Subscription::fetch( T->ml.get(), s->id() );
    ASSERT_NON_NULL( s );
    ASSERT_EQ( 1u, s->nbMedia() );
    ASSERT_EQ( 1u, s->nbUnplayedMedia() );
}

int main( int ac, char** av )
{
    INIT_TESTS( Subscription )

    ADD_TEST( Create );
    ADD_TEST( FeedMetadata );
    ADD_TEST( ListFromService );
    ADD_TEST( ListFromMedia );
    ADD_TEST( ChildSubscriptions );
    ADD_TEST( ListMedia );
    ADD_TEST( SearchMedia );
    ADD_TEST( CheckDbModel );
    ADD_TEST( CachedSize );
    ADD_TEST( FetchUncached );
    ADD_TEST( FetchUncachedAmongNewest );
    ADD_TEST( MaxCachedMedia );
    ADD_TEST( MaxCachedSize );
    ADD_TEST( NewMediaNotify );
    ADD_TEST( NbMedia );
    ADD_TEST( SearchAllMedia );
    ADD_TEST( Mrl );
    ADD_TEST( EvictableMedia );
    ADD_TEST( RefreshAlreadyScheduled );
    ADD_TEST( RefreshStaleTask );
    ADD_TEST( RefreshKeepsEpisodes );
    ADD_TEST( RefreshOnlyLinksNewEpisodes );
    ADD_TEST( RemoveMediaIfStaleKeepsMediaWithProgress );
    ADD_TEST( RemoveMediaIfStaleKeepsCachedMedia );
    ADD_TEST( RemoveStaleMediaUpdatesCounters );
    ADD_TEST( RefreshUpdatesEpisodeMetadata );
    ADD_TEST( RefreshRepublishedEpisode );

    END_TESTS
}
