/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright (C) 2018-2019 Hugo Beauzée-Luyssen, Videolabs, VideoLAN
 *
 * Authors: Hugo Beauzée-Luyssen <hugo@beauzee.fr>
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston MA 02110-1301, USA.
 *****************************************************************************/

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "Strings.h"

#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <vector>
#include <utf8proc.h>

namespace medialibrary
{
namespace utils
{
namespace str
{

std::string trim( std::string value )
{
    value.erase( begin( value ), std::find_if( begin( value ), end( value ), []( char c ) {
            return isspace( c ) == false;
        }));
    value.erase( std::find_if( value.rbegin(), value.rend(), []( char c ) {
            return isspace( c ) == false;
        }).base(), value.end() );
    return value;
}

static bool isDateGroup( std::string inner )
{
    // Treat an en dash (UTF-8 E2 80 93) as a regular dash
    const std::string enDash = "\xE2\x80\x93";
    for ( auto pos = inner.find( enDash ); pos != std::string::npos;
          pos = inner.find( enDash, pos ) )
        inner.replace( pos, enDash.size(), "-" );

    bool hasDigit = false;
    for ( auto c : inner )
    {
        if ( isdigit( static_cast<unsigned char>( c ) ) )
            hasDigit = true;
        else if ( c == ' ' || c == '-' || c == '?' || c == '.' || c == ',' )
            continue;
        else if ( c == 'b' || c == 'd' || c == 'c' || c == 'a' ||
                  c == 'f' || c == 'l' )
            continue; /* b. d. c. ca. fl. */
        else
            return false;
    }
    return hasDigit;
}

std::string normalizeName( std::string value )
{
    value = trim( std::move( value ) );
    /* "Name (1841-1904). Lyrics: X": drop the date range and whatever follows */
    for ( auto open = value.find( '(' ); open != std::string::npos;
          open = value.find( '(', open + 1 ) )
    {
        auto close = value.find( ')', open );
        if ( close == std::string::npos )
            break;
        if ( open > 0 && isDateGroup( value.substr( open + 1, close - open - 1 ) ) )
        {
            value = trim( value.substr( 0, open ) );
            break;
        }
    }
    for ( ;; )
    {
        if ( value.empty() || value.back() != ')' )
            break;
        auto open = value.rfind( '(' );
        if ( open == std::string::npos || open == 0 )
            break;
        if ( isDateGroup( value.substr( open + 1, value.size() - open - 2 ) ) == false )
            break;
        value = trim( value.substr( 0, open ) );
    }
    std::string out;
    bool prevSpace = false;
    for ( auto c : value )
    {
        if ( isspace( static_cast<unsigned char>( c ) ) )
        {
            if ( prevSpace == false )
                out.push_back( ' ' );
            prevSpace = true;
        }
        else
        {
            out.push_back( c );
            prevSpace = false;
        }
    }
    return out;
}

std::string foldName( const std::string& value )
{
    utf8proc_uint8_t* out = nullptr;
    auto len = utf8proc_map(
        reinterpret_cast<const utf8proc_uint8_t*>( value.data() ),
        static_cast<utf8proc_ssize_t>( value.size() ), &out,
        static_cast<utf8proc_option_t>( UTF8PROC_DECOMPOSE | UTF8PROC_COMPAT |
                                        UTF8PROC_CASEFOLD | UTF8PROC_STRIPMARK |
                                        UTF8PROC_IGNORE ) );
    if ( len < 0 )
        return value;
    std::string res( reinterpret_cast<char*>( out ), static_cast<size_t>( len ) );
    free( out );
    return res;
}

namespace
{

/* Splits a person's name in surname and given names (suffixes such as "Jr."
 * or "III" stay with the given names). "Surname, Given" is understood. */
void splitPersonName( const std::string& name, std::string& surname, std::string& given )
{
    auto join = []( const std::vector<std::string>& words ) {
        std::string res;
        for ( const auto& w : words )
            res += ( res.empty() ? "" : " " ) + w;
        return res;
    };
    auto split = []( const std::string& s ) {
        std::vector<std::string> words;
        std::istringstream ss( s );
        for ( std::string w; ss >> w; )
            words.push_back( std::move( w ) );
        return words;
    };

    auto comma = name.find( ',' );
    if ( comma != std::string::npos )
    {
        surname = join( split( name.substr( 0, comma ) ) );
        given = join( split( name.substr( comma + 1 ) ) );
        return;
    }
    auto words = split( name );
    std::vector<std::string> suffixes;
    static const char* const known[] = { "jr", "jr.", "sr", "sr.", "ii", "iii", "iv" };
    while ( words.size() > 1 )
    {
        bool isSuffix = false;
        std::string lowered = foldName( words.back() );
        for ( auto k : known )
            if ( lowered == k )
                isSuffix = true;
        if ( isSuffix == false )
            break;
        suffixes.insert( suffixes.begin(), words.back() );
        words.pop_back();
    }
    if ( words.empty() == true )
    {
        surname.clear();
        given.clear();
        return;
    }
    surname = words.back();
    words.pop_back();
    for ( auto& s : suffixes )
        words.push_back( s );
    given = join( words );
}

}

std::string sortName( const std::string& value )
{
    std::string surname, given;
    splitPersonName( normalizeName( value ), surname, given );
    return foldName( given.empty() ? surname : surname + " " + given );
}

std::string surnameFirst( const std::string& value )
{
    std::string surname, given;
    splitPersonName( normalizeName( value ), surname, given );
    return given.empty() ? surname : surname + ", " + given;
}

uint32_t leadingRoman( const std::string& value )
{
    auto digit = []( char c ) -> uint32_t {
        switch ( c )
        {
            case 'I': return 1;
            case 'V': return 5;
            case 'X': return 10;
            case 'L': return 50;
            default: return 0;
        }
    };
    size_t i = 0;
    while ( i < value.size() && isspace( static_cast<unsigned char>( value[i] ) ) )
        ++i;
    uint32_t total = 0;
    uint32_t prev = 0;
    size_t start = i;
    while ( i < value.size() && digit( value[i] ) != 0 )
    {
        auto v = digit( value[i] );
        total += v;
        if ( prev != 0 && prev < v )
            total -= 2 * prev;
        prev = v;
        ++i;
    }
    if ( i == start || i - start > 8 || i >= value.size() ||
         ( value[i] != '.' && value[i] != ')' ) )
        return 0;
    return total;
}

std::string likePattern( const std::string& value )
{
    std::string res{ "%" };
    for ( auto c : foldName( value ) )
    {
        if ( c == '%' || c == '_' || c == '\\' )
            res += '\\';
        res += c;
    }
    res += '%';
    return res;
}

namespace utf8
{

size_t nbChars( const std::string& value )
{
    uint32_t nbChars = 0u;
    for ( auto i = 0u; i < value.size(); )
    {
        if ( ( value[i] & 0x80 ) == 0 )
        {
            ++i;
            ++nbChars;
        }
        else
        {
            uint8_t c = value[i];
            /*
             * Skip over the leading unicode byte, and skip an extra byte
             * for each leading bit set to 1 in the first byte
             */
            ++i;
            c <<= 1;
            while ( ( c & 0x80 ) != 0 )
            {
                if ( i >= value.size() )
                    return 0;
                uint8_t nextByte = value[i];
                if ( ( nextByte & 0x80 ) != 0x80 )
                    return 0;
                ++i;
                c <<= 1;
            }
            ++nbChars;
        }
    }
    return nbChars;
}

size_t nbBytes( const std::string& input, size_t offset, size_t nbChars )
{
    if ( offset >= input.size() )
        return 0;
    size_t i = offset;
    size_t res = 0;

    while ( nbChars > 0 && i < input.size() )
    {
        /* Skip over non-terminal UTF8 bytes */
        uint8_t c = input[i];
        uint8_t currentCharNbBytes = 1;
        if ( ( c & 0x80 ) != 0 )
        {
            c <<= 1;
            ++i;
            while ( ( c & 0x80 ) != 0 )
            {
                if ( i >= input.size() )
                    return 0;
                uint8_t nextByte = input[i];
                if ( ( nextByte & 0x80 ) != 0x80 )
                    return 0;
                ++i;
                currentCharNbBytes++;
                c <<= 1;
            }
        }
        else
            ++i;

        res += currentCharNbBytes;
        --nbChars;
    }
    return res;
}

std::string commonPattern( const std::string& lhs, size_t lhsOffset,
                           const std::string& rhs, size_t rhsOffset,
                           size_t minPatternSize )
{
    auto lhsIdx = lhsOffset;
    auto rhsIdx = rhsOffset;
    auto patternSize = 0u;
    while ( lhsIdx < lhs.size() && rhsIdx < rhs.size() )
    {
        /* For ascii, we can do case-insensitive comparison */
        if ( ( lhs[lhsIdx] & 0x80 ) == 0 &&
             ( rhs[rhsIdx] & 0x80 ) == 0 )
        {
            if ( tolower( lhs[lhsIdx] ) != tolower( rhs[rhsIdx] ) )
                break;
            ++lhsIdx;
            ++rhsIdx;
            ++patternSize;
        }
        else
        {
            /*
             * We *need* to work with unsigned, be it for the bits operations
             * or the comparisons
             * Using std::string::operator[] without cast will return a signed char.
             */
            uint8_t lhsC = lhs[lhsIdx];
            if ( lhsC != static_cast<uint8_t>( rhs[rhsIdx] ) )
                break;
            lhsC <<= 1;
            uint8_t multiByteOffset = 1;
            while ( ( lhsC & 0x80 ) != 0 )
            {
                if ( lhsIdx + multiByteOffset >= lhs.size() ||
                     rhsIdx + multiByteOffset >= rhs.size() )
                {
                    /*
                     * In case something is invalid or we reached the end of an
                     * input string, we don't want to return a potentially
                     * partial codepoint, so we reset the offset and break out
                     */
                    multiByteOffset = 0;
                    break;
                }
                uint8_t nextByte = lhs[lhsIdx + multiByteOffset];
                if ( ( nextByte & 0x80 ) != 0x80 ||
                     nextByte != static_cast<uint8_t>( rhs[rhsIdx + multiByteOffset] ) )
                {
                    multiByteOffset = 0;
                    break;
                }
                lhsC <<= 1;
                ++multiByteOffset;
            }
            /*
             * If the multi byte offset has been reset to 0, it means we either
             * found an invalid codepoint, or a multi byte comparison failed
             * in any of its bytes. In anycase, we don't want to return this
             * partial code point
             */
            if ( multiByteOffset == 0 )
                break;
            lhsIdx += multiByteOffset;
            rhsIdx += multiByteOffset;
            ++patternSize;
        }
    }
    if ( patternSize < minPatternSize )
        return {};
    return lhs.substr( lhsOffset, lhsIdx - lhsOffset );
}

}

}
}
}
