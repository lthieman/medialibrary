#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "UnitTests.h"

#include "Composer.h"
#include "Media.h"
#include "Work.h"
#include "utils/Strings.h"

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

static void Mbid( ComposerTests* T )
{
    const std::string id = "1f9df192-a621-4f54-8850-2c5373b7eac9";
    auto c = Composer::create( T->ml.get(), "Ludwig van Beethoven", id );
    ASSERT_NON_NULL( c );
    ASSERT_EQ( id, c->mbid() );
    auto found = Composer::fromMbid( T->ml.get(), id );
    ASSERT_NON_NULL( found );
    ASSERT_EQ( c->id(), found->id() );
    ASSERT_EQ( nullptr, Composer::fromMbid( T->ml.get(), "unknown" ) );
    ASSERT_EQ( nullptr, Composer::fromMbid( T->ml.get(), "" ) );

    /* A composer without an id gets one later */
    auto d = Composer::create( T->ml.get(), "Johann Sebastian Bach" );
    ASSERT_NON_NULL( d );
    ASSERT_EQ( std::string(), d->mbid() );
    ASSERT_EQ( nullptr, Composer::fromMbid( T->ml.get(), "24f1766e-9635-4d58-a4d4-9413f9f98a4c" ) );
    ASSERT_TRUE( d->setMbid( "24f1766e-9635-4d58-a4d4-9413f9f98a4c" ) );
    auto again = Composer::fromMbid( T->ml.get(), "24f1766e-9635-4d58-a4d4-9413f9f98a4c" );
    ASSERT_NON_NULL( again );
    ASSERT_EQ( d->id(), again->id() );
    ASSERT_EQ( "Johann Sebastian Bach", again->name() );
}

static void NormalizeName( ComposerTests* )
{
    using medialibrary::utils::str::normalizeName;
    ASSERT_EQ( "Antonín Dvořák", normalizeName( "Antonín Dvořák (1841-1904)" ) );
    ASSERT_EQ( "Bach", normalizeName( "  Bach  (c. 1685-1750) " ) );
    ASSERT_EQ( "Mahler", normalizeName( "Mahler (b. 1860)" ) );
    ASSERT_EQ( "Satie", normalizeName( "Satie (1866\xE2\x80\x93" "1925)" ) );
    ASSERT_EQ( "Antonín Dvořák", normalizeName( "Antonín Dvořák (1841-1904). Lyrics: Vítězslav Hálek" ) );
    ASSERT_EQ( "Ravel", normalizeName( "Ravel (1875-1937) (1900)" ) );
    ASSERT_EQ( "Felix Mendelssohn", normalizeName( "Felix   Mendelssohn" ) );
    ASSERT_EQ( "Handel (arr. Smith)", normalizeName( "Handel (arr. Smith)" ) );
    ASSERT_EQ( "(1900)", normalizeName( "(1900)" ) );
    ASSERT_EQ( "", normalizeName( "   " ) );
}

static void FoldName( ComposerTests* )
{
    using medialibrary::utils::str::foldName;
    ASSERT_EQ( "antonin dvorak", foldName( "Antonín Dvořák" ) );
    ASSERT_EQ( "antonin dvorak", foldName( "ANTONIN DVORAK" ) );
    ASSERT_EQ( foldName( "Antonín Dvořák" ), foldName( "Antonin Dvorak" ) );
    ASSERT_EQ( "felix mendelssohn", foldName( "Felix Mendelssohn" ) );
    ASSERT_EQ( "", foldName( "" ) );
}

static void SortName( ComposerTests* )
{
    using medialibrary::utils::str::sortName;
    ASSERT_EQ( "beethoven ludwig van", sortName( "Ludwig van Beethoven" ) );
    ASSERT_EQ( "dvorak antonin", sortName( "Antonín Dvořák" ) );
    ASSERT_EQ( "bach johann sebastian", sortName( "Bach, Johann Sebastian" ) );
    ASSERT_EQ( "strauss johann ii", sortName( "Johann Strauss II" ) );
    ASSERT_EQ( "bach johann sebastian", sortName( "Johann Sebastian Bach (1685-1750)" ) );
    ASSERT_EQ( "palestrina", sortName( "Palestrina" ) );
    ASSERT_EQ( "", sortName( "" ) );
}

static void DisplayName( ComposerTests* )
{
    using medialibrary::utils::str::surnameFirst;
    ASSERT_EQ( "Beethoven, Ludwig van", surnameFirst( "Ludwig van Beethoven" ) );
    ASSERT_EQ( "Dvořák, Antonín", surnameFirst( "Antonín Dvořák" ) );
    ASSERT_EQ( "Bach, Johann Sebastian", surnameFirst( "Bach, Johann Sebastian" ) );
    ASSERT_EQ( "Strauss, Johann II", surnameFirst( "Johann Strauss II" ) );
    ASSERT_EQ( "Mozart, Wolfgang Amadeus", surnameFirst( "Wolfgang Amadeus Mozart (1756-1791)" ) );
    ASSERT_EQ( "Palestrina", surnameFirst( "Palestrina" ) );
    ASSERT_EQ( "", surnameFirst( "" ) );
}

static void LeadingRoman( ComposerTests* )
{
    using medialibrary::utils::str::leadingRoman;
    ASSERT_EQ( 1u, leadingRoman( "I. Allegro molto" ) );
    ASSERT_EQ( 4u, leadingRoman( "IV. Finale" ) );
    ASSERT_EQ( 9u, leadingRoman( "IX) Presto" ) );
    ASSERT_EQ( 14u, leadingRoman( "  XIV. Scherzo" ) );
    ASSERT_EQ( 0u, leadingRoman( "Allegro" ) );
    ASSERT_EQ( 0u, leadingRoman( "Vivace" ) );
    ASSERT_EQ( 0u, leadingRoman( "I want it" ) );
    ASSERT_EQ( 0u, leadingRoman( "iv. lower" ) );
    ASSERT_EQ( 0u, leadingRoman( "IV" ) );
    ASSERT_EQ( 0u, leadingRoman( "" ) );
}

static void SortBySurname( ComposerTests* T )
{
    std::vector<std::string> names = { "Ludwig van Beethoven", "Johann Sebastian Bach",
                                       "Antonín Dvořák", "Béla Bartók" };
    int i = 0;
    for ( const auto& n : names )
    {
        auto c = T->ml->createComposer( n );
        auto m = std::static_pointer_cast<Media>(
                    T->ml->addMedia( "t" + std::to_string( i++ ) + ".mp3", IMedia::Type::Audio ) );
        ASSERT_TRUE( m->setComposer( c->id() ) );
    }
    auto composers = T->ml->composers( nullptr )->all();
    ASSERT_EQ( 4u, composers.size() );
    ASSERT_EQ( "Johann Sebastian Bach", composers[0]->name() );
    ASSERT_EQ( "Béla Bartók", composers[1]->name() );
    ASSERT_EQ( "Ludwig van Beethoven", composers[2]->name() );
    ASSERT_EQ( "Antonín Dvořák", composers[3]->name() );
}

static void Accents( ComposerTests* T )
{
    auto c2 = T->ml->createComposer( "Antonín Dvořák" );
    ASSERT_NON_NULL( c2 );
    auto c3 = Composer::fromName( T->ml.get(), "Antonin Dvorak" );
    ASSERT_NON_NULL( c3 );
    ASSERT_EQ( c2->id(), c3->id() );
    ASSERT_EQ( "Antonín Dvořák", c3->name() );
}

static void ListAll( ComposerTests* T )
{
    /* A composer without present tracks isn't listed */
    auto composers = T->ml->composers( nullptr )->all();
    ASSERT_EQ( 0u, composers.size() );

    auto bach = T->ml->createComposer( "Bach" );
    auto dvorak = T->ml->createComposer( "Dvořák" );
    auto m = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track.mp3", IMedia::Type::Audio ) );
    auto m2 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track2.mp3", IMedia::Type::Audio ) );
    ASSERT_TRUE( m->setComposer( dvorak->id() ) );
    ASSERT_TRUE( m2->setComposer( bach->id() ) );

    auto query = T->ml->composers( nullptr );
    ASSERT_EQ( 2u, query->count() );
    composers = query->all();
    ASSERT_EQ( 2u, composers.size() );
    ASSERT_EQ( "Bach", composers[0]->name() );
    ASSERT_EQ( "Dvořák", composers[1]->name() );
    ASSERT_EQ( 1u, composers[0]->nbPresentTracks() );

    QueryParameters params{};
    params.desc = true;
    composers = T->ml->composers( &params )->all();
    ASSERT_EQ( 2u, composers.size() );
    ASSERT_EQ( "Dvořák", composers[0]->name() );

    auto c = T->ml->composer( bach->id() );
    ASSERT_NON_NULL( c );
    ASSERT_EQ( "Bach", c->name() );
}

static void Search( ComposerTests* T )
{
    auto bach = T->ml->createComposer( "Johann Sebastian Bach" );
    auto dvorak = T->ml->createComposer( "Antonín Dvořák" );
    auto m = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track.mp3", IMedia::Type::Audio ) );
    auto m2 = std::static_pointer_cast<Media>(
                T->ml->addMedia( "track2.mp3", IMedia::Type::Audio ) );
    ASSERT_TRUE( m->setComposer( dvorak->id() ) );
    ASSERT_TRUE( m2->setComposer( bach->id() ) );

    /* Substring, case- and accent-insensitive */
    auto composers = T->ml->searchComposers( "DVORAK", nullptr )->all();
    ASSERT_EQ( 1u, composers.size() );
    ASSERT_EQ( "Antonín Dvořák", composers[0]->name() );
    ASSERT_EQ( 1u, T->ml->searchComposers( "bast", nullptr )->count() );
    ASSERT_EQ( 0u, T->ml->searchComposers( "mozart", nullptr )->count() );
    /* LIKE wildcards are literal */
    ASSERT_EQ( 0u, T->ml->searchComposers( "%", nullptr )->count() );
    ASSERT_EQ( 0u, T->ml->searchComposers( "_", nullptr )->count() );
    /* Missing composers only with includeMissing */
    QueryParameters params{};
    params.includeMissing = true;
    ASSERT_EQ( 1u, T->ml->searchComposers( "bach", &params )->count() );
}

static void TracksWithoutWork( ComposerTests* T )
{
    auto addTrack = [T]( const std::string& mrl, int64_t composerId ) {
        auto m = std::static_pointer_cast<Media>(
                    T->ml->addMedia( mrl, IMedia::Type::Audio ) );
        ASSERT_TRUE( m->setComposer( composerId ) );
        return m;
    };
    auto other = T->ml->createComposer( "other" );
    auto work = Work::create( T->ml.get(), T->c->id(), "Symphony No. 9" );

    auto withWork = addTrack( "a.mp3", T->c->id() );
    ASSERT_TRUE( withWork->setWork( work->id() ) );
    addTrack( "c.mp3", T->c->id() );
    addTrack( "b.mp3", T->c->id() );
    addTrack( "other.mp3", other->id() );

    auto composer = T->ml->composer( T->c->id() );
    ASSERT_NON_NULL( composer );
    auto query = composer->tracksWithoutWork( nullptr );
    ASSERT_EQ( 2u, query->count() );
    auto tracks = query->all();
    ASSERT_EQ( 2u, tracks.size() );
    /* Same album (none): file name order */
    ASSERT_EQ( "b.mp3", tracks[0]->title() );
    ASSERT_EQ( "c.mp3", tracks[1]->title() );

    /* Once it gets a work, a track leaves the list */
    auto m = std::static_pointer_cast<Media>( tracks[0] );
    ASSERT_TRUE( m->setWork( work->id() ) );
    ASSERT_EQ( 1u, composer->tracksWithoutWork( nullptr )->count() );

    /* The other composer's track isn't mixed in */
    auto otherTracks = T->ml->composer( other->id() )->tracksWithoutWork( nullptr )->all();
    ASSERT_EQ( 1u, otherTracks.size() );
    ASSERT_EQ( "other.mp3", otherTracks[0]->title() );
}

static void Tracks( ComposerTests* T )
{
    auto addTrack = [T]( const std::string& mrl, int64_t composerId, int64_t workId,
                         uint32_t movement ) {
        auto m = std::static_pointer_cast<Media>(
                    T->ml->addMedia( mrl, IMedia::Type::Audio ) );
        ASSERT_TRUE( m->setComposer( composerId ) );
        if ( workId != 0 )
            ASSERT_TRUE( m->setWork( workId ) );
        if ( movement != 0 )
            ASSERT_TRUE( m->setMovement( movement, "" ) );
    };
    auto other = T->ml->createComposer( "other" );
    auto wb = Work::create( T->ml.get(), T->c->id(), "B work" );
    auto wa = Work::create( T->ml.get(), T->c->id(), "A work" );
    addTrack( "b2.mp3", T->c->id(), wb->id(), 2 );
    addTrack( "loose.mp3", T->c->id(), 0, 0 );
    addTrack( "a1.mp3", T->c->id(), wa->id(), 1 );
    addTrack( "b1.mp3", T->c->id(), wb->id(), 1 );
    addTrack( "other.mp3", other->id(), 0, 0 );

    auto composer = T->ml->composer( T->c->id() );
    ASSERT_NON_NULL( composer );
    auto query = composer->tracks( nullptr );
    ASSERT_EQ( 4u, query->count() );
    auto tracks = query->all();
    ASSERT_EQ( 4u, tracks.size() );
    /* Works by title, movements in order, tracks without a work last */
    ASSERT_EQ( "a1.mp3", tracks[0]->title() );
    ASSERT_EQ( "b1.mp3", tracks[1]->title() );
    ASSERT_EQ( "b2.mp3", tracks[2]->title() );
    ASSERT_EQ( "loose.mp3", tracks[3]->title() );
}

int main( int ac, char** av )
{
    INIT_TESTS_C( ComposerTests )

    ADD_TEST( Create );
    ADD_TEST( FromName );
    ADD_TEST( CaseInsensitive );
    ADD_TEST( NbTracks );
    ADD_TEST( Relink );
    ADD_TEST( Mbid );
    ADD_TEST( NormalizeName );
    ADD_TEST( FoldName );
    ADD_TEST( SortName );
    ADD_TEST( DisplayName );
    ADD_TEST( LeadingRoman );
    ADD_TEST( SortBySurname );
    ADD_TEST( Accents );
    ADD_TEST( ListAll );
    ADD_TEST( Search );
    ADD_TEST( TracksWithoutWork );
    ADD_TEST( Tracks );

    END_TESTS
}
