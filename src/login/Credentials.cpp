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

// C_Login.Login / CachedLogin / GetCachedCredentials / DeleteCachedCredentials,
// glue state only.
//
// Login is 3.80.2's (0x1413B5C20): the password argument is the edit box, not a
// string. The client copies the box's text in C, clears the box and zeroes
// its text and class buffers to capacity (0x1428BD860), so the password never
// becomes a Lua string. Here the copy goes to CGlueMgr::DefaultServerLogin
// (FUN_GLUE_LOGIN_ATTEMPT), which zeroes it after ClientServices::Logon.
//
// 3.80.2 registers the three cached-credential names on one `xor eax,eax; ret`
// (0x1401D7890): the feature is compiled out, so only the Classic Lua
// (Blizzard_GlueXML/Classic/AccountLogin.lua) gives the contract — a list of
// account names, a login by name, a delete by name.
//
// What is cached is not the password but the engine's own credential:
// Srp6SetCredentials (FUN_SRP6_SET_CREDENTIALS) turns ACCOUNT and PASSWORD
// into SHA1(ACCOUNT ":" PASSWORD) at OFF_SRP6_CREDENTIAL_HASH, and every later
// SRP6 step reads only that hash. A post-hook there:
//   - after a typed login, holds the hash the engine just computed as
//     PENDING. It goes to the vault only once the logon is authenticated —
//     FUN_GLUE_BEGIN_WORLD_CONNECT, which the glue calls on the main thread
//     when it sees the authenticated latch — and only when the account is
//     the remembered one (the accountName CVar, which the stock "Remember
//     account name" check box sets right after the login call; 4.3.4 and the
//     Classic Lua gate everything they remember on that box). A failed logon
//     never reaches that point; the next login drops its PENDING.
//   - after a cached login, which passed kPlaceholder as the password,
//     overwrites the hash with the stored one. The login session keeps the
//     placeholder for every logon challenge it sends, so the stored hash
//     stays ARMED until the next login starts.
//
// The SRP hook can run on a Net worker thread, so g_lock guards both states.

#include "Game.h"
#include "Offsets.h"
#include "cvar/Factory.h"
#include "login/Vault.h"

#include <windows.h>

#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace Login::Credentials {

namespace {

// The password a cached login passes. The edit box takes no control
// characters, so no typed password is this.
constexpr char kPlaceholder[] = "\x01";

struct Armed {
    bool set = false;
    std::string account;
    Vault::Hash hash{};
};
struct Pending {
    bool set = false;
    std::string account;
    Vault::Hash hash{};
};
std::mutex g_lock;
Armed g_armed;     // guarded by g_lock
Pending g_pending; // guarded by g_lock

// Both with g_lock held.
void Disarm() {
    SecureZeroMemory(g_armed.hash.data(), g_armed.hash.size());
    g_armed.account.clear();
    g_armed.set = false;
}

void DropPending() {
    SecureZeroMemory(g_pending.hash.data(), g_pending.hash.size());
    g_pending.account.clear();
    g_pending.set = false;
}

std::string CurrentRealm() {
    using GetRealmList_t = const char *(__fastcall *)(int forceRefresh);
    const char *realm =
        reinterpret_cast<GetRealmList_t>(Offsets::FUN_CVAR_REALM_LIST)(0);
    return realm != nullptr ? realm : "";
}

// The account as the engine sends and hashes it: at most 63 bytes (both
// SStrCopy calls bound it at 0x40), upper-cased with SStrUpper.
std::string EngineAccount(const char *account) {
    std::string out(account != nullptr ? account : "");
    if (out.size() > 63)
        out.resize(63);
    using SStrUpper_t = void(__stdcall *)(char *text);
    reinterpret_cast<SStrUpper_t>(Offsets::FUN_SSTR_UPPER)(out.data());
    return out;
}

void LoginAttempt(const char *account, char *password) {
    using LoginAttempt_t = void(__fastcall *)(const char *account, char *password);
    reinterpret_cast<LoginAttempt_t>(Offsets::FUN_GLUE_LOGIN_ATTEMPT)(account, password);
}

// --- hooks ---------------------------------------------------------------

using Srp6SetCredentials_t = int(__fastcall *)(void *srp, void *edx, const char *account,
                                               const char *password);
Srp6SetCredentials_t g_origSrp6SetCredentials = nullptr;

int __fastcall Srp6SetCredentials_h(void *srp, void *edx, const char *account,
                                    const char *password) {
    const int ret = g_origSrp6SetCredentials(srp, edx, account, password);
    if (ret != 0)
        return ret;
    auto *hash = reinterpret_cast<uint8_t *>(srp) + Offsets::OFF_SRP6_CREDENTIAL_HASH;
    const std::lock_guard<std::mutex> lock(g_lock);
    if (std::strcmp(password, kPlaceholder) == 0) {
        DropPending();
        if (g_armed.set && g_armed.account == account)
            std::memcpy(hash, g_armed.hash.data(), g_armed.hash.size());
        return ret;
    }
    g_pending.set = true;
    g_pending.account = account; // SendLogonChallenge's upper-cased copy
    std::memcpy(g_pending.hash.data(), hash, g_pending.hash.size());
    return ret;
}

const Game::HookAutoRegister _srpHook{Offsets::FUN_SRP6_SET_CREDENTIALS,
                                      reinterpret_cast<void *>(&Srp6SetCredentials_h),
                                      reinterpret_cast<void **>(&g_origSrp6SetCredentials)};

using BeginWorldConnect_t = void(__cdecl *)();
BeginWorldConnect_t g_origBeginWorldConnect = nullptr;

bool IsRemembered(const std::string &account) {
    const CVar::Factory::Handle cvar = CVar::Factory::Find("accountName");
    const char *remembered = cvar != nullptr ? CVar::Factory::GetString(cvar) : nullptr;
    return remembered != nullptr && *remembered != '\0' &&
           EngineAccount(remembered) == account;
}

// The logon is authenticated: save a typed login's hash when the account is
// remembered, then stamp the last-login time of a saved account, cached or
// typed. VAR_GLUE_ACCOUNT_NAME is the account this logon was started with.
void __cdecl BeginWorldConnect_h() {
    g_origBeginWorldConnect();
    const std::string realm = CurrentRealm();
    Pending pending;
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        pending = g_pending;
        DropPending();
    }
    if (pending.set && IsRemembered(pending.account))
        Vault::Save(realm.c_str(), pending.account.c_str(), pending.hash);
    SecureZeroMemory(pending.hash.data(), pending.hash.size());

    const char *account = reinterpret_cast<const char *>(Offsets::VAR_GLUE_ACCOUNT_NAME);
    if (*account != '\0' && Vault::Has(realm.c_str(), account))
        Vault::RecordLogin(realm.c_str(), account);
}

const Game::HookAutoRegister _connectHook{Offsets::FUN_GLUE_BEGIN_WORLD_CONNECT,
                                          reinterpret_cast<void *>(&BeginWorldConnect_h),
                                          reinterpret_cast<void **>(&g_origBeginWorldConnect)};

// --- C_Login ---------------------------------------------------------------

int __fastcall Script_Login(void *L) {
    void *editBox = Game::Lua::IsString(L, 1) ? Game::Lua::ResolveEditBox(L, 2, false)
                                              : nullptr;
    if (editBox == nullptr) {
        Game::Lua::Error(L, "Usage: C_Login.Login(\"accountName\", AccountLoginPasswordEdit)");
        return 0;
    }
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        DropPending();
        Disarm();
    }

    const char *text = Game::Read<const char *>(editBox, Offsets::OFF_EDITBOX_TEXT);
    const uint32_t length = Game::Read<uint32_t>(editBox, Offsets::OFF_EDITBOX_TEXT_LENGTH);
    std::vector<char> password(length + 1, '\0');
    if (text != nullptr)
        std::memcpy(password.data(), text, length);

    using Clear_t = void(__fastcall *)(void *editBox, void *edx);
    reinterpret_cast<Clear_t>(Offsets::FUN_EDITBOX_CLEAR)(editBox, nullptr);
    const uint32_t capacity = Game::Read<uint32_t>(editBox, Offsets::OFF_EDITBOX_TEXT_CAPACITY);
    if (auto *buffer = Game::Read<char *>(editBox, Offsets::OFF_EDITBOX_TEXT))
        SecureZeroMemory(buffer, capacity);
    if (auto *classes = Game::Read<uint32_t *>(editBox, Offsets::OFF_EDITBOX_CHAR_CLASS))
        SecureZeroMemory(classes, capacity * sizeof(uint32_t));

    LoginAttempt(Game::Lua::ToString(L, 1), password.data());
    SecureZeroMemory(password.data(), password.size());
    return 0;
}

int __fastcall Script_CachedLogin(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: C_Login.CachedLogin(\"accountName\")");
        return 0;
    }
    const std::string account = EngineAccount(Game::Lua::ToString(L, 1));
    Vault::Hash hash{};
    const bool cached = Vault::Load(CurrentRealm().c_str(), account.c_str(), hash);
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        DropPending();
        Disarm();
        if (cached) {
            g_armed.set = true;
            g_armed.account = account;
            g_armed.hash = hash;
        }
    }
    SecureZeroMemory(hash.data(), hash.size());
    if (!cached)
        return 0;

    char password[sizeof(kPlaceholder)];
    std::memcpy(password, kPlaceholder, sizeof(kPlaceholder));
    LoginAttempt(account.c_str(), password);
    return 0;
}

int __fastcall Script_GetCachedCredentials(void *L) {
    const std::vector<std::string> accounts = Vault::List(CurrentRealm().c_str());
    Game::Lua::NewTable(L);
    int index = 0;
    for (const std::string &account : accounts) {
        Game::Lua::PushString(L, account.c_str());
        Game::Lua::RawSetI(L, -2, ++index);
    }
    return 1;
}

int __fastcall Script_GetLastLoginTime(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: C_Login.GetLastLoginTime(\"accountName\")");
        return 0;
    }
    const std::string account = EngineAccount(Game::Lua::ToString(L, 1));
    const uint64_t seconds = Vault::LastLogin(CurrentRealm().c_str(), account.c_str());
    if (seconds == 0)
        Game::Lua::PushNil(L);
    else
        Game::Lua::PushNumber(L, static_cast<double>(seconds));
    return 1;
}

int __fastcall Script_DeleteCachedCredentials(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: C_Login.DeleteCachedCredentials(\"accountName\")");
        return 0;
    }
    const std::string account = EngineAccount(Game::Lua::ToString(L, 1));
    Vault::Delete(CurrentRealm().c_str(), account.c_str());
    const std::lock_guard<std::mutex> lock(g_lock);
    if (g_armed.set && g_armed.account == account)
        Disarm();
    return 0;
}

const Game::Doc::Field kLoginArgs[] = {
    Game::Doc::Req("accountName", "string"),
    Game::Doc::Req("passwordEditBox", "SimpleEditBox",
                   "The edit box that holds the password; it is emptied."),
};
const Game::Doc::Function kLogin{
    "Logs in with an account name and the password typed in an edit box.", kLoginArgs, {}};

const Game::Doc::Field kAccountArgs[] = {
    Game::Doc::Req("accountName", "string"),
};
const Game::Doc::Function kCachedLogin{
    "Logs in with the cached credentials of an account on the current realmlist.",
    kAccountArgs, {}};
const Game::Doc::Function kDeleteCachedCredentials{
    "Removes the cached credentials of an account on the current realmlist.", kAccountArgs,
    {}};

const Game::Doc::Field kGetCachedRets[] = {
    Game::Doc::Req("accountNames", "table",
                   "The upper-case names of the accounts with cached credentials on the "
                   "current realmlist, sorted."),
};
const Game::Doc::Field kLastLoginRets[] = {
    Game::Doc::Opt("lastLogin", "time_t", nullptr,
                   "Seconds since 1970-01-01 UTC; nil when no login is recorded."),
};
const Game::Doc::Function kGetLastLoginTime{
    "Returns when an account with cached credentials on the current realmlist last logged "
    "in.",
    kAccountArgs, kLastLoginRets, nullptr, true};

const Game::Doc::Function kGetCachedCredentials{
    "Returns the accounts with cached credentials on the current realmlist.", {},
    kGetCachedRets};

void RegisterGlueFunctions() {
    Vault::PurgeLegacy();
    Game::Lua::RegisterTableFunction("C_Login", "Login", &Script_Login, &kLogin);
    Game::Lua::RegisterTableFunction("C_Login", "CachedLogin", &Script_CachedLogin,
                                     &kCachedLogin);
    Game::Lua::RegisterTableFunction("C_Login", "GetCachedCredentials",
                                     &Script_GetCachedCredentials, &kGetCachedCredentials);
    Game::Lua::RegisterTableFunction("C_Login", "GetLastLoginTime", &Script_GetLastLoginTime,
                                     &kGetLastLoginTime);
    Game::Lua::RegisterTableFunction("C_Login", "DeleteCachedCredentials",
                                     &Script_DeleteCachedCredentials,
                                     &kDeleteCachedCredentials);
}

const Game::GlueModuleAutoRegister _autoreg{&RegisterGlueFunctions};

} // namespace

} // namespace Login::Credentials
