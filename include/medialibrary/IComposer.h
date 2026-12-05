#pragma once

#include <cstdint>
#include <string>

#include "Types.h"
#include "IQuery.h"

namespace medialibrary
{

class IComposer
{
public:
    virtual ~IComposer() = default;
    virtual int64_t id() const = 0;
    virtual const std::string& name() const = 0;
    /**
     * @brief displayName The name with the surname first ("Beethoven, Ludwig
     *        van"), matching the alphabetical order of composers().
     */
    virtual std::string displayName() const = 0;
    /// Number of tracks by this composer, present or not
    virtual uint32_t nbTracks() const = 0;
    /// Number of tracks by this composer that are currently present
    virtual uint32_t nbPresentTracks() const = 0;
    /**
     * @brief works Return this composer's works with at least one present track
     * @param params Some query parameters
     *
     * Works are sorted by title, with numbers in natural order ("No. 2"
     * before "No. 10"). Only SortingCriteria::Alpha and QueryParameters::desc
     * are supported.
     */
    virtual Query<IWork> works( const QueryParameters* params = nullptr ) const = 0;
    /**
     * @brief tracksWithoutWork Return this composer's present tracks that
     *        aren't linked to any work (no Work tag, and no "Work: Movement" title)
     * @param params Some query parameters
     *
     * Tracks are grouped by album, then sorted by disc and track number.
     * SortingCriteria::Alpha sorts by title instead.
     */
    virtual Query<IMedia> tracksWithoutWork( const QueryParameters* params = nullptr ) const = 0;
    /**
     * @brief tracks Return all of this composer's present tracks
     * @param params Some query parameters
     *
     * Work by work (sorted by title, natural order), each work's recordings
     * and movements in order; tracks that have no work come last.
     * SortingCriteria::Alpha sorts by track title instead.
     */
    virtual Query<IMedia> tracks( const QueryParameters* params = nullptr ) const = 0;
};

}
