#pragma once

#include <cstdint>
#include <string>

#include "Types.h"
#include "IQuery.h"

namespace medialibrary
{

class IWork
{
public:
    virtual ~IWork() = default;
    virtual int64_t id() const = 0;
    virtual int64_t composerId() const = 0;
    virtual const std::string& title() const = 0;
    /// Catalogue number found in the title ("BWV 828", "K. 551", "Op. 10 no. 6",
    /// "Hob. XVI:8"), or an empty string
    virtual std::string catalogueNumber() const = 0;
    /**
     * @brief category The kind of work guessed from its title (symphony,
     *        concerto, ...). The value is the position of the group when
     *        sorting by SortingCriteria::Category; the last value is "other".
     */
    virtual uint32_t category() const = 0;
    /// Number of tracks of this work, present or not
    virtual uint32_t nbTracks() const = 0;
    /// Number of tracks of this work that are currently present
    virtual uint32_t nbPresentTracks() const = 0;
    /**
     * @brief tracks Return the present tracks of this work
     * @param params Some query parameters
     *
     * Tracks are grouped by album (usually one recording each), then sorted
     * by disc, movement number (tracks without one last) and track number.
     * SortingCriteria::Alpha sorts by title instead; desc is only applied
     * to Alpha.
     */
    virtual Query<IMedia> tracks( const QueryParameters* params = nullptr ) const = 0;
};

}
