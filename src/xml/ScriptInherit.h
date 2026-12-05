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

// `<Scripts>` handlers with `inherit="prepend"` / `"append"` — see
// ScriptInherit.cpp. Called from the frame loader's observer
// (Xml::ParentKey), around its `function=` / `method=` binding.

namespace Xml::ScriptInherit {

// True when a handler element named `script` under the <Scripts> node
// `scripts` of `node` carries `inherit="prepend"` or `"append"`: that
// script's handler is set by Apply, so the `function=` binding leaves it
// alone. Never for an intrinsic definition, whose loader ignores `inherit`.
bool Chained(const void *node, const void *scripts, const char *script);

// Joins `node`'s chained handlers with the ones its templates set. Run
// after the engine has loaded `node`, before the `function=` binding.
// Inheritance warnings go to `status`.
void Apply(void *object, const void *node, void *status);

// 3.80.2's "Already has a handler named %s": warns, when
// frameScriptFunctionInheritanceWarningMode is on, if the handler at stack
// index `handlerIdx` that `element` gives `object` is already one of the
// script's intrinsic handlers. The handler is set either way.
void WarnIfIntrinsic(void *object, const void *element, int handlerIdx, void *status);

// Records `object`'s current handlers for the enclosing node that chains
// onto them. Run after the `function=` binding.
void Capture(void *object);

} // namespace Xml::ScriptInherit
