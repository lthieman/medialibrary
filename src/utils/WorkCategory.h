#pragma once

#include <cstdint>
#include <string>

namespace medialibrary
{
namespace utils
{
namespace category
{

/**
 * The kind of a classical work, guessed from its title. The numeric value is
 * the position of the category when works are grouped (Other is last).
 */
enum class Category : uint32_t
{
    Symphony = 0,
    Concerto,
    ChamberMusic,
    Sonata,
    PianoAndSolo,
    Variations,
    Orchestral,
    Vocal,
    SacredAndChoral,
    OperaAndBallet,
    Other,
};

/**
 * Guess the category of a work from its title, using keywords in English,
 * German, French, Italian... Accents and case are ignored.
 * Returns Category::Other when nothing matches.
 */
Category classify( const std::string& title );

/** Human readable (English) name of a category */
const char* name( Category category );

}
}
}
