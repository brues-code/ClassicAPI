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

// The count text of an action button and of a spell: the trailing
// `[, maxDisplayCount, replacementString]` arguments of
// C_ActionBar.GetActionDisplayCount and C_Spell.GetSpellDisplayCount, and
// the string both return.
namespace Spell::DisplayCount {

struct Limit {
    int maxCount = 9999;
    const char *replacement = "*";
};

// Reads the two optional arguments from stack slot `arg` on. Raises `usage`
// as a bad argument for a wrong one.
Limit ReadLimit(void *L, int arg, const char *usage);

// Pushes `count` as text, or the replacement when it is over the limit.
void Push(void *L, int count, const Limit &limit);

} // namespace Spell::DisplayCount
