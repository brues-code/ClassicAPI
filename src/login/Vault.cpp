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

#include "login/Vault.h"

#include <windows.h>
#include <wincred.h>

#include <algorithm>
#include <cstring>
#include <ctime>

namespace Login::Vault {

namespace {

constexpr wchar_t kPrefix[] = L"ClassicAPI/SRP6/";
// The earlier store: plaintext passwords under ClassicAPI/WoW/<realm>/<name>.
constexpr wchar_t kLegacyFilter[] = L"ClassicAPI/WoW/*";
constexpr wchar_t kLoginTimesKey[] = L"Software\\ClassicAPI\\CachedLogins";

std::wstring Wide(const char *s) {
    if (s == nullptr || *s == '\0')
        return {};
    const int needed = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (needed <= 1)
        return {};
    std::wstring out(static_cast<size_t>(needed - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, out.data(), needed);
    return out;
}

std::string Narrow(const wchar_t *s) {
    const int needed = WideCharToMultiByte(CP_UTF8, 0, s, -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1)
        return {};
    std::string out(static_cast<size_t>(needed - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s, -1, out.data(), needed, nullptr, nullptr);
    return out;
}

// `ClassicAPI/SRP6/<realm>/` — empty when there is no realm.
std::wstring RealmPrefix(const char *realm) {
    const std::wstring r = Wide(realm);
    if (r.empty())
        return {};
    return kPrefix + r + L'/';
}

// `<realm>/<account>`, the registry value name of the last-login time.
std::wstring LoginTimeName(const char *realm, const char *account) {
    const std::wstring r = Wide(realm);
    const std::wstring a = Wide(account);
    if (r.empty() || a.empty())
        return {};
    return r + L'/' + a;
}

// `ClassicAPI/SRP6/<realm>/<account>` — empty when either part is.
std::wstring Target(const char *realm, const char *account) {
    const std::wstring prefix = RealmPrefix(realm);
    const std::wstring a = Wide(account);
    if (prefix.empty() || a.empty())
        return {};
    return prefix + a;
}

bool ReadBlob(const std::wstring &target, Hash &out) {
    PCREDENTIALW cred = nullptr;
    if (!CredReadW(target.c_str(), CRED_TYPE_GENERIC, 0, &cred))
        return false;
    const bool ok = cred->CredentialBlobSize == out.size();
    if (ok)
        std::memcpy(out.data(), cred->CredentialBlob, out.size());
    // CredFree does not scrub.
    SecureZeroMemory(cred->CredentialBlob, cred->CredentialBlobSize);
    CredFree(cred);
    return ok;
}

} // namespace

bool Save(const char *realm, const char *account, const Hash &hash) {
    const std::wstring target = Target(realm, account);
    if (target.empty())
        return false;

    Hash stored{};
    const bool same = ReadBlob(target, stored) && stored == hash;
    SecureZeroMemory(stored.data(), stored.size());
    if (same)
        return true;

    const std::wstring user = Wide(account);
    CREDENTIALW cred{};
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = const_cast<LPWSTR>(target.c_str());
    cred.UserName = const_cast<LPWSTR>(user.c_str());
    cred.CredentialBlobSize = static_cast<DWORD>(hash.size());
    cred.CredentialBlob = const_cast<LPBYTE>(hash.data());
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    return CredWriteW(&cred, 0) != FALSE;
}

bool Load(const char *realm, const char *account, Hash &out) {
    const std::wstring target = Target(realm, account);
    return !target.empty() && ReadBlob(target, out);
}

bool Has(const char *realm, const char *account) {
    Hash hash{};
    const bool found = Load(realm, account, hash);
    SecureZeroMemory(hash.data(), hash.size());
    return found;
}

bool Delete(const char *realm, const char *account) {
    const std::wstring name = LoginTimeName(realm, account);
    if (!name.empty())
        RegDeleteKeyValueW(HKEY_CURRENT_USER, kLoginTimesKey, name.c_str());
    const std::wstring target = Target(realm, account);
    return !target.empty() && CredDeleteW(target.c_str(), CRED_TYPE_GENERIC, 0) != FALSE;
}

void RecordLogin(const char *realm, const char *account) {
    const std::wstring name = LoginTimeName(realm, account);
    if (name.empty())
        return;
    const uint64_t now = static_cast<uint64_t>(std::time(nullptr));
    RegSetKeyValueW(HKEY_CURRENT_USER, kLoginTimesKey, name.c_str(), REG_QWORD, &now,
                    sizeof(now));
}

uint64_t LastLogin(const char *realm, const char *account) {
    const std::wstring name = LoginTimeName(realm, account);
    uint64_t seconds = 0;
    DWORD size = sizeof(seconds);
    if (name.empty() || RegGetValueW(HKEY_CURRENT_USER, kLoginTimesKey, name.c_str(),
                                     RRF_RT_REG_QWORD, nullptr, &seconds,
                                     &size) != ERROR_SUCCESS)
        return 0;
    return seconds;
}

std::vector<std::string> List(const char *realm) {
    std::vector<std::string> accounts;
    const std::wstring prefix = RealmPrefix(realm);
    if (prefix.empty())
        return accounts;

    const std::wstring filter = prefix + L'*';
    DWORD count = 0;
    PCREDENTIALW *entries = nullptr;
    if (!CredEnumerateW(filter.c_str(), 0, &count, &entries))
        return accounts; // ERROR_NOT_FOUND: none saved
    for (DWORD i = 0; i < count; ++i) {
        const wchar_t *target = entries[i]->TargetName;
        // The filter is a prefix wildcard, so the account is everything after
        // the prefix; a '/' there would be a deeper path this store never writes.
        if (wcsncmp(target, prefix.c_str(), prefix.size()) != 0)
            continue;
        const wchar_t *account = target + prefix.size();
        if (*account == L'\0' || wcschr(account, L'/') != nullptr)
            continue;
        accounts.push_back(Narrow(account));
    }
    CredFree(entries);
    std::sort(accounts.begin(), accounts.end());
    return accounts;
}

void PurgeLegacy() {
    static bool done = false;
    if (done)
        return;
    done = true;

    DWORD count = 0;
    PCREDENTIALW *entries = nullptr;
    if (!CredEnumerateW(kLegacyFilter, 0, &count, &entries))
        return;
    for (DWORD i = 0; i < count; ++i)
        CredDeleteW(entries[i]->TargetName, CRED_TYPE_GENERIC, 0);
    CredFree(entries);
}

} // namespace Login::Vault
