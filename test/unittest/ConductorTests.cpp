#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "UnitTests.h"

#include "Conductor.h"
#include "Media.h"

struct ConductorTests : public Tests
{
    std::shared_ptr<Conductor> c;

    virtual void TestSpecificSetup() override
    {
        c = Conductor::create( ml.get(), "conductor" );
    }
};

static void Create( ConductorTests* T )
{
    ASSERT_NON_NULL( T->c );
    ASSERT_NE( 0, T->c->id() );
    ASSERT_EQ( "conductor", T->c->name() );
    ASSERT_EQ( 0u, T->c->nbTracks() );
    ASSERT_EQ( 0u, T->c->nbPresentTracks() );
}

static void FromName( ConductorTests* T )
{
    auto c2 = Conductor::fromName( T->ml.get(), "CONDUCTOR" );
    ASSERT_NON_NULL( c2 );
    ASSERT_EQ( T->c->id(), c2->id() );
    ASSERT_EQ( nullptr, Conductor::fromName( T->ml.get(), "unknown" ) );
}

static void Accents( ConductorTests* T )
{
    auto c2 = Conductor::create( T->ml.get(), "Antal Doráti" );
    ASSERT_NON_NULL( c2 );
    auto c3 = Conductor::fromName( T->ml.get(), "Antal Dorati" );
    ASSERT_NON_NULL( c3 );
    ASSERT_EQ( c2->id(), c3->id() );
    ASSERT_EQ( "Antal Doráti", c3->name() );
}

static void NbTracks( ConductorTests* T )
{
    auto m = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track.mp3", IMedia::Type::Audio ) );
    auto m2 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track2.mp3", IMedia::Type::Audio ) );
    ASSERT_TRUE( m->setConductor( T->c->id() ) );
    ASSERT_TRUE( m2->setConductor( T->c->id() ) );

    auto c = Conductor::fetch( T->ml.get(), T->c->id() );
    ASSERT_NON_NULL( c );
    ASSERT_EQ( 2u, c->nbTracks() );
    ASSERT_EQ( 2u, c->nbPresentTracks() );

    T->ml->deleteMedia( m->id() );
    c = Conductor::fetch( T->ml.get(), T->c->id() );
    ASSERT_EQ( 1u, c->nbTracks() );

    T->ml->deleteMedia( m2->id() );
    ASSERT_EQ( nullptr, Conductor::fetch( T->ml.get(), T->c->id() ) );
}

static void Relink( ConductorTests* T )
{
    auto c2 = Conductor::create( T->ml.get(), "other" );
    auto m = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track.mp3", IMedia::Type::Audio ) );
    ASSERT_TRUE( m->setConductor( T->c->id() ) );
    ASSERT_TRUE( m->setConductor( c2->id() ) );

    ASSERT_EQ( nullptr, Conductor::fetch( T->ml.get(), T->c->id() ) );
    auto c = Conductor::fetch( T->ml.get(), c2->id() );
    ASSERT_NON_NULL( c );
    ASSERT_EQ( 1u, c->nbTracks() );

    /* The link survives a reload from the database */
    auto reloaded = std::static_pointer_cast<Media>( T->ml->media( m->id() ) );
    ASSERT_EQ( c2->id(), reloaded->conductorId() );
}

int main( int ac, char** av )
{
    INIT_TESTS_C( ConductorTests )

    ADD_TEST( Create );
    ADD_TEST( FromName );
    ADD_TEST( Accents );
    ADD_TEST( NbTracks );
    ADD_TEST( Relink );

    END_TESTS
}
