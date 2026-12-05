#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "UnitTests.h"

#include "Ensemble.h"
#include "Media.h"

struct EnsembleTests : public Tests
{
    std::shared_ptr<Ensemble> c;

    virtual void TestSpecificSetup() override
    {
        c = Ensemble::create( ml.get(), "ensemble" );
    }
};

static void Create( EnsembleTests* T )
{
    ASSERT_NON_NULL( T->c );
    ASSERT_NE( 0, T->c->id() );
    ASSERT_EQ( "ensemble", T->c->name() );
    ASSERT_EQ( 0u, T->c->nbTracks() );
    ASSERT_EQ( 0u, T->c->nbPresentTracks() );
}

static void FromName( EnsembleTests* T )
{
    auto c2 = Ensemble::fromName( T->ml.get(), "ENSEMBLE" );
    ASSERT_NON_NULL( c2 );
    ASSERT_EQ( T->c->id(), c2->id() );
    ASSERT_EQ( nullptr, Ensemble::fromName( T->ml.get(), "unknown" ) );
}

static void Accents( EnsembleTests* T )
{
    auto c2 = Ensemble::create( T->ml.get(), "Orchestre de l'Opéra" );
    ASSERT_NON_NULL( c2 );
    auto c3 = Ensemble::fromName( T->ml.get(), "orchestre de l'opera" );
    ASSERT_NON_NULL( c3 );
    ASSERT_EQ( c2->id(), c3->id() );
    ASSERT_EQ( "Orchestre de l'Opéra", c3->name() );
}

static void NbTracks( EnsembleTests* T )
{
    auto m = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track.mp3", IMedia::Type::Audio ) );
    auto m2 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track2.mp3", IMedia::Type::Audio ) );
    ASSERT_TRUE( m->setEnsemble( T->c->id() ) );
    ASSERT_TRUE( m2->setEnsemble( T->c->id() ) );

    auto c = Ensemble::fetch( T->ml.get(), T->c->id() );
    ASSERT_NON_NULL( c );
    ASSERT_EQ( 2u, c->nbTracks() );
    ASSERT_EQ( 2u, c->nbPresentTracks() );

    T->ml->deleteMedia( m->id() );
    c = Ensemble::fetch( T->ml.get(), T->c->id() );
    ASSERT_EQ( 1u, c->nbTracks() );

    T->ml->deleteMedia( m2->id() );
    ASSERT_EQ( nullptr, Ensemble::fetch( T->ml.get(), T->c->id() ) );
}

static void Relink( EnsembleTests* T )
{
    auto c2 = Ensemble::create( T->ml.get(), "other" );
    auto m = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track.mp3", IMedia::Type::Audio ) );
    ASSERT_TRUE( m->setEnsemble( T->c->id() ) );
    ASSERT_TRUE( m->setEnsemble( c2->id() ) );

    ASSERT_EQ( nullptr, Ensemble::fetch( T->ml.get(), T->c->id() ) );
    auto c = Ensemble::fetch( T->ml.get(), c2->id() );
    ASSERT_NON_NULL( c );
    ASSERT_EQ( 1u, c->nbTracks() );

    /* The link survives a reload from the database */
    auto reloaded = std::static_pointer_cast<Media>( T->ml->media( m->id() ) );
    ASSERT_EQ( c2->id(), reloaded->ensembleId() );
}

int main( int ac, char** av )
{
    INIT_TESTS_C( EnsembleTests )

    ADD_TEST( Create );
    ADD_TEST( FromName );
    ADD_TEST( Accents );
    ADD_TEST( NbTracks );
    ADD_TEST( Relink );

    END_TESTS
}
