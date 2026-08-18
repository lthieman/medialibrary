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
#include "MediaLibrary.h"
#include "Subscription.h"
#include "SubscriptionEpisode.h"

static std::shared_ptr<Media> addEpisodeMedia( Tests* T )
{
    auto subscription = Subscription::create( T->ml.get(), IService::Type::Podcast,
                                              "collection", "artwork", 0 );
    ASSERT_NON_NULL( subscription );
    auto media = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "http://podcast.io/ep1.mp3", -1 ) );
    ASSERT_NON_NULL( media );
    auto episode = SubscriptionEpisode::create( T->ml.get(), media->id(),
                                                subscription->id(), 2, 12,
                                                "author", "<p>show notes</p>" );
    ASSERT_NON_NULL( episode );
    auto res = media->setSubscriptionEpisode( std::move( episode ) );
    ASSERT_TRUE( res );
    return media;
}

static void Create( Tests* T )
{
    auto media = addEpisodeMedia( T );
    ASSERT_EQ( IMedia::SubType::SubscriptionEpisode, media->subType() );
    ASSERT_NON_NULL( media->subscriptionEpisode() );
}

static void FetchFromMedia( Tests* T )
{
    auto media = addEpisodeMedia( T );

    /*
     * Refetch the media from the database to ensure we don't simply return the
     * cached instance
     */
    auto media2 = T->ml->media( media->id() );
    ASSERT_NON_NULL( media2 );
    ASSERT_EQ( IMedia::SubType::SubscriptionEpisode, media2->subType() );

    auto episode = media2->subscriptionEpisode();
    ASSERT_NON_NULL( episode );
    ASSERT_EQ( media->subscriptionEpisode()->id(), episode->id() );
    ASSERT_EQ( 2u, episode->seasonNumber() );
    ASSERT_EQ( 12u, episode->episodeNumber() );
    ASSERT_EQ( "author", episode->author() );
    ASSERT_EQ( "<p>show notes</p>", episode->showNotes() );
}

static void MultipleSubscriptions( Tests* T )
{
    auto media = std::static_pointer_cast<Media>(
                T->ml->addExternalMedia( "http://podcast.io/ep1.mp3", -1 ) );
    ASSERT_NON_NULL( media );
    auto s1 = Subscription::create( T->ml.get(), IService::Type::Podcast,
                                    "collection", "artwork", 0 );
    ASSERT_NON_NULL( s1 );
    auto s2 = Subscription::create( T->ml.get(), IService::Type::Podcast,
                                    "another collection", "artwork", 0 );
    ASSERT_NON_NULL( s2 );

    auto episode = SubscriptionEpisode::create( T->ml.get(), media->id(), s1->id(),
                                                2, 12, "author", "show notes" );
    ASSERT_NON_NULL( episode );
    auto episode2 = SubscriptionEpisode::create( T->ml.get(), media->id(), s2->id(),
                                                 1, 3, "another author",
                                                 "other show notes" );
    ASSERT_NON_NULL( episode2 );
    ASSERT_NE( episode->id(), episode2->id() );
}

static void NoEpisode( Tests* T )
{
    auto media = std::static_pointer_cast<Media>(
                T->ml->addMedia( "media.mp3", IMedia::Type::Audio ) );
    ASSERT_NON_NULL( media );
    ASSERT_EQ( IMedia::SubType::Unknown, media->subType() );
    ASSERT_EQ( nullptr, media->subscriptionEpisode() );
}

static void DeleteOnMediaDeletion( Tests* T )
{
    auto media = addEpisodeMedia( T );
    ASSERT_NON_NULL( SubscriptionEpisode::fromMedia( T->ml.get(), media->id() ) );

    T->ml->deleteMedia( media->id() );

    ASSERT_EQ( nullptr, SubscriptionEpisode::fromMedia( T->ml.get(), media->id() ) );
}

static void DeleteByMediaId( Tests* T )
{
    auto media = addEpisodeMedia( T );

    auto res = SubscriptionEpisode::deleteByMediaId( T->ml.get(), media->id() );
    ASSERT_TRUE( res );
    ASSERT_EQ( nullptr, SubscriptionEpisode::fromMedia( T->ml.get(), media->id() ) );
}

static void CheckDbModel( Tests* T )
{
    auto res = SubscriptionEpisode::checkDbModel( T->ml.get() );
    ASSERT_TRUE( res );
}

int main( int ac, char** av )
{
    INIT_TESTS( SubscriptionEpisode );

    ADD_TEST( Create );
    ADD_TEST( FetchFromMedia );
    ADD_TEST( MultipleSubscriptions );
    ADD_TEST( NoEpisode );
    ADD_TEST( DeleteOnMediaDeletion );
    ADD_TEST( DeleteByMediaId );
    ADD_TEST( CheckDbModel );

    END_TESTS;
}
