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

// SMSG_SEND_MAIL_RESULT: hands a result to the send queue (Send.cpp) and the
// mail that is being emptied (Inbox.cpp), and fires MAIL_SUCCESS.
//
// 1.12 fires MAIL_FAILED for every result, success included, and its mail
// window enables the Send button on it, so that stays. 3.3.5 (0x005717B0)
// fires MAIL_SUCCESS in its place for a result without an error. Its payload
// in 3.80.2 (0x141981E46..) is the item ID of the attachment the result names,
// looked up after the command ran, when a taken item is off the mail already,
// so a success has none.

#include "Result.h"

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "mail/Inbox.h"
#include "mail/Send.h"
#include "net/PacketReader.h"

#include <cstdint>

namespace Mail::Result {

namespace {

constexpr uint32_t kActionSend = 0;

const Game::Doc::Event kMailSuccessDoc{
    "Mail", "Fires when a mail request succeeds: a mail sent, taken from, returned or deleted.", {}};
const Event::Custom::AutoReserve _mailSuccess{"MAIL_SUCCESS", &kMailSuccessDoc};

using ResultHandler_t = int(__fastcall *)(void *param, uint32_t opcode, uint32_t time, Net::CDataStore *packet);
ResultHandler_t g_resultHandler = nullptr;

int __fastcall ResultHandler_h(void *param, uint32_t opcode, uint32_t time, Net::CDataStore *packet) {
    const uint32_t start = packet->m_read;
    const uint32_t mailID = Net::Read<uint32_t>(packet);
    const uint32_t action = Net::Read<uint32_t>(packet);
    const uint32_t error = Net::Read<uint32_t>(packet);
    const bool whole = !Net::Overrun(packet);
    if (whole && action == kActionSend && Send::OnResult(error))
        return 1;
    packet->m_read = start;
    const int handled = g_resultHandler(param, opcode, time, packet);
    if (whole) {
        Inbox::OnResult(mailID, action, error);
        if (error == 0)
            SignalSuccess();
    }
    return handled;
}

const Game::HookAutoRegister _hook{Offsets::FUN_MAIL_RESULT_HANDLER, reinterpret_cast<void *>(&ResultHandler_h),
                                   reinterpret_cast<void **>(&g_resultHandler)};

} // namespace

void SignalSuccess() { Event::Custom::Fire(_mailSuccess.Slot(), ""); }

} // namespace Mail::Result
