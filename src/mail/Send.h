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

// SendMail for a mail with more than one item: one mail for each, in turn.
namespace Mail::Send {

// True from a SendMail of several items until the last one is gone, a mail
// fails, or the draft is reset. The attachments cannot change meanwhile.
bool Busy();

// A send's result, before the engine's handler sees it. True takes it: the
// mail was accepted and the queue goes on.
bool OnResult(uint32_t error);

// Drops the mails that are not sent yet. The draft is being reset.
void Cancel();

} // namespace Mail::Send
