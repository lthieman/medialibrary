/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright (C) 2026 VideoLabs, VideoLAN
 *
 * Authors: Felix Paul Kühne <fkuehne@videolabs.io>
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

#pragma once

#include <cstdint>
#include <string>

namespace medialibrary
{

class ISubscriptionEpisode
{
public:
    virtual ~ISubscriptionEpisode() = default;

    virtual int64_t id() const = 0;

    /**
     * @brief seasonNumber Returns the season this episode belongs to, if available.
     * @return A season number, or 0 when none is available.
     */
    virtual uint32_t seasonNumber() const = 0;

    /**
     * @brief episodeNumber Returns this episode number, if available.
     * @return An episode number, or 0 when none is available.
     */
    virtual uint32_t episodeNumber() const = 0;

    /**
     * @brief author Returns this episode author, if available.
     * @return An author or a reference to an empty string when none is available.
     */
    virtual const std::string& author() const = 0;

    /**
     * @brief showNotes Returns this episode show notes, if available.
     * @return The show notes, or a reference to an empty string when none is
     *         available.
     *
     * Unlike IMedia::description(), which is a plain text summary, the show
     * notes may contain html formatting, which the caller is expected to
     * handle.
     */
    virtual const std::string& showNotes() const = 0;
};

}
