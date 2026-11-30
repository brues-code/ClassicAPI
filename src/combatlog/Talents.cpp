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

// Other group members' talent points per tree, for the COMBATANT_INFO lines.
//
// Era's line has the points the player spent in each tree, from the server.
// A 1.12 server sends nobody another player's talents: SMSG_INSPECT carries
// the GUID only, and passive talent auras get no visible slot (tortoise-wow
// MiscHandler HandleInspectOpcode, SpellAuraHolder::IsNeedVisibleSlot).
//
// Turtle's own inspect talent tab asks the other player's client instead,
// and this asks the same way:
//   - the request is SendAddonMessage("TW_CHAT_MSG_WHISPER<name>",
//     "INSTalentShow", "GUILD"). The server reads that prefix before it looks
//     up a guild and sends the text on to that one player as
//     "TW_CHAT_MSG_WHISPER\t\tINSTalentShow", sender = the asker, or answers
//     the asker "Error:CantFindPlayer:<name>" with the asker as the sender
//     (tortoise-wow WorldSession::HandleTurtleAddonMessages). Addon messages
//     skip the server's flood control (HandleMessagechatOpcode);
//   - the answer comes from the stock Turtle_General addon, `## Secure: 1`,
//     so on every Turtle client: InspectTalentsFrame_HandleMessage sends, for
//     each tree, "INSTalentTabInfo;tree;name;pointsSpent;numTalents"
//     (GetTalentTabInfo), then one INSTalentInfo line per talent, then
//     "INSTalentEND;" (BlizzardInterfaceCode AddOns\Blizzard_InspectUI\
//     InspectTalentsFrame.lua). The three TabInfo lines are all Era's field
//     needs; the per-talent ranks have no place in it.
// Every answer is kept, also one that the inspect frame or another addon
// asked for: it says the same about the same player.
//
// When:
//   - only while the combat log file is written (File::Logging: the lines go
//     only there), on a
//     Turtle-lineage client (Turtle::Detected: elsewhere the request would
//     reach guild chat as a plain addon message);
//   - each group member is asked once, then again after each encounter ends
//     and each time logging turns on: a player can change talents between
//     pulls (Turtle's spec swap, a talent reset), and nobody else is told.
//     COMBATANT_INFO is written at ENCOUNTER_START, so it reads the answer
//     from before the pull;
//   - not while an encounter is on: the answer would only be read at the
//     next pull, after the refresh at the end asks again;
//   - one request at a time, so the ~60 answer lines of one member come in
//     before the next member's start. The next request goes when the END
//     line or the server's CantFindPlayer comes back, or after kAnswerWaitMs
//     with neither: a client whose UI does not answer. A member who did not
//     answer is asked again at the next refresh, and a known answer is kept
//     until a new one replaces it;
//   - offline raid members are not asked (the server would only answer
//     CantFindPlayer), nor members whose name the client does not know yet.
// The answers live in DLL memory, so they survive /reload. A player who
// leaves the group is forgotten, and asked again on rejoining.

#include "combatlog/Talents.h"

#include "Offsets.h"
#include "combatlog/Encounter.h"
#include "combatlog/File.h"
#include "group/Roster.h"
#include "net/PacketDispatch.h"
#include "net/PacketReader.h"
#include "net/PacketWriter.h"
#include "tick/WorldTick.h"
#include "time/Clock.h"
#include "turtle/Detect.h"
#include "unit/Identity.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>

namespace CombatLog::Talents {

namespace {

constexpr char kWhisperPrefix[] = "TW_CHAT_MSG_WHISPER";
constexpr char kRequest[] = "INSTalentShow";
constexpr char kTabInfo[] = "INSTalentTabInfo;";
constexpr char kEnd[] = "INSTalentEND;";
constexpr char kCantFind[] = "Error:CantFindPlayer:";
// How long a request waits for its answer. The server relays the request
// and each answer line at once, so a client that answers does so within a
// second or two; Chronicle's logger, which asks the same way, waits 10 s.
constexpr uint32_t kAnswerWaitMs = 10000;

struct Member {
    int points[kTrees] = {};
    bool known = false; // has answered
    bool asked = false; // asked (or answered) since the last refresh
};

std::unordered_map<uint64_t, Member> g_members;
// TabInfo lines of answers whose END has not come yet, by sender.
std::unordered_map<uint64_t, Member> g_incoming;

uint64_t g_asking = 0; // the member asked, 0 when no request waits
std::string g_askingName;
uint32_t g_askDeadline = 0;

bool g_wasLogging = false;
bool g_wasEncounter = false;

bool StartsWith(const std::string &text, size_t at, const char *prefix) {
    return text.compare(at, std::strlen(prefix), prefix) == 0;
}

bool InGroup(uint64_t guid) {
    return Group::Roster::IsRaidMember(guid) || Group::Roster::IsPartyMember(guid);
}

void Refresh() {
    for (auto &entry : g_members)
        entry.second.asked = false;
}

void Ask(uint64_t guid, Member &member) {
    const char *name = Unit::Identity::NameForGuid(guid);
    if (name == nullptr)
        return;
    const std::string text = std::string(kWhisperPrefix) + "<" + name + ">\t" + kRequest;
    Net::OutPacket packet(Offsets::CMSG_MESSAGECHAT);
    packet.PutU32(Offsets::CHAT_MSG_GUILD);
    packet.PutU32(Offsets::LANG_ADDON);
    packet.PutString(text.c_str());
    packet.Send();
    member.asked = true;
    g_asking = guid;
    g_askingName = name;
    g_askDeadline = Time::Clock::NowMs() + kAnswerWaitMs;
}

// Asks the first group member not asked since the last refresh. Returns
// whether a request went out.
bool AskNext(uint64_t guid) {
    if (guid == 0 || guid == Unit::Identity::PlayerGuid())
        return false;
    Member &member = g_members[guid];
    if (member.asked)
        return false;
    Ask(guid, member);
    return g_asking != 0;
}

void OnTick() {
    if (!Turtle::Detected())
        return;
    const bool logging = File::Logging();
    const bool encounter = Encounter::Active();
    if ((logging && !g_wasLogging) || (g_wasEncounter && !encounter))
        Refresh();
    g_wasLogging = logging;
    g_wasEncounter = encounter;
    if (!logging || encounter)
        return;
    if (g_asking != 0) {
        if (!Time::Clock::Reached(g_askDeadline))
            return;
        g_asking = 0;
    }

    for (auto it = g_members.begin(); it != g_members.end();) {
        if (InGroup(it->first))
            ++it;
        else
            it = g_members.erase(it);
    }

    const int raid = Group::Roster::RaidCount();
    for (int i = 0; i < raid; ++i) {
        const uint8_t *record = Group::Roster::RaidMember(i);
        if (record != nullptr && Group::Roster::RaidMemberOnline(record) &&
            AskNext(Group::Roster::RaidGuid(i)))
            return;
    }
    if (raid != 0)
        return;
    for (int i = 0; i < Offsets::PARTY_MAX_SLOTS; ++i) {
        if (AskNext(Group::Roster::PartyGuid(i)))
            return;
    }
}

const Tick::WorldTick::AutoSubscribe _tick{&OnTick};

// "INSTalentTabInfo;tree;name;pointsSpent;numTalents"
void OnTabInfo(uint64_t sender, const std::string &body) {
    const char *at = body.c_str() + std::strlen(kTabInfo);
    char *end = nullptr;
    const long tree = std::strtol(at, &end, 10);
    if (end == at || *end != ';' || tree < 1 || tree > kTrees)
        return;
    const char *points = std::strchr(end + 1, ';'); // past the tree name
    if (points == nullptr)
        return;
    const long spent = std::strtol(points + 1, &end, 10);
    if (end == points + 1 || spent < 0)
        return;
    Member &answer = g_incoming[sender];
    if (tree == 1)
        answer = Member{};
    answer.points[tree - 1] = static_cast<int>(spent);
}

void OnEnd(uint64_t sender) {
    const auto it = g_incoming.find(sender);
    if (it != g_incoming.end()) {
        Member &member = g_members[sender];
        std::memcpy(member.points, it->second.points, sizeof member.points);
        member.known = true;
        member.asked = true;
        g_incoming.erase(it);
    }
    if (sender == g_asking)
        g_asking = 0;
}

// SMSG_MESSAGECHAT for chat type GUILD: u8 type, u32 language, the sender's
// GUID, u32 length (the terminator counted), the text, u8 tag (benilla-re
// ui/chatevents "The chat message"; tortoise-wow ChatHandler::BuildChatPacket).
void OnChat(Net::CDataStore *packet) {
    if (Net::Read<uint8_t>(packet) != Offsets::CHAT_MSG_GUILD ||
        Net::Read<uint32_t>(packet) != Offsets::LANG_ADDON)
        return;
    const uint64_t sender = Net::Read<uint64_t>(packet);
    const uint32_t length = Net::Read<uint32_t>(packet);
    const auto *raw = reinterpret_cast<const char *>(Net::ReadBytes(packet, length));
    if (raw == nullptr || length == 0 || sender == 0)
        return;
    const std::string text(raw, strnlen(raw, length));
    const size_t prefix = std::strlen(kWhisperPrefix);
    if (text.size() <= prefix || !StartsWith(text, 0, kWhisperPrefix) || text[prefix] != '\t')
        return;
    // The server puts the request's own tab before the relayed text.
    const size_t at = text.find_first_not_of("\t ", prefix);
    if (at == std::string::npos)
        return;
    const std::string body = text.substr(at);

    if (StartsWith(body, 0, kTabInfo)) {
        OnTabInfo(sender, body);
    } else if (StartsWith(body, 0, kEnd)) {
        OnEnd(sender);
    } else if (g_asking != 0 && sender == Unit::Identity::PlayerGuid() &&
               StartsWith(body, 0, kCantFind) &&
               _stricmp(body.c_str() + std::strlen(kCantFind), g_askingName.c_str()) == 0) {
        g_asking = 0;
    }
}

void OnPacket(uint32_t opcode, Net::CDataStore *packet) {
    if (opcode == Offsets::SMSG_MESSAGECHAT && packet != nullptr && Turtle::Detected())
        OnChat(packet);
}

const Net::PacketDispatch::AutoSubscribe _sub{&OnPacket};

} // namespace

bool Points(uint64_t guid, int (&out)[kTrees]) {
    const auto it = g_members.find(guid);
    if (it == g_members.end() || !it->second.known)
        return false;
    std::memcpy(out, it->second.points, sizeof out);
    return true;
}

} // namespace CombatLog::Talents
