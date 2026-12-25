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

#include "unit/FieldWatch.h"

#include "Offsets.h"

namespace Unit::FieldWatch {

namespace {

using Register_t = void(__fastcall *)(int bank, uint32_t fieldOffset, uint32_t size,
                                      const void *callback, void *userArg, int kind);
using Unregister_t = void(__fastcall *)(int bank, uint32_t fieldOffset, const void *callback,
                                        void *userArg);

} // namespace

void Watch(uint32_t fieldOffset, Callback_t callback) {
    const auto unreg = reinterpret_cast<Unregister_t>(Offsets::FUN_TYPE_OBSERVER_UNREGISTER);
    const auto reg = reinterpret_cast<Register_t>(Offsets::FUN_TYPE_OBSERVER_REGISTER);
    const auto *fn = reinterpret_cast<const void *>(callback);
    unreg(Offsets::DESC_OBSERVER_BANK_UNIT, fieldOffset, fn, nullptr);
    reg(Offsets::DESC_OBSERVER_BANK_UNIT, fieldOffset, 4, fn, nullptr, 0);
}

} // namespace Unit::FieldWatch
