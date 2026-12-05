#include "WorkCategory.h"

#include "Strings.h"

#include <vector>

namespace medialibrary
{
namespace utils
{
namespace category
{

namespace
{

enum class Match
{
    Word,    // the whole word
    Prefix,  // the word starts with the keyword
    Suffix,  // the word ends with the keyword ("klaviertrio")
    Contains // the keyword is somewhere in the word ("violinkonzert")
};

struct Rule
{
    Category category;
    Match match;
    const char* keyword; // folded: lower case, no accents
};

/* The first rule that matches any word of the title wins, so the order is
 * the priority: specific forms first ("Variations on a Theme" is not a
 * theme, "Symphonic Dances" are not symphonies). */
const Rule rules[] = {
    { Category::Variations, Match::Prefix, "variation" },
    { Category::Variations, Match::Prefix, "variazion" },
    { Category::Variations, Match::Prefix, "variata" },

    { Category::SacredAndChoral, Match::Word, "mass" },
    { Category::SacredAndChoral, Match::Word, "messe" },
    { Category::SacredAndChoral, Match::Word, "missa" },
    { Category::SacredAndChoral, Match::Word, "requiem" },
    { Category::SacredAndChoral, Match::Word, "deum" },
    { Category::SacredAndChoral, Match::Word, "magnificat" },
    { Category::SacredAndChoral, Match::Word, "vespers" },
    { Category::SacredAndChoral, Match::Word, "stabat" },
    { Category::SacredAndChoral, Match::Prefix, "oratorio" },
    { Category::SacredAndChoral, Match::Word, "cantata" },
    { Category::SacredAndChoral, Match::Word, "kantate" },
    { Category::SacredAndChoral, Match::Word, "passion" },
    { Category::SacredAndChoral, Match::Prefix, "motet" },
    { Category::SacredAndChoral, Match::Word, "choral" },
    { Category::SacredAndChoral, Match::Word, "chorale" },
    { Category::SacredAndChoral, Match::Prefix, "anthem" },
    { Category::SacredAndChoral, Match::Prefix, "hymn" },
    { Category::SacredAndChoral, Match::Prefix, "psalm" },

    { Category::Concerto, Match::Contains, "concerto" },
    { Category::Concerto, Match::Contains, "concertino" },
    { Category::Concerto, Match::Contains, "concertante" },
    { Category::Concerto, Match::Contains, "konzert" },
    { Category::Concerto, Match::Word, "concerti" },

    { Category::Orchestral, Match::Word, "symphonic" },
    { Category::Orchestral, Match::Prefix, "overture" },
    { Category::Orchestral, Match::Prefix, "ouverture" },
    { Category::Orchestral, Match::Word, "suite" },
    { Category::Orchestral, Match::Word, "suiten" },
    { Category::Orchestral, Match::Prefix, "serenad" },
    { Category::Orchestral, Match::Word, "serenata" },
    { Category::Orchestral, Match::Prefix, "divertiment" },
    { Category::Orchestral, Match::Word, "poem" },

    { Category::Symphony, Match::Prefix, "symphon" },
    { Category::Symphony, Match::Prefix, "sinfon" },
    { Category::Symphony, Match::Prefix, "symfon" },

    { Category::ChamberMusic, Match::Suffix, "quartet" },
    { Category::ChamberMusic, Match::Suffix, "quartett" },
    { Category::ChamberMusic, Match::Suffix, "quintet" },
    { Category::ChamberMusic, Match::Suffix, "quintett" },
    { Category::ChamberMusic, Match::Suffix, "trio" },
    { Category::ChamberMusic, Match::Suffix, "sextet" },
    { Category::ChamberMusic, Match::Suffix, "septet" },
    { Category::ChamberMusic, Match::Suffix, "octet" },
    { Category::ChamberMusic, Match::Suffix, "nonet" },
    { Category::ChamberMusic, Match::Prefix, "quatuor" },
    { Category::ChamberMusic, Match::Word, "duo" },
    { Category::ChamberMusic, Match::Word, "duetto" },

    { Category::Sonata, Match::Prefix, "sonat" },

    { Category::OperaAndBallet, Match::Word, "opera" },
    { Category::OperaAndBallet, Match::Word, "oper" },
    { Category::OperaAndBallet, Match::Word, "singspiel" },
    { Category::OperaAndBallet, Match::Word, "operetta" },
    { Category::OperaAndBallet, Match::Word, "ballet" },

    { Category::Vocal, Match::Word, "lied" },
    { Category::Vocal, Match::Word, "lieder" },
    { Category::Vocal, Match::Word, "song" },
    { Category::Vocal, Match::Word, "songs" },
    { Category::Vocal, Match::Prefix, "melodie" },
    { Category::Vocal, Match::Prefix, "romance" },
    { Category::Vocal, Match::Word, "liederkreis" },
    { Category::Vocal, Match::Word, "winterreise" },
    { Category::Vocal, Match::Word, "schwanengesang" },
    { Category::Vocal, Match::Word, "dichterliebe" },
    { Category::Vocal, Match::Word, "aria" },
    { Category::Vocal, Match::Word, "arietta" },

    { Category::PianoAndSolo, Match::Prefix, "prelud" },
    { Category::PianoAndSolo, Match::Prefix, "praelud" },
    { Category::PianoAndSolo, Match::Prefix, "pralud" },
    { Category::PianoAndSolo, Match::Word, "fugue" },
    { Category::PianoAndSolo, Match::Word, "fuge" },
    { Category::PianoAndSolo, Match::Word, "fughetta" },
    { Category::PianoAndSolo, Match::Prefix, "etude" },
    { Category::PianoAndSolo, Match::Prefix, "nocturn" },
    { Category::PianoAndSolo, Match::Prefix, "mazurk" },
    { Category::PianoAndSolo, Match::Prefix, "impromptu" },
    { Category::PianoAndSolo, Match::Prefix, "scherzo" },
    { Category::PianoAndSolo, Match::Prefix, "toccata" },
    { Category::PianoAndSolo, Match::Prefix, "fantas" },
    { Category::PianoAndSolo, Match::Prefix, "fantais" },
    { Category::PianoAndSolo, Match::Prefix, "partita" },
    { Category::PianoAndSolo, Match::Prefix, "capriccio" },
    { Category::PianoAndSolo, Match::Prefix, "intermezz" },
    { Category::PianoAndSolo, Match::Prefix, "bagatell" },
    { Category::PianoAndSolo, Match::Prefix, "inventi" },
    { Category::PianoAndSolo, Match::Prefix, "rondo" },
    { Category::PianoAndSolo, Match::Prefix, "polonais" },
    { Category::PianoAndSolo, Match::Prefix, "waltz" },
    { Category::PianoAndSolo, Match::Prefix, "walzer" },
    { Category::PianoAndSolo, Match::Prefix, "valse" },
    { Category::PianoAndSolo, Match::Prefix, "ballad" },
    { Category::PianoAndSolo, Match::Prefix, "danc" },
    { Category::PianoAndSolo, Match::Prefix, "tanz" },
    { Category::PianoAndSolo, Match::Prefix, "march" },
    { Category::PianoAndSolo, Match::Prefix, "barcarolle" },
    { Category::PianoAndSolo, Match::Prefix, "berceuse" },
    { Category::PianoAndSolo, Match::Prefix, "bolero" },
    { Category::PianoAndSolo, Match::Prefix, "tarantell" },
    { Category::PianoAndSolo, Match::Prefix, "ecossais" },
    { Category::PianoAndSolo, Match::Prefix, "contredanse" },
    { Category::PianoAndSolo, Match::Prefix, "rhapsod" },
    { Category::PianoAndSolo, Match::Prefix, "adagio" },
    { Category::PianoAndSolo, Match::Prefix, "allegretto" },
    { Category::PianoAndSolo, Match::Prefix, "largo" },
    { Category::PianoAndSolo, Match::Prefix, "gavotte" },
    { Category::PianoAndSolo, Match::Prefix, "miniatur" },
    { Category::PianoAndSolo, Match::Prefix, "potpourri" },
    { Category::PianoAndSolo, Match::Prefix, "amusement" },
    { Category::PianoAndSolo, Match::Prefix, "cantabile" },
    { Category::PianoAndSolo, Match::Prefix, "klavierstuck" },
    { Category::PianoAndSolo, Match::Word, "tempered" },
    { Category::PianoAndSolo, Match::Word, "musicaux" },
};

bool matches( const Rule& rule, const std::string& word )
{
    const std::string kw( rule.keyword );
    switch ( rule.match )
    {
        case Match::Word:
            return word == kw;
        case Match::Prefix:
            return word.compare( 0, kw.size(), kw ) == 0;
        case Match::Suffix:
            return word.size() >= kw.size() &&
                   word.compare( word.size() - kw.size(), kw.size(), kw ) == 0;
        case Match::Contains:
            return word.find( kw ) != std::string::npos;
    }
    return false;
}

}

Category classify( const std::string& title )
{
    /* Words are runs of ASCII letters and digits of the folded title */
    auto folded = str::foldName( title );
    std::vector<std::string> words;
    std::string current;
    for ( auto c : folded )
    {
        if ( ( c >= 'a' && c <= 'z' ) || ( c >= '0' && c <= '9' ) )
            current += c;
        else if ( current.empty() == false )
        {
            words.push_back( std::move( current ) );
            current.clear();
        }
    }
    if ( current.empty() == false )
        words.push_back( std::move( current ) );

    for ( const auto& rule : rules )
        for ( const auto& w : words )
            if ( matches( rule, w ) == true )
                return rule.category;
    return Category::Other;
}

const char* name( Category category )
{
    switch ( category )
    {
        case Category::Symphony: return "Symphonies";
        case Category::Concerto: return "Concertos";
        case Category::ChamberMusic: return "Chamber music";
        case Category::Sonata: return "Sonatas";
        case Category::PianoAndSolo: return "Piano & solo pieces";
        case Category::Variations: return "Variations";
        case Category::Orchestral: return "Orchestral";
        case Category::Vocal: return "Vocal";
        case Category::SacredAndChoral: return "Sacred & choral";
        case Category::OperaAndBallet: return "Opera & ballet";
        case Category::Other: return "Other";
    }
    return "Other";
}

}
}
}
