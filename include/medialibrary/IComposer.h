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
};

}
