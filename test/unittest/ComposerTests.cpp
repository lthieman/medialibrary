#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "UnitTests.h"

#include "Composer.h"
#include "Media.h"

struct ComposerTests : public Tests
{
    std::shared_ptr<Composer> c;

    virtual void TestSpecificSetup() override
    {
        c = ml->createComposer( "composer" );
    }
};

static void Create( ComposerTests* T )
{
    ASSERT_NE( nullptr, T->c );
    ASSERT_NE( 0, T->c->id() );
    ASSERT_EQ( "composer", T->c->name() );
    ASSERT_EQ( 0u, T->c->nbTracks() );
    ASSERT_EQ( 0u, T->c->nbPresentTracks() );
}

static void FromName( ComposerTests* T )
{
    auto c2 = Composer::fromName( T->ml.get(), "composer" );
    ASSERT_NE( nullptr, c2 );
    ASSERT_EQ( T->c->id(), c2->id() );
    ASSERT_EQ( nullptr, Composer::fromName( T->ml.get(), "unknown" ) );
}

static void CaseInsensitive( ComposerTests* T )
{
    auto c2 = Composer::fromName( T->ml.get(), "COMPOSER" );
    ASSERT_NE( nullptr, c2 );
    ASSERT_EQ( T->c->id(), c2->id() );
}

static void NbTracks( ComposerTests* T )
{
    auto m = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track.mp3", IMedia::Type::Audio ) );
    auto m2 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track2.mp3", IMedia::Type::Audio ) );
    ASSERT_TRUE( m->setComposer( T->c->id() ) );
    ASSERT_TRUE( m2->setComposer( T->c->id() ) );

    auto c = Composer::fetch( T->ml.get(), T->c->id() );
    ASSERT_NON_NULL( c );
    ASSERT_EQ( 2u, c->nbTracks() );
    ASSERT_EQ( 2u, c->nbPresentTracks() );

    T->ml->deleteMedia( m->id() );
    c = Composer::fetch( T->ml.get(), T->c->id() );
    ASSERT_EQ( 1u, c->nbTracks() );

    T->ml->deleteMedia( m2->id() );
    c = Composer::fetch( T->ml.get(), T->c->id() );
    ASSERT_EQ( nullptr, c );
}

static void Relink( ComposerTests* T )
{
    auto c2 = T->ml->createComposer( "other" );
    auto m = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track.mp3", IMedia::Type::Audio ) );
    ASSERT_TRUE( m->setComposer( T->c->id() ) );
    ASSERT_TRUE( m->setComposer( c2->id() ) );

    ASSERT_EQ( nullptr, Composer::fetch( T->ml.get(), T->c->id() ) );
    auto c = Composer::fetch( T->ml.get(), c2->id() );
    ASSERT_NON_NULL( c );
    ASSERT_EQ( 1u, c->nbTracks() );
}

int main( int ac, char** av )
{
    INIT_TESTS_C( ComposerTests )

    ADD_TEST( Create );
    ADD_TEST( FromName );
    ADD_TEST( CaseInsensitive );
    ADD_TEST( NbTracks );
    ADD_TEST( Relink );

    END_TESTS
}
