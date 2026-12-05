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

#include <cstdint>

// A script's three bindings — see ScriptBindings.cpp.

namespace Frame::ScriptBindings {

// LE_SCRIPT_BINDING_TYPE_*, in the order the script runs them.
enum Binding { INTRINSIC_PRECALL = 0, EXTRINSIC = 1, INTRINSIC_POSTCALL = 2, BINDING_COUNT = 3 };

constexpr bool IsBinding(int b) { return b >= 0 && b < BINDING_COUNT; }

// The bindingType argument at `index`, as 3.80.2's GetScript / HookScript
// read it (lua_isnumber, then the integer as a byte): EXTRINSIC when it is
// not a number, otherwise the value given, which may name no binding.
int BindingArg(void *L, int index);

// Whether `frame` has a script named `name`.
bool Has(void *frame, const char *name);

// After an intrinsic definition `def` has loaded onto `frame`, moves the
// handler each of its <Scripts> elements set into that script's intrinsic
// binding: postcall for `intrinsicOrder="postcall"`, precall otherwise.
void CaptureIntrinsic(void *frame, const void *def);

// frame:HookScript(script, hook, binding) for a binding other than the
// extrinsic one: the hook runs after the handler the binding holds. False,
// and nothing installed, when the binding is empty or `binding` names none.
// The script (stack index 2) must exist; the hook is at 3.
bool HookIntrinsic(void *L, void *frame, int binding);

// Whether the function at stack index `idx` is the frame's intrinsic
// precall or postcall handler for `script`.
bool IsIntrinsicHandler(void *L, void *frame, const char *script, int idx);

// The context of the script's extrinsic binding — the handler GetScript
// returns — or 0 when the frame has no such script.
uint32_t ExtrinsicContext(void *frame, const char *name);

// The dispatcher closure body, so Frame::ScriptArgs can look at the
// bindings it runs (upvalues 1..3, in binding order).
int __fastcall Dispatcher(void *L);

} // namespace Frame::ScriptBindings
