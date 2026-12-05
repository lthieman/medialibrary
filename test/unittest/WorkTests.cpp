#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "UnitTests.h"

#include "Composer.h"
#include "Work.h"
#include "Media.h"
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

int main( int ac, char** av )
{
    INIT_TESTS_C( WorkTests )

    ADD_TEST( Create );
    ADD_TEST( FromTitle );
    ADD_TEST( CaseAndAccents );
    ADD_TEST( PerComposer );
    ADD_TEST( NbTracks );
    ADD_TEST( Relink );

    END_TESTS
}