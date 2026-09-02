/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright © 2022 Hugo Beauzée-Luyssen, Videolabs, VideoLAN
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

#pragma once

#include "IMediaLibrary.h"

#include <string>

namespace medialibrary
{

class ICacher
{
public:
    virtual ~ICacher() = default;
    /**
     * @brief cache Fetches the provided mrl to a local file
     * @param inputMrl The mrl to fetch
     * @param outputPath The local path to write to
     * @return CacheStatus::Success, ::Timeout, ::Cancelled or ::Failed
     *
     * A transfer aborted by interrupt() must be reported as
     * CacheStatus::Cancelled, otherwise a partial file would be used.
     */
    virtual CacheStatus cache( const std::string& inputMrl,
                               const std::string& outputPath ) = 0;
    virtual void interrupt() = 0;
};

}
