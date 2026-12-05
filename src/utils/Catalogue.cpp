#include "Catalogue.h"

#include <cctype>
#include <cstring>
#include <string>

namespace medialibrary
{
namespace utils
{
namespace catalogue
{

namespace
{

struct Known
{
    const char* word; // lower case
    const char* prefix;
    bool roman;       // major number is a Roman volume ("Hob. XVI:8")
};

const Known knownPrefixes[] = {
    { "bwv", "BWV", false }, { "hob", "Hob", true }, { "kv", "K", false },
    { "k", "K", false }, { "kk", "KK", false }, { "op", "Op", false },
    { "woo", "WoO", false }, { "d", "D", false }, { "b", "B", false },
    { "l", "L", false }, { "hess", "Hess", false },
};

bool isDigit( char c ) { return c >= '0' && c <= '9'; }

bool isSpace( char c ) { return c == ' ' || c == '\t'; }

char lower( char c ) { return static_cast<char>( std::tolower( static_cast<unsigned char>( c ) ) ); }

uint32_t readNumber( const std::string& s, size_t& i )
{
    uint32_t n = 0;
    while ( i < s.size() && isDigit( s[i] ) )
    {
        n = n * 10 + static_cast<uint32_t>( s[i] - '0' );
        ++i;
    }
    return n;
}

/* Upper case Roman numerals only; returns 0 if there are none */
uint32_t readRoman( const std::string& s, size_t& i )
{
    auto value = []( char c ) -> uint32_t {
        switch ( c )
        {
            case 'I': return 1;
            case 'V': return 5;
            case 'X': return 10;
            case 'L': return 50;
            case 'C': return 100;
            default: return 0;
        }
    };
    uint32_t total = 0;
    uint32_t prev = 0;
    size_t start = i;
    while ( i < s.size() && value( s[i] ) != 0 )
    {
        auto v = value( s[i] );
        total += v;
        if ( prev != 0 && prev < v )
            total -= 2 * prev;
        prev = v;
        ++i;
    }
    return i == start ? 0 : total;
}

/* Reads "no. 6" / "nr. 6" / "no 6" at position i, returns 0 if absent */
uint32_t readNo( const std::string& s, size_t i )
{
    while ( i < s.size() && isSpace( s[i] ) )
        ++i;
    if ( i + 1 >= s.size() || lower( s[i] ) != 'n' ||
         ( lower( s[i + 1] ) != 'o' && lower( s[i + 1] ) != 'r' ) )
        return 0;
    i += 2;
    if ( i < s.size() && s[i] == '.' )
        ++i;
    while ( i < s.size() && isSpace( s[i] ) )
        ++i;
    return readNumber( s, i );
}

}

std::string format( const Number& n )
{
    if ( n.prefix.empty() == true )
        return {};
    const auto major = std::to_string( n.major );
    const auto minor = std::to_string( n.minor );
    if ( n.prefix == "Hob" )
    {
        static const struct { uint32_t v; const char* s; } romans[] = {
            { 100, "C" }, { 90, "XC" }, { 50, "L" }, { 40, "XL" }, { 10, "X" },
            { 9, "IX" }, { 5, "V" }, { 4, "IV" }, { 1, "I" } };
        std::string roman;
        auto v = n.major;
        for ( const auto& r : romans )
            while ( v >= r.v )
            {
                roman += r.s;
                v -= r.v;
            }
        return "Hob. " + roman + ( n.minor != 0 ? ":" + minor : std::string{} );
    }
    if ( n.prefix == "Op" )
        return "Op. " + major + ( n.minor != 0 ? " no. " + minor : std::string{} );
    if ( n.prefix == "K" || n.prefix == "D" || n.prefix == "B" || n.prefix == "L" )
        return n.prefix + ". " + major;
    return n.prefix + " " + major;
}

bool parse( const std::string& title, Number& out )
{
    for ( size_t pos = 0; pos < title.size(); )
    {
        if ( std::isalpha( static_cast<unsigned char>( title[pos] ) ) == 0 )
        {
            ++pos;
            continue;
        }
        /* Whole word starting here */
        size_t end = pos;
        std::string word;
        while ( end < title.size() &&
                std::isalpha( static_cast<unsigned char>( title[end] ) ) != 0 )
            word.push_back( lower( title[end++] ) );
        const size_t next = end;

        const Known* known = nullptr;
        for ( const auto& k : knownPrefixes )
            if ( word == k.word )
                known = &k;
        if ( known != nullptr )
        {
            size_t i = end;
            if ( i < title.size() && title[i] == '.' )
                ++i;
            while ( i < title.size() && isSpace( title[i] ) )
                ++i;
            uint32_t major = known->roman ? readRoman( title, i )
                                          : ( isDigit( i < title.size() ? title[i] : 0 ) ? readNumber( title, i ) : 0 );
            if ( major != 0 )
            {
                uint32_t minor = 0;
                if ( known->roman )
                {
                    if ( i < title.size() && title[i] == ':' )
                    {
                        ++i;
                        minor = readNumber( title, i );
                    }
                    else
                        minor = readNo( title, i );
                }
                else
                    minor = readNo( title, i );
                out.prefix = known->prefix;
                out.major = major;
                out.minor = minor;
                return true;
            }
        }
        pos = next;
    }
    return false;
}

}
}
}
