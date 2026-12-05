#pragma once

#include <cstdint>
#include <string>

namespace medialibrary
{
namespace utils
{
namespace catalogue
{

/**
 * A catalogue reference found in a work title, such as "BWV 828",
 * "Hob. XVI:8", "K. 551" or "op. 10 no. 6".
 */
struct Number
{
    /** Normalised catalogue name: "BWV", "Hob", "K", "Op", "WoO", "D", "B", "L", "KK" */
    std::string prefix;
    /** Main number ("op. 10" -> 10, "Hob. XVI:8" -> 16 as the volume) */
    uint32_t major = 0;
    /** Secondary number ("op. 10 no. 6" -> 6, "Hob. XVI:8" -> 8), 0 if absent */
    uint32_t minor = 0;
};

/**
 * Find the first catalogue reference in a work title.
 * Returns false when there is none.
 */
bool parse( const std::string& title, Number& out );

/**
 * Display text of a catalogue number: "BWV 828", "K. 551", "Op. 10 no. 6",
 * "Hob. XVI:8". Empty if the prefix is empty.
 */
std::string format( const Number& n );

}
}
}
