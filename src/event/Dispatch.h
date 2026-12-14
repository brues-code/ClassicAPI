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

// Registration changes made while an event is being dispatched wait until that
// dispatch ends, as the 3.80.2 client does (docs/notes/event-dispatch-3802.md).
//
// 1.12's event walks keep the NEXT subscriber node while a handler runs, and
// Frame::UnregisterEvent / UnregisterAllEvents free nodes at once. A handler
// that unregisters the frame after it (another frame, or the next one through a
// nested dispatch) leaves the walk on freed memory: a crash at a garbage frame's
// vtable. Here, for an event being dispatched:
//
//   - a register or unregister is queued per frame (the opposite change for the
//     same frame cancels the queued one) and applied, through the engine, when
//     the outermost dispatch of that event ends;
//   - a frame with a queued unregister is skipped for the rest of the dispatch,
//     and a frame with a queued register is not on the chain yet, so it does not
//     hear it;
//   - RegisterAllEvents adds at once and cancels the frame's queued
//     unregisters, as 3.80.2's separate all-events list behaves.
//
// The engine's two walks are bracketed by call-site redirects; Event::Custom's
// walk calls Begin / End / Skips itself.

namespace Event::Dispatch {

// The engine's `Frame::RegisterEvent` / `Frame::UnregisterEvent`, both
// `__thiscall(frame, eventName)` called as `__fastcall(frame, edx, name)`: the
// caller's MinHook trampoline, which a queued change is applied through.
using Apply = void(__fastcall *)(void *frame, void *edx, const char *eventName);

// Bracket a walk of event `eventId`'s subscriber chain. End ends the innermost
// Begin and, at the outermost dispatch of its event, applies the queue.
void Begin(int eventId);
void End();

// True when the innermost dispatch's event has an unregister queued for `frame`.
bool Skips(const void *frame);

// The register / unregister hooks call these first. True: `eventName` is being
// dispatched and the change was queued (or cancelled a queued one); the caller
// must not run the engine now.
bool DeferRegister(void *frame, const char *eventName, Apply now);
bool DeferUnregister(void *frame, const char *eventName, Apply now);

// UnregisterAllEvents while any event is being dispatched: unregisters `frame`
// now from every event that is not, through `unregisterNow`, and queues an
// unregister on every event that is. True when that was done; false (nothing
// is being dispatched) means the caller runs the engine's own.
bool DeferUnregisterAll(void *frame, Apply unregisterNow);

// The script object is being destroyed: drop its queued changes.
void Forget(const void *frame);

// Counts the changes the queues took (queued or cancelled), so a caller can
// tell whether its register changed anything.
uint32_t Edits();

// The event table's name of `eventName` while that event is being dispatched,
// else null. A register for it was then queued, or cancelled a queued
// unregister (which can leave the frame off the event, as in 3.80.2).
const char *DispatchingName(const char *eventName);

} // namespace Event::Dispatch
