/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright (C) 2026 Videolabs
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

#import <Foundation/Foundation.h>

#include "utils/Filename.h"

namespace medialibrary
{
namespace utils
{
namespace file
{

std::string displayName( const std::string& mrl )
{
    @autoreleasepool
    {
        NSURL *url = [NSURL URLWithString:@(mrl.c_str())];
        if ( url == nil || url.isFileURL == NO )
            return {};
        NSString *name = [[NSFileManager defaultManager] displayNameAtPath:url.path];
        if ( name.length > 0 )
            return std::string( name.UTF8String );
        return {};
    }
}

}
}
}
