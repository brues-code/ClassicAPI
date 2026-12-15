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

#include "Offsets.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// The cached login credentials, in the Windows Credential Manager (advapi32
// CredWriteW / CredReadW / CredEnumerateW / CredDeleteW: per-user, DPAPI
// encrypted at rest). Each entry is one account on one realmlist:
//
//     target  ClassicAPI/SRP6/<realmList>/<ACCOUNT>
//     blob    SHA1(ACCOUNT ":" PASSWORD), the 20 bytes the engine's
//             Srp6SetCredentials stores at OFF_SRP6_CREDENTIAL_HASH
//
// The password itself is never stored. The hash logs in to that realmlist's
// auth server (it is all SRP6 needs) but it is not the password.
//
// The time of each account's last login is kept apart from the credential, so
// a login never rewrites the secret: a REG_QWORD of Unix seconds named
// `<realmList>/<ACCOUNT>` under HKCU\Software\ClassicAPI\CachedLogins (the
// same per-Windows-user scope as the vault).
//
// `realm` is the realmList CVar (the address, not the display name), and
// `account` is upper-case, as the engine hashes it. Users can inspect and
// remove entries in `control /name Microsoft.CredentialManager` → Generic
// Credentials.
namespace Login::Vault {

using Hash = std::array<uint8_t, Offsets::SRP6_CREDENTIAL_HASH_SIZE>;

// Writes the entry, unless an equal one is stored already. False when an
// argument is empty or Windows refuses the write.
bool Save(const char *realm, const char *account, const Hash &hash);

// Reads the entry into `out`. False when there is none (or it is not 20 bytes).
bool Load(const char *realm, const char *account, Hash &out);

// Whether there is an entry.
bool Has(const char *realm, const char *account);

// Removes the entry and its last-login time. False when there was no entry.
bool Delete(const char *realm, const char *account);

// Stores now as the account's last-login time.
void RecordLogin(const char *realm, const char *account);

// The account's last-login time in Unix seconds, or 0 when none is stored.
uint64_t LastLogin(const char *realm, const char *account);

// The accounts with an entry under `realm`, sorted.
std::vector<std::string> List(const char *realm);

// Removes every entry the earlier store wrote (`ClassicAPI/WoW/*`, which held
// plaintext passwords). Once per process.
void PurgeLegacy();

} // namespace Login::Vault
