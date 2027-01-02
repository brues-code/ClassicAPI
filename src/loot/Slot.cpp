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

#include "Game.h"
#include "Offsets.h"

namespace Loot::Slot {

namespace {

// The coin slot plus every row of the window.
constexpr int kMaxLuaSlot = Offsets::LOOT_MAX_SLOTS + 1;

// `C_Loot.LootSlot(slot)` - loots a slot of the open loot window as a click on
// its loot button does. In 1.12 the Lua `LootSlot` is only the accept of the
// LOOT_BIND popup (see `FUN_LOOT_SLOT`), so an addon cannot take the coin or
// start a normal pickup without the mouse. This runs the click's path:
// `FUN_LOOT_SLOT(slot - 1, 0)`, the same call the LootButton makes. The engine
// keeps every rule of a click: the coin, the BoP confirm (LOOT_BIND_CONFIRM),
// master loot (OPEN_MASTER_LOOT_LIST), locked slots and the close when the
// window is empty. Unlike the button it does not test Shift / Ctrl / Alt.
//
// Returns nothing. The engine does nothing with no window, no player or an
// empty slot. Errors only when `slot` is not a number.
int __fastcall Script_LootSlot(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(L, "Usage: C_Loot.LootSlot(slot)");
        return 0;
    }
    const double slot = Game::Lua::ToNumber(L, 1);
    if (!(slot >= 1 && slot <= kMaxLuaSlot))
        return 0;

    using LootSlot_t = void(__fastcall *)(unsigned slot, int confirm);
    reinterpret_cast<LootSlot_t>(Offsets::FUN_LOOT_SLOT)(static_cast<unsigned>(slot) - 1, 0);
    return 0;
}

const Game::Doc::Field kArgs[] = {
    Game::Doc::Req("slot", "luaIndex",
                   "As GetLootSlotInfo counts: the coin, when there is coin, is slot 1."),
};
const Game::Doc::Function kLootSlot{
    "Loots a slot of the open loot window as a click on its loot button does: the coin, or "
    "the item with the bind-on-pickup confirm and master loot.",
    kArgs, {}, nullptr, true};

void Register() {
    Game::Lua::RegisterTableFunction("C_Loot", "LootSlot", &Script_LootSlot, &kLootSlot);
}

} // namespace

static const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace Loot::Slot
