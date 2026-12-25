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

#include "Set.h"

#include <vector>

namespace EquipmentSet::Data {

// Lazy: opens the WTF file on first call once the session globals are
// populated, parses, and caches. Safe to call from any Lua entry
// point — does nothing useful before the player picks a character.
void EnsureLoaded();

// Direct accessors. Both return null/zero before `EnsureLoaded`
// resolves a valid file path.
const std::vector<Set> &All();
const Set *FindByID(uint32_t setID);
const Set *FindByName(const char *name);
int IndexOf(uint32_t setID); // 0-based; -1 if missing

// Every set that includes the item instance `itemGuid`, in set order.
// Empty when the item belongs to no set, and for the reserved
// `GUID_EMPTY` / `GUID_IGNORED` sentinels — those mark a slot as empty
// or skipped, so they are never a real item and must not match.
//
// Matching is by GUID, so it identifies the one physical item that was
// saved into the set rather than any copy of the same itemID: a second
// Arcanite Reaper in the bag next to the set's own does not report as
// part of the set. Pointers reference `All()`'s storage and stay valid
// until the next mutation.
std::vector<const Set *> SetsContainingItem(uint64_t itemGuid);

// 4.3.4 `ScrubString(src, dest, MAX_NAME_CHARS, …, flags 1)`: drops `|`,
// cuts at the first line break (`\r`, `\n`, or a literal `\n` / `|n`), and
// cuts at the MAX_NAME_CHARS-th character. Writes what survives to `out`
// and returns false when anything was cut or `src` isn't valid UTF-8 —
// the caller's "Invalid string for setName" error.
bool ScrubName(const char *src, std::string *out);

// Mutations — bump-and-save semantics. Each returns the affected
// set's ID (or 0 on failure), persists to disk, and fires
// `EQUIPMENT_SETS_CHANGED`. Callers don't need to manage the file
// directly. Names must already be scrubbed (`ScrubName`).
uint32_t Create(const char *name, const char *icon);
bool SaveExisting(uint32_t setID, const char *icon);
// Renames the set and, unless `icon` is null or empty, gives it the icon. A
// name that another set has changes nothing, the icon included (1.60.1's
// 0x1425C7D10).
bool Modify(uint32_t setID, const char *newName, const char *icon);
bool Delete(uint32_t setID);

// Records that 0-based action slot `slot0` holds `setID` (0 = holds no
// set). Drops the slot from whichever set had it; persists on change.
void SetActionSlot(int slot0, uint32_t setID);

// Per-session "skip this slot on next save" state. Survives until the
// addon clears it or the game session ends; not persisted.
void IgnoreSlot(int slot1Based);
void UnignoreSlot(int slot1Based);
void ClearIgnoredSlots();
bool IsSlotIgnored(int slot1Based);

} // namespace EquipmentSet::Data
