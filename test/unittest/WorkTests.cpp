#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "UnitTests.h"

#include "Composer.h"
#include "Work.h"
#include "Media.h"
#include "Album.h"
#include "database/SqliteErrors.h"

struct WorkTests : public Tests
{
    std::shared_ptr<Composer> composer;
    std::shared_ptr<Work> w;

    virtual void TestSpecificSetup() override
    {
        composer = ml->createComposer( "composer" );
        w = Work::create( ml.get(), composer->id(), "Symphony No. 9" );
    }
};

static void Create( WorkTests* T )
{
    ASSERT_NE( nullptr, T->w );
    ASSERT_NE( 0, T->w->id() );
    ASSERT_EQ( T->composer->id(), T->w->composerId() );
    ASSERT_EQ( "Symphony No. 9", T->w->title() );
    ASSERT_EQ( 0u, T->w->nbTracks() );
    ASSERT_EQ( 0u, T->w->nbPresentTracks() );
}

static void FromTitle( WorkTests* T )
{
    auto w2 = Work::fromTitle( T->ml.get(), T->composer->id(), "Symphony No. 9" );
    ASSERT_NE( nullptr, w2 );
    ASSERT_EQ( T->w->id(), w2->id() );
    ASSERT_EQ( nullptr,
               Work::fromTitle( T->ml.get(), T->composer->id(), "unknown" ) );
}

static void CaseAndAccents( WorkTests* T )
{
    auto w2 = Work::fromTitle( T->ml.get(), T->composer->id(), "SYMPHONY NO. 9" );
    ASSERT_NE( nullptr, w2 );
    ASSERT_EQ( T->w->id(), w2->id() );

    auto w3 = Work::create( T->ml.get(), T->composer->id(), "Sérénade" );
    ASSERT_NE( nullptr, w3 );
    auto w4 = Work::fromTitle( T->ml.get(), T->composer->id(), "serenade" );
    ASSERT_NE( nullptr, w4 );
    ASSERT_EQ( w3->id(), w4->id() );
}

static void PerComposer( WorkTests* T )
{
    /* The same title under another composer is a different work */
    auto other = T->ml->createComposer( "other composer" );
    ASSERT_NE( nullptr, other );
    auto w2 = Work::create( T->ml.get(), other->id(), "Symphony No. 9" );
    ASSERT_NE( nullptr, w2 );
    ASSERT_NE( T->w->id(), w2->id() );

    /* But the same title twice under the same composer is refused */
    ASSERT_THROW( Work::create( T->ml.get(), T->composer->id(), "Symphony No. 9" ),
                  sqlite::errors::ConstraintUnique );
}

static void NbTracks( WorkTests* T )
{
    auto m = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track.mp3", IMedia::Type::Audio ) );
    auto m2 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track2.mp3", IMedia::Type::Audio ) );
    ASSERT_TRUE( m->setWork( T->w->id() ) );
    ASSERT_TRUE( m2->setWork( T->w->id() ) );

    auto w = Work::fetch( T->ml.get(), T->w->id() );
    ASSERT_NON_NULL( w );
    ASSERT_EQ( 2u, w->nbTracks() );
    ASSERT_EQ( 2u, w->nbPresentTracks() );

    T->ml->deleteMedia( m->id() );
    w = Work::fetch( T->ml.get(), T->w->id() );
    ASSERT_EQ( 1u, w->nbTracks() );

    /* Deleting the last track removes the now-empty work */
    T->ml->deleteMedia( m2->id() );
    w = Work::fetch( T->ml.get(), T->w->id() );
    ASSERT_EQ( nullptr, w );
}

static void Relink( WorkTests* T )
{
    auto w2 = Work::create( T->ml.get(), T->composer->id(), "Symphony No. 5" );
    ASSERT_NON_NULL( w2 );
    auto m = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track.mp3", IMedia::Type::Audio ) );
    ASSERT_TRUE( m->setWork( T->w->id() ) );
    ASSERT_TRUE( m->setWork( w2->id() ) );

    ASSERT_EQ( nullptr, Work::fetch( T->ml.get(), T->w->id() ) );
    auto w = Work::fetch( T->ml.get(), w2->id() );
    ASSERT_NON_NULL( w );
    ASSERT_EQ( 1u, w->nbTracks() );
}

static void ListForComposer( WorkTests* T )
{
    auto addTrack = [T]( const std::string& mrl, int64_t workId ) {
        auto m = std::static_pointer_cast<Media>(
                    T->ml->addMedia( mrl, IMedia::Type::Audio ) );
        ASSERT_TRUE( m->setWork( workId ) );
    };
    /* A work without present tracks isn't listed */
    ASSERT_EQ( 0u, T->composer->works( nullptr )->count() );

    auto w10 = Work::create( T->ml.get(), T->composer->id(), "Symphony No. 10" );
    auto w2 = Work::create( T->ml.get(), T->composer->id(), "Symphony No. 2" );
    auto other = T->ml->createComposer( "other" );
    auto otherWork = Work::create( T->ml.get(), other->id(), "Requiem" );
    addTrack( "a.mp3", T->w->id() );
    addTrack( "b.mp3", w10->id() );
    addTrack( "c.mp3", w2->id() );
    addTrack( "d.mp3", otherWork->id() );

    /* Fetch the composer again, through the public interface */
    auto composer = T->ml->composer( T->composer->id() );
    ASSERT_NON_NULL( composer );
    auto query = composer->works( nullptr );
    ASSERT_EQ( 3u, query->count() );
    auto works = query->all();
    ASSERT_EQ( 3u, works.size() );
    /* Natural order: 2, 9, 10 */
    ASSERT_EQ( "Symphony No. 2", works[0]->title() );
    ASSERT_EQ( "Symphony No. 9", works[1]->title() );
    ASSERT_EQ( "Symphony No. 10", works[2]->title() );
    ASSERT_EQ( T->composer->id(), works[0]->composerId() );
    ASSERT_EQ( 1u, works[0]->nbPresentTracks() );

    QueryParameters params{};
    params.desc = true;
    works = composer->works( &params )->all();
    ASSERT_EQ( 3u, works.size() );
    ASSERT_EQ( "Symphony No. 10", works[0]->title() );

    auto w = T->ml->work( otherWork->id() );
    ASSERT_NON_NULL( w );
    ASSERT_EQ( "Requiem", w->title() );
}

static void Tracks( WorkTests* T )
{
    auto addTrack = [T]( const std::string& mrl, int64_t workId,
                         uint32_t movement, std::shared_ptr<Album> album ) {
        auto m = std::static_pointer_cast<Media>(
                    T->ml->addMedia( mrl, IMedia::Type::Audio ) );
        if ( album != nullptr )
            album->addTrack( m, movement, 0, 0, nullptr );
        m->setWork( workId );
        m->setMovement( movement, "movement " + std::to_string( movement ) );
        return m;
    };
    auto rec1 = T->ml->createAlbum( "Recording 1" );
    auto rec2 = T->ml->createAlbum( "Recording 2" );
    auto other = Work::create( T->ml.get(), T->composer->id(), "Other work" );

    /* Added out of order, across two recordings */
    addTrack( "r2-m2.mp3", T->w->id(), 2, rec2 );
    addTrack( "r1-m3.mp3", T->w->id(), 3, rec1 );
    addTrack( "r1-m0.mp3", T->w->id(), 0, rec1 );
    addTrack( "r1-m1.mp3", T->w->id(), 1, rec1 );
    addTrack( "r2-m1.mp3", T->w->id(), 1, rec2 );
    addTrack( "other.mp3", other->id(), 1, rec1 );

    auto w = T->ml->work( T->w->id() );
    ASSERT_NON_NULL( w );
    auto query = w->tracks( nullptr );
    ASSERT_EQ( 5u, query->count() );
    auto tracks = query->all();
    ASSERT_EQ( 5u, tracks.size() );
    ASSERT_EQ( "r1-m1.mp3", tracks[0]->title() );
    ASSERT_EQ( "r1-m3.mp3", tracks[1]->title() );
    /* No movement number: last of its recording */
    ASSERT_EQ( "r1-m0.mp3", tracks[2]->title() );
    ASSERT_EQ( "r2-m1.mp3", tracks[3]->title() );
    ASSERT_EQ( "r2-m2.mp3", tracks[4]->title() );

    auto m = std::static_pointer_cast<Media>( tracks[0] );
    ASSERT_EQ( 1u, m->movementNumber() );
    ASSERT_EQ( "movement 1", m->movementName() );
}

int main( int ac, char** av )
{
    INIT_TESTS_C( WorkTests )

    ADD_TEST( Create );
    ADD_TEST( FromTitle );
    ADD_TEST( CaseAndAccents );
    ADD_TEST( PerComposer );
    ADD_TEST( NbTracks );
    ADD_TEST( Relink );
    ADD_TEST( ListForComposer );
    ADD_TEST( Tracks );

    END_TESTS
}