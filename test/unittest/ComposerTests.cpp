#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "UnitTests.h"

#include "Composer.h"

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

int main( int ac, char** av )
{
    INIT_TESTS_C( ComposerTests )

    ADD_TEST( Create );
    ADD_TEST( FromName );
    ADD_TEST( CaseInsensitive );

    END_TESTS
}
