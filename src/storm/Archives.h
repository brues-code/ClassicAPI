// This file is part of ClassicAPI.
//
// ClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// ClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with
// ClassicAPI. If not, see <https://www.gnu.org/licenses/>.

#pragma once

// The names in the client's archives, read from each archive's `(listfile)`.
//
// This walks Storm's own archive list, the one every file read searches. The
// client's walk (Offsets::FUN_MPQ_ENUM_FILES) loops the mount's array
// instead, which lacks every archive that has no `(attributes)` file, and
// covers only one of the ten base archives per call. See
// VAR_STORM_ARCHIVE_FIRST in Offsets.h.

#include "Game.h"
#include "Offsets.h"
#include "baselib/Ascii.h"
#include "storm/List.h"

#include <cstdint>

namespace Storm::Archives {

// Gets one full path (`Interface\FrameXML\Foo.lua`). Return 0 to skip the
// rest of its archive. This is the callback shape of the client's walk.
using NameFn = int(__fastcall *)(const char *path, void *userParam);

namespace detail {

struct Filter {
    const char *prefix;
    NameFn fn;
    void *userParam;
};

inline int __fastcall OnName(const char *path, void *param) {
    const Filter &filter = *static_cast<const Filter *>(param);
    return Ascii::StartsWithCI(path, filter.prefix) ? filter.fn(path, filter.userParam) : 1;
}

} // namespace detail

// Calls `fn` for every indexed path that starts with `prefix`, in any case,
// highest-priority archive first. A path comes once per archive that has it.
// The mount fills the list at startup, so it does not change under the walk.
inline void EnumNames(const char *prefix, NameFn fn, void *userParam) {
    struct Handle {
        int kind; // 0 = MPQ, 1 = zip
        uintptr_t record;
    };
    using EnumListfile_t = int(__stdcall *)(const Handle *, NameFn, void *);
    const auto enumListfile =
        reinterpret_cast<EnumListfile_t>(Offsets::FUN_ARCHIVE_ENUM_LISTFILE);

    detail::Filter filter{prefix, fn, userParam};
    uintptr_t record = Game::Read<uintptr_t>(Offsets::VAR_STORM_ARCHIVE_FIRST);
    while (IsNode(record)) {
        const Handle archive{0, record};
        enumListfile(&archive, &detail::OnName, &filter);
        record = Game::Read<uintptr_t>(record + Offsets::OFF_STORM_ARCHIVE_NEXT);
    }
}

} // namespace Storm::Archives
