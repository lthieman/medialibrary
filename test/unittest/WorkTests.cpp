#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "UnitTests.h"

#include "Composer.h"
#include "Work.h"
#include "Media.h"
#include "Album.h"
#include "database/SqliteErrors.h"
#include "utils/Catalogue.h"
#include "utils/WorkCategory.h"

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

static void SortByCatalogue( WorkTests* T )
{
    auto add = [T]( const std::string& title ) {
        auto w = Work::create( T->ml.get(), T->composer->id(), title );
        auto m = std::static_pointer_cast<Media>(
                    T->ml->addMedia( title + ".mp3", IMedia::Type::Audio ) );
        ASSERT_TRUE( m->setWork( w->id() ) );
    };
    add( "Sonata, op. 10 no. 10" );
    add( "Rondo" );
    add( "Sonata, op. 10 no. 2" );
    add( "Fugue, BWV 5" );
    add( "Sonata, op. 9" );
    auto composer = T->ml->composer( T->composer->id() );
    ASSERT_NON_NULL( composer );

    QueryParameters params{};
    params.sort = SortingCriteria::CatalogueNumber;
    auto works = composer->works( &params )->all();
    ASSERT_EQ( 5u, works.size() );
    /* Op. is the main catalogue (3 works), BWV has only one */
    ASSERT_EQ( "Sonata, op. 9", works[0]->title() );
    ASSERT_EQ( "Sonata, op. 10 no. 2", works[1]->title() );
    ASSERT_EQ( "Sonata, op. 10 no. 10", works[2]->title() );
    ASSERT_EQ( "Fugue, BWV 5", works[3]->title() );
    ASSERT_EQ( "Rondo", works[4]->title() );

    params.desc = true;
    works = composer->works( &params )->all();
    ASSERT_EQ( 5u, works.size() );
    ASSERT_EQ( "Fugue, BWV 5", works[0]->title() );
    ASSERT_EQ( "Sonata, op. 10 no. 10", works[1]->title() );
    ASSERT_EQ( "Sonata, op. 9", works[3]->title() );
    ASSERT_EQ( "Rondo", works[4]->title() );
}

static void SortByCategory( WorkTests* T )
{
    auto add = [T]( const std::string& title ) {
        auto w = Work::create( T->ml.get(), T->composer->id(), title );
        auto m = std::static_pointer_cast<Media>(
                    T->ml->addMedia( title + ".mp3", IMedia::Type::Audio ) );
        ASSERT_TRUE( m->setWork( w->id() ) );
    };
    add( "Piano Sonata no. 2, op. 2 no. 2" );
    add( "Bagatelle, op. 33 no. 1" );
    add( "Symphony no. 9, op. 125" );
    add( "Piano Sonata no. 1, op. 2 no. 1" );
    add( "Symphony no. 1, op. 21" );
    add( "Fidelio" );
    add( "Violin Concerto, op. 61" );
    auto composer = T->ml->composer( T->composer->id() );

    QueryParameters params{};
    params.sort = SortingCriteria::Category;
    auto works = composer->works( &params )->all();
    ASSERT_EQ( 7u, works.size() );
    /* Symphonies, concertos, sonatas, piano pieces, other; by title inside */
    ASSERT_EQ( "Symphony no. 1, op. 21", works[0]->title() );
    ASSERT_EQ( "Symphony no. 9, op. 125", works[1]->title() );
    ASSERT_EQ( "Violin Concerto, op. 61", works[2]->title() );
    ASSERT_EQ( "Piano Sonata no. 1, op. 2 no. 1", works[3]->title() );
    ASSERT_EQ( "Piano Sonata no. 2, op. 2 no. 2", works[4]->title() );
    ASSERT_EQ( "Bagatelle, op. 33 no. 1", works[5]->title() );
    ASSERT_EQ( "Fidelio", works[6]->title() );
    ASSERT_EQ( 0u, works[0]->category() );
    ASSERT_EQ( 10u, works[6]->category() );
}

static void Classify( WorkTests* )
{
    using medialibrary::utils::category::Category;
    using medialibrary::utils::category::classify;
    auto check = []( Category expected, const char* title ) {
        ASSERT_EQ( static_cast<uint32_t>( expected ),
                   static_cast<uint32_t>( classify( title ) ) );
    };
    check( Category::Symphony, "Symphony no. 24 in B-flat major, K. 173dA" );
    check( Category::Symphony, "Symfonie č. 2 B dur, op. 4" );
    check( Category::Symphony, "Sinfonie Nr. 5 c-Moll" );
    check( Category::Orchestral, "Symphonic Dances, op. 45" );
    check( Category::Concerto, "Concerto for Violin and Orchestra in D major Op. 77" );
    check( Category::Concerto, "Violinkonzert in e-Moll, op. 64" );
    check( Category::Concerto, "Italienisches Konzert F-Dur, BWV 971" );
    check( Category::ChamberMusic, "String Quartet no. 16 in F major, op. 135" );
    check( Category::ChamberMusic, "Klaviertrio Es-dur, Hob. XV:29" );
    check( Category::ChamberMusic, "Piano Quintet in E-flat major, op. 44" );
    check( Category::Sonata, "Sonata for Piano no. 28 in A major, op. 101" );
    check( Category::Sonata, "Sonate Nr. 1 G-Dur für Klavier und Violine" );
    check( Category::Variations, "Variationen über ein ungarishes Lied D-dur" );
    check( Category::Variations, "Variations brillantes on \"Je vends\" from the Opera \"Ludovic\"" );
    check( Category::SacredAndChoral, "Ein deutsches Requiem, op. 45" );
    check( Category::SacredAndChoral, "Mass in B minor, BWV 232" );
    check( Category::OperaAndBallet, "Swan Lake, ballet" );
    check( Category::Vocal, "Winterreise, D. 911" );
    check( Category::Vocal, "Song in G major, op. 74 no. 9" );
    check( Category::Orchestral, "Englische Suite Nr. 4 F-Dur, BWV 809" );
    check( Category::PianoAndSolo, "Präludium C-Dur, BWV 939" );
    check( Category::PianoAndSolo, "Étude in A minor, op. 25 no. 4" );
    check( Category::PianoAndSolo, "6 Klavierstücke, op. 118" );
    check( Category::PianoAndSolo, "Polonaise in F minor, op. 71 no. 3" );
    check( Category::Other, "The Tale of the Tsar Saltan" );
    check( Category::Other, "" );
    /* Whole words only where it matters */
    check( Category::Other, "Massimo" );
    check( Category::Other, "Operations" );
}

static void Catalogue( WorkTests* T )
{
    using medialibrary::utils::catalogue::Number;
    using medialibrary::utils::catalogue::parse;
    Number n;
    auto check = [&]( const char* title, const char* prefix, uint32_t major, uint32_t minor ) {
        n = Number{};
        ASSERT_TRUE( parse( title, n ) );
        ASSERT_EQ( std::string( prefix ), n.prefix );
        ASSERT_EQ( major, n.major );
        ASSERT_EQ( minor, n.minor );
    };
    check( "Partita no. 4 in D major, BWV 828", "BWV", 828u, 0u );
    check( "Sonate für Klavier Nr. 34 D-dur, Hob. XVI:33", "Hob", 16u, 33u );
    check( "Piano Trio in G, Hob. XV no. 41", "Hob", 15u, 41u );
    check( "Symphony no. 98 in B-flat major, Hob. I:98", "Hob", 1u, 98u );
    check( "Concerto, Hob. XVIII", "Hob", 18u, 0u );
    check( "Symphony no. 36 in C major, K. 425 \"Linz\"", "K", 425u, 0u );
    check( "Symphony no. 11 in D major, K. 73q/84", "K", 73u, 0u );
    check( "Sonata in A major, K 83, L S31", "K", 83u, 0u );
    check( "Étude in E-flat minor, op. 10 no. 6", "Op", 10u, 6u );
    check( "Sonata for Piano no. 32 in C minor, op. 111", "Op", 111u, 0u );
    check( "Variations, WoO 80", "WoO", 80u, 0u );
    check( "Symphony in D, D. 944", "D", 944u, 0u );
    check( "Sonata in B, B. 4", "B", 4u, 0u );
    check( "String Quartet in F major, Hess 34", "Hess", 34u, 0u );
    Number f;
    f.prefix = "Hob"; f.major = 16; f.minor = 8;
    ASSERT_EQ( std::string( "Hob. XVI:8" ), medialibrary::utils::catalogue::format( f ) );
    f.prefix = "Hob"; f.major = 18; f.minor = 0;
    ASSERT_EQ( std::string( "Hob. XVIII" ), medialibrary::utils::catalogue::format( f ) );
    f.prefix = "Op"; f.major = 10; f.minor = 6;
    ASSERT_EQ( std::string( "Op. 10 no. 6" ), medialibrary::utils::catalogue::format( f ) );
    f.prefix = "K"; f.major = 551; f.minor = 0;
    ASSERT_EQ( std::string( "K. 551" ), medialibrary::utils::catalogue::format( f ) );
    f.prefix = "BWV"; f.major = 828;
    ASSERT_EQ( std::string( "BWV 828" ), medialibrary::utils::catalogue::format( f ) );
    ASSERT_EQ( std::string(), medialibrary::utils::catalogue::format( Number{} ) );
    /* Through the entity */
    {
        auto c = Work::create( T->ml.get(), T->composer->id(), "Sonata, op. 10 no. 2" );
        ASSERT_EQ( std::string( "Op. 10 no. 2" ), c->catalogueNumber() );
        ASSERT_EQ( std::string(), T->w->catalogueNumber() );
    }
    /* Key letters and movement numbers are not catalogue numbers */
    ASSERT_FALSE( parse( "Sonata in D major", n ) );
    ASSERT_FALSE( parse( "Piano Sonata in B flat, 3 pieces", n ) );
    ASSERT_FALSE( parse( "Symphony no. 9", n ) );
    ASSERT_FALSE( parse( "", n ) );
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
    ADD_TEST( Catalogue );
    ADD_TEST( SortByCatalogue );
    ADD_TEST( SortByCategory );
    ADD_TEST( Classify );

    END_TESTS
}