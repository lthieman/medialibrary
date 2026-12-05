#pragma once

#include <cstdint>
#include <string>

#include "Types.h"
#include "IQuery.h"

namespace medialibrary
{

class IEnsemble
{
public:
    virtual ~IEnsemble() = default;
    virtual int64_t id() const = 0;
    virtual const std::string& name() const = 0;
    /// Number of tracks with this ensemble, present or not
    virtual uint32_t nbTracks() const = 0;
    /// Number of tracks with this ensemble that are currently present
    virtual uint32_t nbPresentTracks() const = 0;
    /**
     * @brief tracks Return the present tracks with this ensemble
     * @param params Some query parameters
     *
     * Tracks are grouped by album (usually one recording each), then sorted
     * by disc and track number. SortingCriteria::Alpha sorts by title instead.
     */
    virtual Query<IMedia> tracks( const QueryParameters* params = nullptr ) const = 0;
};

}
