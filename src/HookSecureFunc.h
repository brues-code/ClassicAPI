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
#include <initializer_list>

// The one hook wrapper `hooksecurefunc` and `Frame:HookScript` both install —
// 4.3.4 uses its FrameScript_HookWrapper for both, so a hooked function and a
// hooked script behave the same way.
namespace HookSecureFunc {

// The wrapper closure body. Upvalue 1 = the original, upvalue 2 = the hook.
// Runs the original with the wrapper's args (its errors propagate), then the
// hook with the same args under the engine's script error handler, and
// returns the original's results. Exposed so readers can recognize the
// closure by its C function.
int __fastcall Wrapper(void *L);

// Pops the hook (top) and the original (below it) and pushes the wrapper
// closure over them. The original and the wrapper carry `origWord`, the
// hook `hookWord` (context words, 1.12's taint). The current context is
// `origWord` on return, so the store that follows stamps under the
// original's word; the caller restores its own context after the store.
void PushWrapper(void *L, uint32_t origWord, uint32_t hookWord);

// HookScript's store once GetScript has run: the stack is (self, type,
// hook, old), `old` the script's handler or nil. `hookWord` is the context
// that was current before GetScript (GetScript changes it), `scriptWord`
// the context the script's slot holds. `setScript` is the object's
// SetScript, which stores stack 3 with the current context. Stores the hook,
// or the wrapper over (old, hook) under the script's own context, and
// returns setScript's result.
int SetHookedScript(void *L, uint32_t hookWord, uint32_t scriptWord,
                    int(__fastcall *setScript)(void *L));

// HookScript's argument errors in 3.80.2's words, which FUN_1405ac570
// formats as "<object>:HookScript(): <message>".
void ErrorHookScriptUsage(void *L, const char *objectName);
void ErrorHookScriptMissing(void *L, const char *objectName, const char *script);

// ---- functions hooksecurefunc refuses -------------------------------------
//
// 3.80.2 keeps a registry table keyed by FUNCTION, not by name: whatever
// `_G` holds right after the Lua libraries and the FrameScript core
// functions are installed (FUN_1405b67d0 walks it, recursing into tables),
// plus every C registration flagged forbidden and every function passed to
// setsecurehookforbidden. hooksecurefunc reads the original, then refuses it
// when it is in the set, whichever table it came from.

// The state-creation walk. Called right after FrameScript_Initialize has
// installed 1.12's libraries and compat chunk, for the world and the glue
// state alike.
void ForbidStateLibraries();

// Marks each `table[name]` (`_G[name]` for a null `table`) in the current
// state that is a function. For the functions ClassicAPI installs that
// 3.80.2 installs before its walk or registers with the forbidden flag; call
// it right after the registration, in every state that registers them.
void Forbid(const char *table, std::initializer_list<const char *> names);

} // namespace HookSecureFunc
