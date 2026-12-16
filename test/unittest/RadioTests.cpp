/*****************************************************************************
 * Media Library - LJT-Classical radio mode tests
 *****************************************************************************
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "UnitTests.h"

#include "Composer.h"
#include "Media.h"
#include "Radio.h"
#include "Work.h"

struct RadioTests : public Tests
{
    std::shared_ptr<Media> m;
    std::shared_ptr<Work> w;

    virtual void TestSpecificSetup() override
    {
        m = std::static_pointer_cast<Media>(
                    ml->addMedia( "track.mp3", IMedia::Type::Audio ) );
        auto c = Composer::create( ml.get(), "composer" );
        w = Work::create( ml.get(), c->id(), "Symphony No. 5" );
        ASSERT_NON_NULL( w );
        ASSERT_TRUE( m->setWork( w->id() ) );
    }
};

static void CheckDbModel( RadioTests* T )
{
    ASSERT_TRUE( PlayEvent::checkDbModel( T->ml.get() ) );
    ASSERT_TRUE( Station::checkDbModel( T->ml.get() ) );
}

static void RecordAndList( RadioTests* T )
{
    ASSERT_TRUE( T->ml->recordPlayEvent( T->m->id(), T->w->id(), 0,
                                         PlayEventAction::Skipped, 0.05f ) );
    ASSERT_TRUE( T->ml->recordPlayEvent( T->m->id(), T->w->id(), 0,
                                         PlayEventAction::Finished, 1.f ) );

    auto events = T->ml->playEventsForWork( T->w->id(), 10 );
    ASSERT_EQ( 2u, events.size() );
    /* Most recent first */
    ASSERT_EQ( PlayEventAction::Finished, events[0].action );
    ASSERT_EQ( PlayEventAction::Skipped, events[1].action );
    ASSERT_EQ( T->m->id(), events[0].mediaId );
    ASSERT_EQ( T->w->id(), events[0].workId );
    ASSERT_EQ( 0, events[0].stationId );
    ASSERT_NE( 0, events[0].timestamp );
    ASSERT_TRUE( events[0].localHour < 24 );
    ASSERT_TRUE( events[0].weekday < 7 );
    ASSERT_TRUE( events[0].month >= 1 && events[0].month <= 12 );
    ASSERT_EQ( 1.f, events[0].fraction );
    ASSERT_TRUE( events[1].fraction > 0.049f && events[1].fraction < 0.051f );

    ASSERT_EQ( 2u, T->ml->playEventsForMedia( T->m->id(), 10 ).size() );
    ASSERT_EQ( 1u, T->ml->playEventsForMedia( T->m->id(), 1 ).size() );
    ASSERT_EQ( 0u, T->ml->playEventsForWork( 9999, 10 ).size() );
}

static void AllEventsOldestFirst( RadioTests* T )
{
    ASSERT_EQ( 0u, T->ml->allPlayEvents().size() );
    ASSERT_TRUE( T->ml->recordPlayEvent( T->m->id(), T->w->id(), 0,
                                         PlayEventAction::Skipped, 0.05f ) );
    ASSERT_TRUE( T->ml->recordPlayEvent( T->m->id(), 0, 0,
                                         PlayEventAction::Finished, 1.f ) );
    auto all = T->ml->allPlayEvents();
    ASSERT_EQ( 2u, all.size() );
    ASSERT_EQ( PlayEventAction::Skipped, all[0].action );
    ASSERT_EQ( PlayEventAction::Finished, all[1].action );
    ASSERT_TRUE( all[0].id < all[1].id );
}

static PlayEventImport importRow( int64_t ts, PlayEventAction a, std::string work,
                                  std::string media )
{
    PlayEventImport r;
    r.event.timestamp = ts;
    r.event.localHour = 20;
    r.event.weekday = 6;
    r.event.month = 12;
    r.event.action = a;
    r.event.fraction = 0.5f;
    r.event.workTitle = std::move( work );
    r.event.mediaTitle = std::move( media );
    return r;
}

static void ImportEvents( RadioTests* T )
{
    std::vector<PlayEventImport> rows;
    rows.push_back( importRow( 1000, PlayEventAction::Finished, T->w->title(), T->m->title() ) );
    rows.push_back( importRow( 2000, PlayEventAction::Skipped, "Nowhere sonata", "Nowhere" ) );
    auto bad = importRow( 3000, PlayEventAction::Skipped, "", "" );
    bad.event.localHour = 99;
    rows.push_back( bad );

    auto res = T->ml->importPlayEvents( rows );
    ASSERT_EQ( 2u, res.added );
    ASSERT_EQ( 1u, res.linked );
    ASSERT_EQ( 1u, res.rejected );
    ASSERT_EQ( 0u, res.duplicates );

    auto all = T->ml->allPlayEvents();
    ASSERT_EQ( 2u, all.size() );
    ASSERT_EQ( T->w->id(), all[0].workId );
    ASSERT_EQ( T->m->id(), all[0].mediaId );
    ASSERT_EQ( 1000, all[0].timestamp );
    ASSERT_EQ( 20u, all[0].localHour );
    /* a piece that is not in this library keeps its titles, without a link */
    ASSERT_EQ( 0, all[1].workId );
    ASSERT_EQ( "Nowhere sonata", all[1].workTitle );

    /* importing the same file again changes nothing */
    res = T->ml->importPlayEvents( rows );
    ASSERT_EQ( 0u, res.added );
    ASSERT_EQ( 2u, res.duplicates );
    ASSERT_EQ( 2u, T->ml->allPlayEvents().size() );
}

static void FractionIsClamped( RadioTests* T )
{
    ASSERT_TRUE( T->ml->recordPlayEvent( T->m->id(), 0, 0,
                                         PlayEventAction::Skipped, 7.f ) );
    ASSERT_TRUE( T->ml->recordPlayEvent( T->m->id(), 0, 0,
                                         PlayEventAction::Skipped, -3.f ) );
    auto events = T->ml->playEventsForMedia( T->m->id(), 10 );
    ASSERT_EQ( 2u, events.size() );
    ASSERT_EQ( 0.f, events[0].fraction );
    ASSERT_EQ( 1.f, events[1].fraction );
}

static void UnknownMediaIsRejected( RadioTests* T )
{
    ASSERT_FALSE( T->ml->recordPlayEvent( 12345, 0, 0, PlayEventAction::Finished, 1.f ) );
}

static void HistorySurvivesMediaRemoval( RadioTests* T )
{
    /* A second recording keeps the work alive */
    auto m2 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "other.mp3", IMedia::Type::Audio ) );
    ASSERT_TRUE( m2->setWork( T->w->id() ) );
    ASSERT_TRUE( T->ml->recordPlayEvent( T->m->id(), T->w->id(), 0,
                                         PlayEventAction::Finished, 1.f ) );
    auto id = T->m->id();
    T->ml->deleteMedia( id );

    auto events = T->ml->playEventsForWork( T->w->id(), 10 );
    ASSERT_EQ( 1u, events.size() );
    ASSERT_EQ( 0, events[0].mediaId );
    ASSERT_EQ( T->w->id(), events[0].workId );
    ASSERT_EQ( "track.mp3", events[0].mediaTitle );
    ASSERT_EQ( "Symphony No. 5", events[0].workTitle );
    ASSERT_EQ( 0u, T->ml->playEventsForMedia( id, 10 ).size() );
}

static void HistorySurvivesWorkRemoval( RadioTests* T )
{
    /* Removing the last recording removes the work too: the event must stay,
     * with the titles to find it again */
    ASSERT_TRUE( T->ml->recordPlayEvent( T->m->id(), T->w->id(), 0,
                                         PlayEventAction::Finished, 1.f ) );
    T->ml->deleteMedia( T->m->id() );
    ASSERT_EQ( nullptr, T->ml->work( T->w->id() ) );

    OPEN_READ_CONTEXT( ctx, T->ml->getConn() );
    sqlite::Statement stmt{ ctx.handle(),
        "SELECT media_id, work_id, work_title FROM PlayEvent" };
    stmt.execute();
    auto row = stmt.row();
    ASSERT_TRUE( row != nullptr );
    ASSERT_EQ( 0, row.load<int64_t>( 0 ) );
    ASSERT_EQ( 0, row.load<int64_t>( 1 ) );
    ASSERT_EQ( "Symphony No. 5", row.load<std::string>( 2 ) );
    ASSERT_TRUE( stmt.row() == nullptr );
}

static void Rating( RadioTests* T )
{
    ASSERT_EQ( 0u, T->ml->rating( T->m->id() ) );
    ASSERT_TRUE( T->ml->setRating( T->m->id(), 4 ) );
    ASSERT_EQ( 4u, T->ml->rating( T->m->id() ) );
    ASSERT_TRUE( T->ml->setRating( T->m->id(), 2 ) );
    ASSERT_EQ( 2u, T->ml->rating( T->m->id() ) );

    auto events = T->ml->playEventsForMedia( T->m->id(), 10 );
    ASSERT_EQ( 2u, events.size() );
    ASSERT_EQ( PlayEventAction::Rated, events[0].action );
    ASSERT_EQ( T->w->id(), events[0].workId );

    ASSERT_TRUE( T->ml->setRating( T->m->id(), 0 ) );
    ASSERT_EQ( 0u, T->ml->rating( T->m->id() ) );
}

static void RatingIsValidated( RadioTests* T )
{
    ASSERT_FALSE( T->ml->setRating( T->m->id(), 6 ) );
    ASSERT_FALSE( T->ml->setRating( 9999, 3 ) );
    ASSERT_EQ( 0u, T->ml->rating( T->m->id() ) );
    ASSERT_EQ( 0u, T->ml->rating( 9999 ) );
}

static void BuiltinStation( RadioTests* T )
{
    auto stations = T->ml->stations();
    ASSERT_EQ( 1u, stations.size() );
    ASSERT_EQ( "Surprise me", stations[0].name );
    ASSERT_TRUE( stations[0].builtin );
    ASSERT_EQ( "", stations[0].filter );
    ASSERT_NE( 0, stations[0].creationDate );

    ASSERT_FALSE( T->ml->deleteStation( stations[0].id ) );
    ASSERT_FALSE( T->ml->updateStation( stations[0].id, "Renamed", "{}" ) );
    ASSERT_EQ( 1u, T->ml->stations().size() );
    ASSERT_EQ( "Surprise me", T->ml->stations()[0].name );
}

static void StationCrud( RadioTests* T )
{
    auto id = T->ml->createStation( "Baroque", "{\"genre\":\"Baroque\"}" );
    ASSERT_NE( 0, id );
    auto stations = T->ml->stations();
    ASSERT_EQ( 2u, stations.size() );
    /* The built-in station comes first */
    ASSERT_TRUE( stations[0].builtin );
    ASSERT_EQ( id, stations[1].id );
    ASSERT_EQ( "Baroque", stations[1].name );
    ASSERT_EQ( "{\"genre\":\"Baroque\"}", stations[1].filter );
    ASSERT_FALSE( stations[1].builtin );

    ASSERT_TRUE( T->ml->updateStation( id, "Early music", "{\"era\":\"early\"}" ) );
    stations = T->ml->stations();
    ASSERT_EQ( "Early music", stations[1].name );
    ASSERT_EQ( "{\"era\":\"early\"}", stations[1].filter );

    ASSERT_TRUE( T->ml->deleteStation( id ) );
    ASSERT_EQ( 1u, T->ml->stations().size() );
}

static void StationNamesAreUnique( RadioTests* T )
{
    ASSERT_NE( 0, T->ml->createStation( "Piano", "" ) );
    ASSERT_EQ( 0, T->ml->createStation( "Piano", "" ) );
    ASSERT_EQ( 0, T->ml->createStation( "Surprise me", "" ) );
    ASSERT_EQ( 0, T->ml->createStation( "", "" ) );
    ASSERT_EQ( 2u, T->ml->stations().size() );
}

static void HistorySurvivesStationRemoval( RadioTests* T )
{
    auto id = T->ml->createStation( "Piano", "" );
    ASSERT_TRUE( T->ml->recordPlayEvent( T->m->id(), T->w->id(), id,
                                         PlayEventAction::ThumbUp, 0.5f ) );
    ASSERT_EQ( id, T->ml->playEventsForWork( T->w->id(), 1 )[0].stationId );
    ASSERT_TRUE( T->ml->deleteStation( id ) );
    auto events = T->ml->playEventsForWork( T->w->id(), 1 );
    ASSERT_EQ( 1u, events.size() );
    ASSERT_EQ( 0, events[0].stationId );
}

int main( int ac, char** av )
{
    INIT_TESTS_C( RadioTests );

    ADD_TEST( CheckDbModel );
    ADD_TEST( RecordAndList );
    ADD_TEST( AllEventsOldestFirst );
    ADD_TEST( ImportEvents );
    ADD_TEST( FractionIsClamped );
    ADD_TEST( UnknownMediaIsRejected );
    ADD_TEST( HistorySurvivesMediaRemoval );
    ADD_TEST( HistorySurvivesWorkRemoval );
    ADD_TEST( Rating );
    ADD_TEST( RatingIsValidated );
    ADD_TEST( BuiltinStation );
    ADD_TEST( StationCrud );
    ADD_TEST( StationNamesAreUnique );
    ADD_TEST( HistorySurvivesStationRemoval );

    END_TESTS
}
