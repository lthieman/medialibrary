/*****************************************************************************
 * Media Library - LJT-Classical radio engine tests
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

#include <map>

#include "Album.h"
#include "Composer.h"
#include "Genre.h"
#include "Media.h"
#include "Radio.h"
#include "RadioEngine.h"
#include "RadioCalendar.h"
#include "Work.h"
#include "MediaLibraryTester.h"
#include "database/SqliteTools.h"

using namespace medialibrary::radio;

struct RadioEngineTests : public Tests
{
    int nbFiles = 0;

    virtual void TestSpecificSetup() override
    {
        seed( 42 );
    }

    /* A work with nbTracks movements; returns the work id. */
    int64_t addWork( int64_t composerId, const std::string& title,
                     unsigned nbTracks = 1, int64_t albumId = 0,
                     int64_t category = -1, std::vector<int64_t>* mediaIds = nullptr )
    {
        auto w = Work::create( ml.get(), composerId, title );
        for ( auto i = 0u; i < nbTracks; ++i )
        {
            auto m = std::static_pointer_cast<Media>( ml->addMedia(
                    "t" + std::to_string( ++nbFiles ) + ".flac", IMedia::Type::Audio ) );
            m->setWork( w->id() );
            sqlite::Tools::executeUpdate( ml->getConn(),
                    "UPDATE Media SET track_number = ? WHERE id_media = ?",
                    i + 1, m->id() );
            if ( albumId != 0 )
                sqlite::Tools::executeUpdate( ml->getConn(),
                    "UPDATE Media SET album_id = ? WHERE id_media = ?",
                    sqlite::ForeignKey{ albumId }, m->id() );
            if ( mediaIds != nullptr )
                mediaIds->push_back( m->id() );
        }
        if ( category >= 0 )
            sqlite::Tools::executeUpdate( ml->getConn(),
                    "UPDATE Work SET category = ? WHERE id_work = ?", category, w->id() );
        return w->id();
    }

    int64_t firstMedia( int64_t workId )
    {
        return ml->radioNext( 0, 0 ).mediaIds.empty() ? 0 :
                    Work::fetch( ml.get(), workId )->tracks( nullptr )->all()[0]->id();
    }

    /* How many times each work comes up over n draws (no events recorded) */
    std::map<int64_t, int> draw( int64_t station, int n, int64_t previous = 0 )
    {
        std::map<int64_t, int> counts;
        for ( auto i = 0; i < n; ++i )
            counts[ml->radioNext( station, previous ).workId]++;
        return counts;
    }
};

/* -------------------------------------------------------- scoring (no db) */

static void SkipRules( RadioEngineTests* )
{
    Tuning t;
    ASSERT_EQ( 2.75f, applyEvent( 3.f, PlayEventAction::Skipped, 0.05f, t ) );
    ASSERT_EQ( 2.f, applyEvent( 3.f, PlayEventAction::Skipped, 0.5f, t ) );
    ASSERT_EQ( 2.f, applyEvent( 3.f, PlayEventAction::Skipped, 0.1f, t ) );
    ASSERT_EQ( 3.25f, applyEvent( 3.f, PlayEventAction::Skipped, 0.8f, t ) );
    ASSERT_EQ( 3.25f, applyEvent( 3.f, PlayEventAction::Skipped, 0.95f, t ) );
    ASSERT_EQ( 3.25f, applyEvent( 3.f, PlayEventAction::Finished, 1.f, t ) );
}

static void ThumbsAndRatings( RadioEngineTests* )
{
    Tuning t;
    ASSERT_EQ( 4.f, applyEvent( 3.f, PlayEventAction::ThumbUp, 0.5f, t ) );
    ASSERT_EQ( 2.f, applyEvent( 3.f, PlayEventAction::ThumbDown, 0.5f, t ) );
    ASSERT_EQ( 2.5f, applyEvent( 3.f, PlayEventAction::AnotherVersion, 0.5f, t ) );
    /* A manual rating overrides what came before */
    ASSERT_EQ( 5.f, applyEvent( 1.5f, PlayEventAction::Rated, 1.f, t ) );
    ASSERT_EQ( 2.f, applyEvent( 4.f, PlayEventAction::Rated, 0.4f, t ) );
    /* Clearing it goes back to the default */
    ASSERT_EQ( 3.f, applyEvent( 5.f, PlayEventAction::Rated, 0.f, t ) );
}

static void ScoreStaysInRange( RadioEngineTests* )
{
    Tuning t;
    auto s = 3.f;
    for ( auto i = 0; i < 20; ++i )
        s = applyEvent( s, PlayEventAction::ThumbUp, 0.5f, t );
    ASSERT_EQ( 5.f, s );
    for ( auto i = 0; i < 20; ++i )
        s = applyEvent( s, PlayEventAction::ThumbDown, 0.5f, t );
    ASSERT_EQ( 1.f, s );
}

static void WeightDoublesPerStar( RadioEngineTests* )
{
    Tuning t;
    ASSERT_EQ( 1.f, weight( 1.f, false, t ) );
    ASSERT_EQ( 2.f, weight( 2.f, false, t ) );
    ASSERT_EQ( 4.f, weight( 3.f, false, t ) );
    ASSERT_EQ( 16.f, weight( 5.f, false, t ) );
    /* Never-played music gets a boost; a one-star piece is never weightless */
    ASSERT_EQ( 6.f, weight( 3.f, true, t ) );
    ASSERT_TRUE( weight( 0.f, false, t ) >= 1.f );
}

static void ChooseIndex( RadioEngineTests* )
{
    std::vector<double> w{ 1, 3 };
    ASSERT_EQ( 0u, chooseIndex( w, 0.0 ) );
    ASSERT_EQ( 0u, chooseIndex( w, 0.24 ) );
    ASSERT_EQ( 1u, chooseIndex( w, 0.25 ) );
    ASSERT_EQ( 1u, chooseIndex( w, 0.999 ) );
    ASSERT_EQ( 0u, chooseIndex( {}, 0.5 ) );
}

static void ParseFilter( RadioEngineTests* )
{
    Filter f;
    ASSERT_TRUE( parseFilter( "", f ) );
    ASSERT_TRUE( parseFilter( "  {}  ", f ) );
    ASSERT_TRUE( parseFilter( "{\"genre\":\"Classical\", \"category\": 3}", f ) );
    ASSERT_EQ( "Classical", f.genre );
    ASSERT_EQ( 3, f.category );
    ASSERT_TRUE( parseFilter( "{\"composer\":\"J. S. Bach\",\"composerId\":7}", f ) );
    ASSERT_EQ( "J. S. Bach", f.composer );
    ASSERT_EQ( 7, f.composerId );
    ASSERT_TRUE( parseFilter( "{\"genre\":\"it\\\"s\"}", f ) );
    ASSERT_EQ( "it\"s", f.genre );

    ASSERT_FALSE( parseFilter( "{\"genre\":", f ) );
    ASSERT_FALSE( parseFilter( "{\"genre\":\"x\"} junk", f ) );
    ASSERT_FALSE( parseFilter( "genre", f ) );
    ASSERT_FALSE( parseFilter( "{\"mood\":\"sad\"}", f ) );
    ASSERT_FALSE( parseFilter( "{\"category\":\"abc\"}", f ) );
    ASSERT_FALSE( parseFilter( "{\"category\":-2}", f ) );
}

/* ------------------------------------------------------------ with the db */

static void EmptyLibrary( RadioEngineTests* T )
{
    ASSERT_TRUE( T->ml->radioNext( 0, 0 ).empty() );
}

static void PicksAWholeWork( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Beethoven" );
    std::vector<int64_t> ids;
    auto w = T->addWork( c->id(), "Symphony No. 5", 4, 0, -1, &ids );
    auto pick = T->ml->radioNext( 0, 0 );
    ASSERT_EQ( w, pick.workId );
    ASSERT_EQ( "Symphony No. 5", pick.workTitle );
    ASSERT_TRUE( ids == pick.mediaIds );
}

static void MovementsAreInOrder( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Beethoven" );
    std::vector<int64_t> ids;
    T->addWork( c->id(), "Sonata", 3, 0, -1, &ids );
    /* Make the movements come out of order in the table */
    sqlite::Tools::executeUpdate( T->ml->getConn(),
            "UPDATE Media SET track_number = ? WHERE id_media = ?", 3, ids[0] );
    sqlite::Tools::executeUpdate( T->ml->getConn(),
            "UPDATE Media SET track_number = ? WHERE id_media = ?", 1, ids[2] );
    auto pick = T->ml->radioNext( 0, 0 );
    ASSERT_TRUE( ( std::vector<int64_t>{ ids[2], ids[1], ids[0] } ) == pick.mediaIds );

    /* A movement number wins over the track number */
    sqlite::Tools::executeUpdate( T->ml->getConn(),
            "UPDATE Media SET movement_number = ? WHERE id_media = ?", 1, ids[0] );
    sqlite::Tools::executeUpdate( T->ml->getConn(),
            "UPDATE Media SET movement_number = ? WHERE id_media = ?", 2, ids[1] );
    pick = T->ml->radioNext( 0, 0 );
    /* ids[2] has no movement number, so it goes last */
    ASSERT_TRUE( ( std::vector<int64_t>{ ids[0], ids[1], ids[2] } ) == pick.mediaIds );
}

static void CategoryStation( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Mozart" );
    auto sym = T->addWork( c->id(), "Symphony A", 1, 0, 1 );
    T->addWork( c->id(), "Symphony B", 1, 0, 1 );
    T->addWork( c->id(), "Concerto", 1, 0, 2 );
    auto id = T->ml->createStation( "Symphonies", "{\"category\":1}" );
    auto counts = T->draw( id, 60 );
    ASSERT_EQ( 2u, counts.size() );
    ASSERT_TRUE( counts.count( sym ) == 1 );
}

static void ComposerStation( RadioEngineTests* T )
{
    auto bach = T->ml->createComposer( "J. S. Bach" );
    auto mozart = T->ml->createComposer( "Mozart" );
    auto w = T->addWork( bach->id(), "Cantata" );
    T->addWork( mozart->id(), "Requiem" );
    auto byName = T->ml->createStation( "Bach", "{\"composer\":\"j. s. bach\"}" );
    auto byId = T->ml->createStation( "Bach too",
            "{\"composerId\":" + std::to_string( bach->id() ) + "}" );
    for ( auto id : { byName, byId } )
    {
        auto counts = T->draw( id, 20 );
        ASSERT_EQ( 1u, counts.size() );
        ASSERT_EQ( 20, counts[w] );
    }
}

static void GenreStation( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Piazzolla" );
    auto g = T->ml->createGenre( "Tango" );
    auto tango = T->addWork( c->id(), "Libertango" );
    T->addWork( c->id(), "Oblivion" );
    sqlite::Tools::executeUpdate( T->ml->getConn(),
            "UPDATE Media SET genre_id = ? WHERE work_id = ?",
            sqlite::ForeignKey{ g->id() }, tango );
    auto id = T->ml->createStation( "Tango", "{\"genre\":\"TANGO\"}" );
    auto counts = T->draw( id, 20 );
    ASSERT_EQ( 1u, counts.size() );
    ASSERT_EQ( 20, counts[tango] );
}

static void GenreStationKeepsWholeWorks( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Piazzolla" );
    auto g = T->ml->createGenre( "Tango" );
    std::vector<int64_t> ids;
    T->addWork( c->id(), "Suite", 3, 0, -1, &ids );
    /* Only one movement carries the genre */
    sqlite::Tools::executeUpdate( T->ml->getConn(),
            "UPDATE Media SET genre_id = ? WHERE id_media = ?",
            sqlite::ForeignKey{ g->id() }, ids[1] );
    auto id = T->ml->createStation( "Tango", "{\"genre\":\"Tango\"}" );
    ASSERT_TRUE( ids == T->ml->radioNext( id, 0 ).mediaIds );
}

/* A track that belongs to no work is a one-track piece */
static int64_t addLoose( RadioEngineTests* T, const std::string& title,
                         int64_t genreId = 0 )
{
    auto m = std::static_pointer_cast<Media>( T->ml->addMedia(
            "loose" + std::to_string( ++T->nbFiles ) + ".flac", IMedia::Type::Audio ) );
    m->setTitle( title, false );
    if ( genreId != 0 )
        sqlite::Tools::executeUpdate( T->ml->getConn(),
                "UPDATE Media SET genre_id = ? WHERE id_media = ?",
                sqlite::ForeignKey{ genreId }, m->id() );
    return m->id();
}

static void LooseTrackIsAPiece( RadioEngineTests* T )
{
    auto m = addLoose( T, "Libertango" );
    auto pick = T->ml->radioNext( 0, 0 );
    ASSERT_FALSE( pick.empty() );
    ASSERT_EQ( 0, pick.workId );
    ASSERT_EQ( "Libertango", pick.workTitle );
    ASSERT_TRUE( ( std::vector<int64_t>{ m } ) == pick.mediaIds );
    /* There is no other version of a piece that isn't a work */
    ASSERT_TRUE( T->ml->radioAnotherVersion( 0, m ).empty() );
}

static void LooseTracksAreMixedWithWorks( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Mozart" );
    auto w = T->addWork( c->id(), "Sonata", 2 );
    auto m = addLoose( T, "Song" );
    int works = 0, loose = 0;
    for ( auto i = 0; i < 100; ++i )
    {
        auto pick = T->ml->radioNext( 0, 0 );
        if ( pick.workId == w )
        {
            ASSERT_EQ( 2u, pick.mediaIds.size() );
            ++works;
        }
        else
        {
            ASSERT_TRUE( ( std::vector<int64_t>{ m } ) == pick.mediaIds );
            ++loose;
        }
    }
    ASSERT_TRUE( works > 25 && loose > 25 );
}

static void LooseTrackGenreStation( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Bach" );
    auto g = T->ml->createGenre( "Tango" );
    T->addWork( c->id(), "Suite" );
    auto m = addLoose( T, "Libertango", g->id() );
    addLoose( T, "Other" );
    auto id = T->ml->createStation( "Tango", "{\"genre\":\"Tango\"}" );
    for ( auto i = 0; i < 10; ++i )
        ASSERT_TRUE( ( std::vector<int64_t>{ m } ) == T->ml->radioNext( id, 0 ).mediaIds );
    /* Composer and category are properties of works */
    auto cat = T->ml->createStation( "Symphonies", "{\"category\":0}" );
    ASSERT_TRUE( T->ml->radioNext( cat, 0 ).empty() );
}

static void LooseTrackFeedback( RadioEngineTests* T )
{
    auto a = addLoose( T, "A" );
    auto b = addLoose( T, "B" );
    ASSERT_TRUE( T->ml->setRating( a, 5 ) );
    ASSERT_TRUE( T->ml->setRating( b, 1 ) );
    int nbA = 0;
    for ( auto i = 0; i < 300; ++i )
        nbA += T->ml->radioNext( 0, 0 ).mediaIds[0] == a;
    ASSERT_TRUE( nbA > 240 );
    /* Thumbs on a track without a work count as well */
    ASSERT_TRUE( T->ml->recordPlayEvent( a, 0, 0, PlayEventAction::ThumbDown, 0.5f ) );
    ASSERT_TRUE( T->ml->recordPlayEvent( a, 0, 0, PlayEventAction::ThumbDown, 0.5f ) );
    ASSERT_TRUE( T->ml->recordPlayEvent( a, 0, 0, PlayEventAction::ThumbDown, 0.5f ) );
    int nbA2 = 0;
    for ( auto i = 0; i < 300; ++i )
        nbA2 += T->ml->radioNext( 0, 0 ).mediaIds[0] == a;
    ASSERT_TRUE( nbA2 < nbA - 50 );
}

static void LooseTrackRepeatGuard( RadioEngineTests* T )
{
    auto a = addLoose( T, "A" );
    auto b = addLoose( T, "B" );
    /* Finished and skipped tracks stay out of the way */
    ASSERT_TRUE( T->ml->recordPlayEvent( a, 0, 0, PlayEventAction::Finished, 1.f ) );
    for ( auto i = 0; i < 30; ++i )
        ASSERT_TRUE( ( std::vector<int64_t>{ b } ) == T->ml->radioNext( 0, 0 ).mediaIds );
    /* The track that just played isn't followed by itself */
    for ( auto i = 0; i < 30; ++i )
        ASSERT_TRUE( ( std::vector<int64_t>{ a } ) == T->ml->radioNext( 0, 0, b ).mediaIds );
}

static void StationStats( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Mozart" );
    auto sym = T->addWork( c->id(), "Symphony A", 1, 0, 1 );
    T->addWork( c->id(), "Symphony B", 1, 0, 1 );
    T->addWork( c->id(), "Concerto", 1, 0, 2 );
    auto id = T->ml->createStation( "Symphonies", "{\"category\":1}" );
    ASSERT_TRUE( T->ml->recordPlayEvent( T->firstMedia( sym ), sym, id, PlayEventAction::Finished, 1.f ) );
    ASSERT_TRUE( T->ml->recordPlayEvent( T->firstMedia( sym ), sym, id, PlayEventAction::Skipped, 0.5f ) );
    ASSERT_TRUE( T->ml->recordPlayEvent( T->firstMedia( sym ), sym, id, PlayEventAction::ThumbUp, 0.5f ) );
    ASSERT_TRUE( T->ml->recordPlayEvent( T->firstMedia( sym ), sym, 0, PlayEventAction::Finished, 1.f ) );
    for ( const auto& s : T->ml->stations() )
    {
        if ( s.builtin )
        {
            ASSERT_EQ( 3, s.nbPieces );
            ASSERT_EQ( 0, s.nbPlayed );
        }
        else
        {
            ASSERT_EQ( 2, s.nbPieces );
            ASSERT_EQ( 2, s.nbPlayed );
        }
    }
}

static void BadStations( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Mozart" );
    T->addWork( c->id(), "Requiem" );
    ASSERT_TRUE( T->ml->radioNext( 9999, 0 ).empty() );
    auto bad = T->ml->createStation( "Broken", "{\"mood\":\"sad\"}" );
    ASSERT_TRUE( T->ml->radioNext( bad, 0 ).empty() );
    auto none = T->ml->createStation( "Nothing", "{\"category\":9}" );
    ASSERT_TRUE( T->ml->radioNext( none, 0 ).empty() );
    /* The built-in station plays everything */
    auto builtin = T->ml->stations()[0];
    ASSERT_FALSE( T->ml->radioNext( builtin.id, 0 ).empty() );
}

static void RepeatGuard( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Mozart" );
    auto a = T->addWork( c->id(), "A" );
    auto b = T->addWork( c->id(), "B" );
    auto d = T->addWork( c->id(), "D" );
    for ( auto w : { a, b } )
        ASSERT_TRUE( T->ml->recordPlayEvent( T->firstMedia( w ), w, 0,
                                             PlayEventAction::Finished, 1.f ) );
    auto counts = T->draw( 0, 40 );
    ASSERT_EQ( 1u, counts.size() );
    ASSERT_EQ( 40, counts[d] );
}

static void RepeatGuardSkipsCount( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Mozart" );
    auto a = T->addWork( c->id(), "A" );
    auto b = T->addWork( c->id(), "B" );
    ASSERT_TRUE( T->ml->recordPlayEvent( T->firstMedia( a ), a, 0,
                                         PlayEventAction::Skipped, 0.5f ) );
    ASSERT_EQ( 30, T->draw( 0, 30 )[b] );
}

static void SmallStationStillPlays( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Mozart" );
    auto a = T->addWork( c->id(), "A" );
    ASSERT_TRUE( T->ml->recordPlayEvent( T->firstMedia( a ), a, 0,
                                         PlayEventAction::Finished, 1.f ) );
    /* Everything was played lately: the radio doesn't fall silent */
    ASSERT_EQ( a, T->ml->radioNext( 0, a ).workId );
}

static void RatingsBiasTheDraw( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Mozart" );
    auto loved = T->addWork( c->id(), "Loved" );
    auto meh = T->addWork( c->id(), "Meh" );
    ASSERT_TRUE( T->ml->setRating( T->firstMedia( loved ), 5 ) );
    ASSERT_TRUE( T->ml->setRating( T->firstMedia( meh ), 1 ) );
    auto counts = T->draw( 0, 600 );
    /* 16 : 1, so about 94% */
    ASSERT_TRUE( counts[loved] > 520 );
    /* ... but a one-star piece still comes up now and then */
    ASSERT_TRUE( counts[meh] > 0 );
}

static void ThumbsMoveTheOdds( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Mozart" );
    auto a = T->addWork( c->id(), "A" );
    auto b = T->addWork( c->id(), "B" );
    auto before = T->draw( 0, 600 );
    ASSERT_TRUE( before[a] > 220 && before[a] < 380 );
    for ( auto i = 0; i < 2; ++i )
        ASSERT_TRUE( T->ml->recordPlayEvent( T->firstMedia( a ), a, 0,
                                             PlayEventAction::ThumbDown, 0.5f ) );
    auto after = T->draw( 0, 600 );
    ASSERT_TRUE( after[a] < before[a] - 100 );
    ASSERT_TRUE( after[b] > after[a] );
}

static void TuningChangesTheOdds( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Mozart" );
    auto a = T->addWork( c->id(), "A" );
    T->addWork( c->id(), "B" );
    for ( auto i = 0; i < 2; ++i )
        ASSERT_TRUE( T->ml->recordPlayEvent( T->firstMedia( a ), a, 0,
                                             PlayEventAction::ThumbDown, 0.5f ) );
    auto penalised = T->draw( 0, 600 );
    ASSERT_TRUE( penalised[a] < 200 );
    /* Thumbs that count for nothing: the history no longer matters */
    auto t = T->ml->radioTuning();
    t.thumbDown = 0.f;
    T->ml->setRadioTuning( t );
    auto flat = T->draw( 0, 600 );
    ASSERT_TRUE( flat[a] > 220 && flat[a] < 380 );
    /* A stronger thumb: a single one is as bad as two were */
    t.thumbDown = -2.f;
    T->ml->setRadioTuning( t );
    auto harsh = T->draw( 0, 600 );
    ASSERT_TRUE( harsh[a] < 100 );
}

static void TuningIsKeptInRange( RadioEngineTests* T )
{
    RadioTuning t;
    ASSERT_EQ( 0.10f, T->ml->radioTuning().earlySkipFraction );
    t.earlySkipFraction = 0.9f;
    t.finishedFraction = 0.5f;
    t.sameComposerFactor = 7.f;
    t.thumbUp = 100.f;
    t.repeatWorks = 0;
    T->ml->setRadioTuning( t );
    auto got = T->ml->radioTuning();
    ASSERT_TRUE( got.earlySkipFraction <= got.finishedFraction );
    ASSERT_EQ( 1.f, got.sameComposerFactor );
    ASSERT_EQ( 4.f, got.thumbUp );
    ASSERT_EQ( 0u, got.repeatWorks );
}

static void RatingOverridesThumbs( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Mozart" );
    auto a = T->addWork( c->id(), "A" );
    T->addWork( c->id(), "B" );
    auto m = T->firstMedia( a );
    for ( auto i = 0; i < 3; ++i )
        ASSERT_TRUE( T->ml->recordPlayEvent( m, a, 0, PlayEventAction::ThumbDown, 0.5f ) );
    /* The user sets five stars by hand: that wins over the earlier thumbs */
    ASSERT_TRUE( T->ml->setRating( m, 5 ) );
    /* 16 : 6, as B has never been played and gets the novelty boost */
    ASSERT_TRUE( T->draw( 0, 400 )[a] > 250 );
}

static void SameComposerIsLessLikely( RadioEngineTests* T )
{
    auto bach = T->ml->createComposer( "Bach" );
    auto mozart = T->ml->createComposer( "Mozart" );
    auto prev = T->addWork( bach->id(), "Bach 1" );
    auto sameComposer = T->addWork( bach->id(), "Bach 2" );
    auto other = T->addWork( mozart->id(), "Mozart 1" );
    auto counts = T->draw( 0, 600, prev );
    /* the previous work is left out, then 0.3 : 1 between the other two */
    ASSERT_EQ( 0, counts[prev] );
    ASSERT_TRUE( counts[other] > 400 );
    ASSERT_TRUE( counts[sameComposer] > 40 );
}

/* ------------------------------------------------------------- context */

static void ContextFeatures( RadioEngineTests* )
{
    Tuning t;
    auto f = contextFeatures( 20, 6, 12, RadioContext::Rain, RadioContext::Cold,
                              RadioContext::WebApp, 0, t );
    ASSERT_EQ( 4, f[KindTime] );
    ASSERT_EQ( 2, f[KindWeekend] );
    ASSERT_EQ( 1, f[KindSeason] );
    ASSERT_EQ( RadioContext::Rain, f[KindWeather] );
    ASSERT_EQ( RadioContext::Cold, f[KindWarmth] );
    ASSERT_EQ( RadioContext::WebApp, f[KindDevice] );
    ASSERT_EQ( 1, contextFeatures( 3, 2, 7, 0, 0, 0, 0, t )[KindTime] );
    ASSERT_EQ( 2, contextFeatures( 5, 2, 7, 0, 0, 0, 0, t )[KindTime] );
    ASSERT_EQ( 3, contextFeatures( 12, 2, 7, 0, 0, 0, 0, t )[KindTime] );
    ASSERT_EQ( 1, contextFeatures( 12, 3, 7, 0, 0, 0, 0, t )[KindWeekend] );
    ASSERT_EQ( 3, contextFeatures( 12, 3, 7, 0, 0, 0, 0, t )[KindSeason] );
    ASSERT_EQ( 1, contextFeatures( 12, 3, 1, 0, 0, 0, 0, t )[KindSeason] );
    ASSERT_EQ( 2, contextFeatures( 12, 3, 3, 0, 0, 0, 0, t )[KindSeason] );
    ASSERT_EQ( 4, contextFeatures( 12, 3, 11, 0, 0, 0, 0, t )[KindSeason] );
    /* Unknown stays unknown */
    f = contextFeatures( 12, 3, 7, 0, 0, 0, 0, t );
    ASSERT_EQ( 0, f[KindWeather] );
    ASSERT_EQ( 0, f[KindWarmth] );
    ASSERT_EQ( 0, f[KindDevice] );
    /* Seasons are reversed in the south */
    t.southernHemisphere = true;
    ASSERT_EQ( 1, contextFeatures( 12, 3, 7, 0, 0, 0, 0, t )[KindSeason] );
    ASSERT_EQ( 3, contextFeatures( 12, 3, 1, 0, 0, 0, 0, t )[KindSeason] );
    /* Switched off */
    t.contextTimeOfDay = t.contextWeekend = t.contextSeason = false;
    t.contextWeather = t.contextDevice = false;
    f = contextFeatures( 20, 6, 12, RadioContext::Rain, RadioContext::Cold,
                         RadioContext::WebApp, 0, t );
    for ( auto v : f )
        ASSERT_EQ( 0, v );
}

static void ContextModelLearns( RadioEngineTests* )
{
    Tuning t;
    ContextModel m;
    Features now{};
    now[KindTime] = 4;
    ASSERT_EQ( 1.0, m.factor( now, 1, 0, t ) );
    Features evening{}, morning{};
    evening[KindTime] = 4;
    morning[KindTime] = 2;
    /* Composer 1 is finished in the evening and skipped in the morning,
     * composer 2 the other way round */
    for ( auto i = 0; i < 12; ++i )
    {
        m.add( evening, 1, 0, true );
        m.add( morning, 1, 0, false );
        m.add( evening, 2, 0, false );
        m.add( morning, 2, 0, true );
    }
    ASSERT_TRUE( m.factor( evening, 1, 0, t ) > 1.3 );
    ASSERT_TRUE( m.factor( morning, 1, 0, t ) < 0.75 );
    ASSERT_TRUE( m.factor( evening, 2, 0, t ) < 0.75 );
    ASSERT_TRUE( m.factor( morning, 2, 0, t ) > 1.3 );
    /* A composer never heard says nothing, nor does an unknown moment */
    ASSERT_EQ( 1.0, m.factor( evening, 3, 0, t ) );
    ASSERT_EQ( 1.0, m.factor( Features{}, 1, 0, t ) );
    /* The effect has limits, and a strength of 0 switches it off */
    t.contextStrength = 1.f;
    ASSERT_TRUE( m.factor( evening, 1, 0, t ) <= 2.0 );
    ASSERT_TRUE( m.factor( morning, 1, 0, t ) >= 0.5 );
    t.contextStrength = 0.f;
    ASSERT_EQ( 1.0, m.factor( evening, 1, 0, t ) );
}

static void ContextModelDistrustsSmallSamples( RadioEngineTests* )
{
    Tuning t;
    ContextModel m;
    Features evening{};
    evening[KindTime] = 4;
    /* One skip in the evening isn't a pattern */
    for ( auto i = 0; i < 20; ++i )
        m.add( Features{}, 1, 0, true );
    m.add( evening, 1, 0, false );
    ASSERT_TRUE( m.factor( evening, 1, 0, t ) > 0.85 );
}

static void ContextIsRecorded( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Mozart" );
    auto a = T->addWork( c->id(), "A" );
    RadioContext ctx;
    ctx.hour = 21;
    ctx.weekday = 6;
    ctx.month = 12;
    ctx.weather = RadioContext::Snow;
    ctx.warmth = RadioContext::Freezing;
    ctx.device = RadioContext::Desktop;
    ASSERT_TRUE( T->ml->recordPlayEvent( T->firstMedia( a ), a, 0,
                                         PlayEventAction::Finished, 1.f, ctx ) );
    ASSERT_TRUE( T->ml->recordPlayEvent( T->firstMedia( a ), a, 0,
                                         PlayEventAction::Finished, 1.f ) );
    auto events = T->ml->playEventsForWork( a, 10 );
    ASSERT_EQ( 2u, events.size() );
    /* Most recent first: the one without a context has the real time and
     * knows nothing else */
    ASSERT_EQ( 0, events[0].weather );
    ASSERT_EQ( 0, events[0].device );
    ASSERT_EQ( 21, events[1].localHour );
    ASSERT_EQ( 6, events[1].weekday );
    ASSERT_EQ( 12, events[1].month );
    ASSERT_EQ( RadioContext::Snow, events[1].weather );
    ASSERT_EQ( RadioContext::Freezing, events[1].warmth );
    ASSERT_EQ( RadioContext::Desktop, events[1].device );
}

/* Two composers whose pieces are enjoyed at opposite times of the day */
static void ContextShiftsTheOdds( RadioEngineTests* T )
{
    auto day = T->ml->createComposer( "Haydn" );
    auto night = T->ml->createComposer( "Satie" );
    auto a = T->addWork( day->id(), "Morning piece" );
    auto b = T->addWork( night->id(), "Night piece" );
    /* Only the context should move the odds */
    auto t = T->ml->radioTuning();
    t.finished = t.midSkip = t.earlySkip = 0.f;
    t.repeatHours = 0;
    t.repeatWorks = 0;
    t.sameComposerFactor = 1.f;
    T->ml->setRadioTuning( t );
    RadioContext morning, evening;
    morning.hour = 8;
    evening.hour = 21;
    for ( auto i = 0; i < 15; ++i )
    {
        T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::Finished, 1.f, morning );
        T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::Skipped, 0.5f, evening );
        T->ml->recordPlayEvent( T->firstMedia( b ), b, 0, PlayEventAction::Skipped, 0.5f, morning );
        T->ml->recordPlayEvent( T->firstMedia( b ), b, 0, PlayEventAction::Finished, 1.f, evening );
    }
    auto drawAt = [&]( const RadioContext& ctx ) {
        std::map<int64_t, int> counts;
        for ( auto i = 0; i < 600; ++i )
            counts[T->ml->radioNext( 0, 0, 0, ctx ).workId]++;
        return counts;
    };
    auto m = drawAt( morning );
    ASSERT_TRUE( m[a] > m[b] * 2 );
    auto e = drawAt( evening );
    ASSERT_TRUE( e[b] > e[a] * 2 );
    /* Without a strength, the time makes no difference */
    t.contextStrength = 0.f;
    T->ml->setRadioTuning( t );
    auto flat = drawAt( morning );
    ASSERT_TRUE( flat[a] > 220 && flat[a] < 380 );
    /* Neither without the time of day counting */
    t.contextStrength = 0.5f;
    t.contextTimeOfDay = false;
    T->ml->setRadioTuning( t );
    flat = drawAt( morning );
    ASSERT_TRUE( flat[a] > 220 && flat[a] < 380 );
}

/* Two composers whose pieces are enjoyed in opposite moods */
static void MoodShiftsTheOdds( RadioEngineTests* T )
{
    auto soft = T->ml->createComposer( "Satie" );
    auto loud = T->ml->createComposer( "Stravinsky" );
    auto a = T->addWork( soft->id(), "Gymnopedie" );
    auto b = T->addWork( loud->id(), "Rite of Spring" );
    auto t = T->ml->radioTuning();
    t.finished = t.midSkip = t.earlySkip = 0.f;
    t.repeatHours = 0;
    t.repeatWorks = 0;
    t.sameComposerFactor = 1.f;
    T->ml->setRadioTuning( t );
    RadioContext calm, energetic, none;
    calm.mood = RadioContext::Calm;
    energetic.mood = RadioContext::Energetic;
    for ( auto i = 0; i < 15; ++i )
    {
        T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::Finished, 1.f, calm );
        T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::Skipped, 0.5f, energetic );
        T->ml->recordPlayEvent( T->firstMedia( b ), b, 0, PlayEventAction::Skipped, 0.5f, calm );
        T->ml->recordPlayEvent( T->firstMedia( b ), b, 0, PlayEventAction::Finished, 1.f, energetic );
    }
    /* the mood is remembered with the event */
    auto events = T->ml->playEventsForWork( a, 100 );
    ASSERT_FALSE( events.empty() );
    auto nbCalm = 0u;
    for ( const auto& e : events )
        nbCalm += e.mood == RadioContext::Calm;
    ASSERT_EQ( 15u, nbCalm );
    auto drawIn = [&]( const RadioContext& ctx ) {
        std::map<int64_t, int> counts;
        for ( auto i = 0; i < 600; ++i )
            counts[T->ml->radioNext( 0, 0, 0, ctx ).workId]++;
        return counts;
    };
    auto c = drawIn( calm );
    ASSERT_TRUE( c[a] > c[b] * 2 );
    auto en = drawIn( energetic );
    ASSERT_TRUE( en[b] > en[a] * 2 );
    /* with no mood declared the radio has nothing to go on, and neither
     * does it when moods are switched off */
    auto flat = drawIn( none );
    ASSERT_TRUE( flat[a] > 220 && flat[a] < 380 );
    t.contextMood = false;
    T->ml->setRadioTuning( t );
    flat = drawIn( calm );
    ASSERT_TRUE( flat[a] > 220 && flat[a] < 380 );
    /* the explanation names it */
    t.contextMood = true;
    T->ml->setRadioTuning( t );
    auto why = T->ml->radioExplain( a, T->firstMedia( a ), calm );
    auto found = false;
    for ( const auto& f : why.factors )
    {
        if ( f.kind == 6 )
        {
            found = true;
            ASSERT_EQ( RadioContext::Calm, f.value );
            ASSERT_TRUE( f.multiplier > 1.0 );
        }
    }
    ASSERT_TRUE( found );
}

static int64_t utc( int y, int m, int d, int hour = 12, int minute = 0 )
{
    return daysFromCivil( { y, m, d } ) * 86400 + hour * 3600 + minute * 60;
}

/* Dates that are known: Easter, the church year, the holidays, the sun */
static void CalendarKnownDates( RadioEngineTests* )
{
    auto easter = []( int y ) { auto e = easterSunday( y ); return std::to_string( e.month ) + "-" + std::to_string( e.day ); };
    ASSERT_EQ( "3-31", easter( 2024 ) );
    ASSERT_EQ( "4-20", easter( 2025 ) );
    ASSERT_EQ( "4-5", easter( 2026 ) );
    ASSERT_EQ( "3-28", easter( 2027 ) );

    ASSERT_EQ( (int)OrdinaryTime, (int)churchSeason( { 2026, 11, 28 } ) );
    ASSERT_EQ( (int)Advent, (int)churchSeason( { 2026, 11, 29 } ) );
    ASSERT_EQ( (int)Advent, (int)churchSeason( { 2026, 12, 24 } ) );
    ASSERT_EQ( (int)Christmastide, (int)churchSeason( { 2026, 12, 25 } ) );
    ASSERT_EQ( (int)Christmastide, (int)churchSeason( { 2027, 1, 5 } ) );
    ASSERT_EQ( (int)OrdinaryTime, (int)churchSeason( { 2027, 1, 6 } ) );
    ASSERT_EQ( (int)Lent, (int)churchSeason( { 2026, 2, 18 } ) );
    ASSERT_EQ( (int)Lent, (int)churchSeason( { 2026, 3, 28 } ) );
    ASSERT_EQ( (int)HolyWeek, (int)churchSeason( { 2026, 3, 29 } ) );
    ASSERT_EQ( (int)HolyWeek, (int)churchSeason( { 2026, 4, 4 } ) );
    ASSERT_EQ( (int)Eastertide, (int)churchSeason( { 2026, 4, 5 } ) );
    ASSERT_EQ( (int)Eastertide, (int)churchSeason( { 2026, 5, 24 } ) );
    ASSERT_EQ( (int)OrdinaryTime, (int)churchSeason( { 2026, 5, 25 } ) );

    ASSERT_EQ( 10, (int)nationalHoliday( "US", { 2026, 11, 26 } ) );  // Thanksgiving
    ASSERT_EQ( 0, (int)nationalHoliday( "US", { 2026, 11, 19 } ) );
    ASSERT_EQ( 2, (int)nationalHoliday( "US", { 2026, 1, 19 } ) );    // Martin Luther King Jr. Day
    ASSERT_EQ( 4, (int)nationalHoliday( "US", { 2026, 5, 25 } ) );    // Memorial Day
    ASSERT_EQ( 7, (int)nationalHoliday( "US", { 2026, 9, 7 } ) );     // Labor Day
    ASSERT_EQ( 6, (int)nationalHoliday( "US", { 2026, 7, 4 } ) );
    ASSERT_EQ( 15, (int)nationalHoliday( "GB", { 2026, 4, 3 } ) );    // Good Friday
    ASSERT_EQ( 16, (int)nationalHoliday( "GB", { 2026, 4, 6 } ) );    // Easter Monday
    ASSERT_EQ( 19, (int)nationalHoliday( "GB", { 2026, 5, 25 } ) );   // Spring bank holiday
    ASSERT_EQ( 14, (int)nationalHoliday( "CA", { 2026, 5, 18 } ) );   // Victoria Day
    ASSERT_EQ( 22, (int)nationalHoliday( "DE", { 2026, 5, 14 } ) );   // Ascension
    ASSERT_EQ( 25, (int)nationalHoliday( "FR", { 2026, 7, 14 } ) );
    ASSERT_EQ( 0, (int)nationalHoliday( "XX", { 2026, 12, 25 } ) );
    ASSERT_EQ( 0, (int)nationalHoliday( "", { 2026, 12, 25 } ) );

    /* Greenwich at the December solstice: the sun rises about 08:04 and sets about 15:53 */
    const double lat = 51.48, lon = 0.0;
    ASSERT_EQ( (int)Day, (int)daylightPhase( utc( 2026, 12, 21, 12 ), lat, lon ) );
    ASSERT_EQ( (int)Dawn, (int)daylightPhase( utc( 2026, 12, 21, 8, 30 ), lat, lon ) );
    ASSERT_EQ( (int)Dusk, (int)daylightPhase( utc( 2026, 12, 21, 16, 30 ), lat, lon ) );
    ASSERT_EQ( (int)Night, (int)daylightPhase( utc( 2026, 12, 21, 20 ), lat, lon ) );
    ASSERT_EQ( (int)Night, (int)daylightPhase( utc( 2026, 12, 21, 4 ), lat, lon ) );
    ASSERT_EQ( (int)PhaseNone, (int)daylightPhase( utc( 2026, 12, 21, 12 ), 0, 0 ) );
    /* the sun is higher in June */
    ASSERT_TRUE( solarAltitude( utc( 2026, 6, 21, 12 ), lat, lon ) > 58.0 );
    ASSERT_TRUE( solarAltitude( utc( 2026, 6, 21, 12 ), lat, lon ) < 63.0 );
    /* and below the horizon at noon above the arctic circle in December: never night, never full day */
    auto polar = daylightPhase( utc( 2026, 12, 21, 11 ), 69.65, 18.96 );
    ASSERT_TRUE( polar == Dawn || polar == Dusk );
}

/* Two composers whose pieces are enjoyed in daylight and after dark */
static void DaylightShiftsTheOdds( RadioEngineTests* T )
{
    auto sun = T->ml->createComposer( "Haydn" );
    auto dark = T->ml->createComposer( "Satie" );
    auto a = T->addWork( sun->id(), "Day piece" );
    auto b = T->addWork( dark->id(), "Night piece" );
    auto t = T->ml->radioTuning();
    t.finished = t.midSkip = t.earlySkip = 0.f;
    t.repeatHours = 0;
    t.repeatWorks = 0;
    t.sameComposerFactor = 1.f;
    t.momentum = 0;
    t.contextTimeOfDay = t.contextWeekend = t.contextSeason = false;
    T->ml->setRadioTuning( t );
    RadioContext day, night;
    day.latitude = night.latitude = 51.48;
    day.time = utc( 2026, 12, 21, 12 );
    night.time = utc( 2026, 12, 21, 20 );
    for ( auto i = 0; i < 15; ++i )
    {
        T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::Finished, 1.f, day );
        T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::Skipped, 0.5f, night );
        T->ml->recordPlayEvent( T->firstMedia( b ), b, 0, PlayEventAction::Skipped, 0.5f, day );
        T->ml->recordPlayEvent( T->firstMedia( b ), b, 0, PlayEventAction::Finished, 1.f, night );
    }
    auto drawIn = [&]( const RadioContext& ctx ) {
        std::map<int64_t, int> counts;
        for ( auto i = 0; i < 600; ++i )
            counts[T->ml->radioNext( 0, 0, 0, ctx ).workId]++;
        return counts;
    };
    auto d = drawIn( day );
    ASSERT_TRUE( d[a] > d[b] * 2 );
    auto n = drawIn( night );
    ASSERT_TRUE( n[b] > n[a] * 2 );
    /* the explanation names the phase */
    auto why = T->ml->radioExplain( a, T->firstMedia( a ), day );
    auto found = false;
    for ( const auto& f : why.factors )
        if ( f.kind == 7 )
        {
            found = true;
            ASSERT_EQ( (int)Day, (int)f.value );
            ASSERT_TRUE( f.multiplier > 1.0 );
        }
    ASSERT_TRUE( found );
    /* without a position there is nothing to go on, nor when it is switched off */
    RadioContext lost = day;
    lost.latitude = 0;
    auto flat = drawIn( lost );
    ASSERT_TRUE( flat[a] > 220 && flat[a] < 380 );
    t.contextDaylight = false;
    T->ml->setRadioTuning( t );
    flat = drawIn( day );
    ASSERT_TRUE( flat[a] > 220 && flat[a] < 380 );
}

/* Music enjoyed in Advent, and on Thanksgiving */
static void SeasonsAndHolidaysShiftTheOdds( RadioEngineTests* T )
{
    auto carols = T->ml->createComposer( "Praetorius" );
    auto other = T->ml->createComposer( "Ravel" );
    auto a = T->addWork( carols->id(), "Advent piece" );
    auto b = T->addWork( other->id(), "Ordinary piece" );
    auto t = T->ml->radioTuning();
    t.finished = t.midSkip = t.earlySkip = 0.f;
    t.repeatHours = 0;
    t.repeatWorks = 0;
    t.sameComposerFactor = 1.f;
    t.momentum = 0;
    t.country = "US";
    t.contextTimeOfDay = t.contextWeekend = t.contextSeason = false;
    T->ml->setRadioTuning( t );
    RadioContext advent, ordinary, thanksgiving;
    advent.time = utc( 2026, 12, 9 );
    ordinary.time = utc( 2026, 3, 3 );
    thanksgiving.time = utc( 2026, 11, 26 );
    for ( auto i = 0; i < 15; ++i )
    {
        T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::Finished, 1.f, advent );
        T->ml->recordPlayEvent( T->firstMedia( b ), b, 0, PlayEventAction::Skipped, 0.5f, advent );
        T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::Skipped, 0.5f, ordinary );
        T->ml->recordPlayEvent( T->firstMedia( b ), b, 0, PlayEventAction::Finished, 1.f, ordinary );
        /* the holiday: b is the favourite, whatever the season of the year */
        T->ml->recordPlayEvent( T->firstMedia( b ), b, 0, PlayEventAction::Finished, 1.f, thanksgiving );
        T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::Skipped, 0.5f, thanksgiving );
    }
    auto drawIn = [&]( const RadioContext& ctx ) {
        std::map<int64_t, int> counts;
        for ( auto i = 0; i < 600; ++i )
            counts[T->ml->radioNext( 0, 0, 0, ctx ).workId]++;
        return counts;
    };
    auto adv = drawIn( advent );
    ASSERT_TRUE( adv[a] > adv[b] * 2 );
    auto ord = drawIn( ordinary );
    ASSERT_TRUE( ord[b] > ord[a] * 2 );
    auto thx = drawIn( thanksgiving );
    ASSERT_TRUE( thx[b] > thx[a] * 2 );
    auto why = T->ml->radioExplain( a, T->firstMedia( a ), thanksgiving );
    auto kinds = std::vector<int>();
    for ( const auto& f : why.factors )
        kinds.push_back( f.kind );
    ASSERT_TRUE( std::find( kinds.begin(), kinds.end(), 9 ) != kinds.end() );
    /* the church year off, the holidays off, no country: nothing to go on */
    t.contextChurchYear = false;
    T->ml->setRadioTuning( t );
    auto flat = drawIn( advent );
    ASSERT_TRUE( flat[a] > 150 && flat[a] < 450 );
    t.contextChurchYear = true;
    t.country.clear();
    T->ml->setRadioTuning( t );
    auto none = drawIn( thanksgiving );
    ASSERT_TRUE( none[b] < none[a] * 2 );
}

/* What the last pieces of the sitting do to the next */
static void MomentumLeansAndVaries( RadioEngineTests* T )
{
    auto c1 = T->ml->createComposer( "Haydn" );
    auto c2 = T->ml->createComposer( "Bartok" );
    auto a = T->addWork( c1->id(), "A symphony", 1, 0, 0 );
    auto b = T->addWork( c2->id(), "A concerto", 1, 0, 1 );
    auto t = T->ml->radioTuning();
    t.finished = t.midSkip = t.earlySkip = 0.f;
    t.repeatHours = 0;
    t.repeatWorks = 0;
    t.sameComposerFactor = 1.f;
    t.contextStrength = 0.f;
    T->ml->setRadioTuning( t );
    /* both have been played, long ago */
    RadioContext past;
    past.time = static_cast<int64_t>( ::time( nullptr ) ) - 5 * 3600;
    T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::Finished, 1.f, past );
    T->ml->recordPlayEvent( T->firstMedia( b ), b, 0, PlayEventAction::Finished, 1.f, past );
    auto drawn = [&]() {
        std::map<int64_t, int> counts;
        for ( auto i = 0; i < 4000; ++i )
            counts[T->ml->radioNext( 0, 0, 0 ).workId]++;
        return counts;
    };
    auto start = drawn();
    ASSERT_TRUE( start[a] > 1850 && start[a] < 2150 );
    /* the symphony has just been enjoyed, several times */
    RadioContext lately;
    lately.time = static_cast<int64_t>( ::time( nullptr ) ) - 600;
    for ( auto i = 0; i < 6; ++i )
        T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::Finished, 1.f, lately );
    auto lean = drawn();
    ASSERT_TRUE( lean[a] > lean[b] * 1.1 );
    auto why = T->ml->radioExplain( a, T->firstMedia( a ) );
    ASSERT_TRUE( why.momentumFactor > 1.1 );
    ASSERT_EQ( 6u, why.momentumEvents );
    /* leaning the other way, to variety */
    t.momentum = 2;
    T->ml->setRadioTuning( t );
    auto vary = drawn();
    ASSERT_TRUE( vary[b] > vary[a] * 1.1 );
    /* and off */
    t.momentum = 0;
    T->ml->setRadioTuning( t );
    auto off = drawn();
    ASSERT_TRUE( off[a] > 1850 && off[a] < 2150 );
    /* a run of skips turns the lean around */
    t.momentum = 1;
    T->ml->setRadioTuning( t );
    lately.time += 300;
    for ( auto i = 0; i < 14; ++i )
        T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::Skipped, 0.05f, lately );
    auto away = drawn();
    ASSERT_TRUE( away[b] > away[a] * 1.1 );
}

static void ExplainShowsScoreAndFactors( RadioEngineTests* T )
{
    auto day = T->ml->createComposer( "Haydn" );
    auto night = T->ml->createComposer( "Satie" );
    auto a = T->addWork( day->id(), "Morning piece" );
    auto b = T->addWork( night->id(), "Night piece" );
    auto t = T->ml->radioTuning();
    t.repeatHours = 0;
    t.repeatWorks = 0;
    T->ml->setRadioTuning( t );
    RadioContext morning, evening;
    morning.hour = 8;
    evening.hour = 21;
    for ( auto i = 0; i < 15; ++i )
    {
        T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::Finished, 1.f, morning );
        T->ml->recordPlayEvent( T->firstMedia( b ), b, 0, PlayEventAction::Skipped, 0.05f, morning );
    }
    T->ml->recordPlayEvent( T->firstMedia( a ), a, 0, PlayEventAction::ThumbUp, 1.f, morning );

    auto e = T->ml->radioExplain( a, T->firstMedia( a ), morning );
    ASSERT_TRUE( e.found );
    ASSERT_EQ( "Morning piece", e.title );
    ASSERT_EQ( "Haydn", e.composer );
    ASSERT_EQ( 15u, e.nbFinished );
    ASSERT_EQ( 1u, e.nbThumbsUp );
    ASSERT_EQ( 0u, e.nbSkipped );
    ASSERT_NE( 0, e.lastPlayed );
    ASSERT_TRUE( e.stars > 4.9f );
    ASSERT_FALSE( e.neverPlayed );
    ASSERT_TRUE( e.recent.size() == 10u );
    /* the score makes it worth more than the average piece */
    ASSERT_TRUE( e.scoreWeight > e.averageWeight );
    /* the factors multiply to the context factor (within its limits) */
    double product = 1;
    bool hasTime = false;
    for ( const auto& f : e.factors )
    {
        product *= f.multiplier;
        if ( f.kind == 0 )
        {
            hasTime = true;
            ASSERT_EQ( 2u, f.value );
            ASSERT_TRUE( f.composerPlays >= 15u );
        }
    }
    ASSERT_TRUE( hasTime );
    ASSERT_TRUE( std::abs( std::min( 2.0, std::max( 0.5, product ) ) - e.contextFactor ) < 1e-9 );
    /* the same piece is worth the same, however the circumstances: it is
     * only history that can change it, and there is none for the evening */
    auto bad = T->ml->radioExplain( b, T->firstMedia( b ), morning );
    ASSERT_TRUE( bad.stars < 1.5f );
    ASSERT_TRUE( bad.scoreWeight < bad.averageWeight );
    ASSERT_EQ( 15u, bad.nbSkipped );
    /* unknown piece */
    ASSERT_FALSE( T->ml->radioExplain( 99999, 99999, morning ).found );
    /* without a strength, no factors */
    t.contextStrength = 0.f;
    T->ml->setRadioTuning( t );
    auto flat = T->ml->radioExplain( a, T->firstMedia( a ), morning );
    ASSERT_TRUE( flat.found );
    ASSERT_EQ( 0u, flat.factors.size() );
    ASSERT_EQ( 1.0, flat.contextFactor );
}

static void AnotherVersion( RadioEngineTests* T )
{
    auto c = T->ml->createComposer( "Beethoven" );
    auto a1 = T->ml->createAlbum( "Karajan" );
    auto a2 = T->ml->createAlbum( "Kleiber" );
    std::vector<int64_t> first, second;
    auto w = T->addWork( c->id(), "Symphony No. 5", 3, a1->id(), -1, &first );
    /* The same work again, as another album */
    for ( auto i = 0u; i < 3; ++i )
    {
        auto m = std::static_pointer_cast<Media>( T->ml->addMedia(
                "k" + std::to_string( i ) + ".flac", IMedia::Type::Audio ) );
        m->setWork( w );
        sqlite::Tools::executeUpdate( T->ml->getConn(),
                "UPDATE Media SET track_number = ?, album_id = ? WHERE id_media = ?",
                i + 1, sqlite::ForeignKey{ a2->id() }, m->id() );
        second.push_back( m->id() );
    }
    for ( auto i = 0; i < 20; ++i )
    {
        auto pick = T->ml->radioAnotherVersion( w, first[1] );
        ASSERT_EQ( w, pick.workId );
        ASSERT_EQ( a2->id(), pick.albumId );
        ASSERT_TRUE( second == pick.mediaIds );
        pick = T->ml->radioAnotherVersion( w, second[0] );
        ASSERT_EQ( a1->id(), pick.albumId );
    }
    /* One recording only: nothing else to offer */
    auto lone = T->addWork( c->id(), "Lone", 2, a1->id() );
    ASSERT_TRUE( T->ml->radioAnotherVersion( lone, 0 ).empty() );
    ASSERT_TRUE( T->ml->radioAnotherVersion( 9999, 1 ).empty() );
}

int main( int ac, char** av )
{
    INIT_TESTS_C( RadioEngineTests );

    ADD_TEST( SkipRules );
    ADD_TEST( ThumbsAndRatings );
    ADD_TEST( ScoreStaysInRange );
    ADD_TEST( WeightDoublesPerStar );
    ADD_TEST( ChooseIndex );
    ADD_TEST( ParseFilter );
    ADD_TEST( EmptyLibrary );
    ADD_TEST( PicksAWholeWork );
    ADD_TEST( MovementsAreInOrder );
    ADD_TEST( CategoryStation );
    ADD_TEST( ComposerStation );
    ADD_TEST( GenreStation );
    ADD_TEST( GenreStationKeepsWholeWorks );
    ADD_TEST( LooseTrackIsAPiece );
    ADD_TEST( LooseTracksAreMixedWithWorks );
    ADD_TEST( LooseTrackGenreStation );
    ADD_TEST( LooseTrackFeedback );
    ADD_TEST( LooseTrackRepeatGuard );
    ADD_TEST( BadStations );
    ADD_TEST( StationStats );
    ADD_TEST( RepeatGuard );
    ADD_TEST( RepeatGuardSkipsCount );
    ADD_TEST( SmallStationStillPlays );
    ADD_TEST( RatingsBiasTheDraw );
    ADD_TEST( ThumbsMoveTheOdds );
    ADD_TEST( TuningChangesTheOdds );
    ADD_TEST( TuningIsKeptInRange );
    ADD_TEST( RatingOverridesThumbs );
    ADD_TEST( SameComposerIsLessLikely );
    ADD_TEST( ExplainShowsScoreAndFactors );
    ADD_TEST( AnotherVersion );
    ADD_TEST( ContextFeatures );
    ADD_TEST( ContextModelLearns );
    ADD_TEST( ContextModelDistrustsSmallSamples );
    ADD_TEST( ContextIsRecorded );
    ADD_TEST( ContextShiftsTheOdds );
    ADD_TEST( MoodShiftsTheOdds );
    ADD_TEST( CalendarKnownDates );
    ADD_TEST( DaylightShiftsTheOdds );
    ADD_TEST( SeasonsAndHolidaysShiftTheOdds );
    ADD_TEST( MomentumLeansAndVaries );

    END_TESTS
}
