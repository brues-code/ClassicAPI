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

// Each account-data file keeps a `.old` copy of its last version, as the
// 3.80.2 client does.
//
// 1.12.1 keeps eight sections of player files under WTF\Account:
// config-cache.wtf, bindings-cache.wtf, macros-cache.txt, layout-cache.txt and
// chat-cache.txt, account-wide or per character. WriteAccountData (0x5AFED0)
// opens a section's file for writing (CREATE_ALWAYS truncates it) before it
// calls the section's writer, and the SMSG_UPDATE_ACCOUNT_DATA handler
// (0x5AFC60) overwrites it with the server's copy. A crash between the
// truncation and the end of the write leaves the file empty. The server copy
// that 1.12 syncs exists only on a server that keeps one; tortoise-wow drops
// the uploads and reports an all-zero digest at login.
//
// 3.80.2 (WowSvcsClient AccountData.cpp) copies a section's file to
// `<name>.old` right before every overwrite: on a local save of changed data
// (FUN_1412951f0, and the key bindings save FUN_1412498c0) and when it applies
// the server's copy (FUN_141294730). The copy is FUN_141293400 ->
// FUN_1429b6670 -> CopyFileW(file, old, bFailIfExists = FALSE), so `.old`
// always holds the version before the last write. Nothing reads `.old` back;
// it is for recovery by hand.
//
// Here the two engine calls that open a section's file for writing go through
// OpenForWrite, which copies the file to `.old` first. Both files are opened
// with the engine's own opener, so they are in the engine's account, realm and
// character folders. One difference from 3.80.2: an empty file is not copied.
// 3.80.2 writes its file in one call from a buffer it built first, so a crash
// never leaves the file empty. 1.12 truncates first, and copying that empty
// file at the next save would replace the last good copy.
//
// Applied from the glue pass, which runs at launch before any world session,
// so it is in place before the first section write or download.

#include "Common.h"
#include "Game.h"
#include "Offsets.h"
#include "os/File.h"

#include <string>

namespace AccountData::Backup {

namespace {

using Open_t = void *(__fastcall *)(char scope, const char *name, int write);

void *Open(char scope, const char *name, int write) {
    return reinterpret_cast<Open_t>(Offsets::FUN_ACCOUNT_DATA_OPEN)(scope, name, write);
}

// Copies the section file `name` to the same name with its extension replaced
// by `.old`, as 3.80.2 names them (macros-cache.txt -> macros-cache.old).
void CopyToOld(char scope, const char *name) {
    if (name == nullptr)
        return;
    std::string data;
    void *current = Open(scope, name, 0);
    const bool read = Os::File::ReadOpen(current, data);
    Os::File::Close(current);
    if (!read || data.empty())
        return;

    std::string old(name);
    const size_t dot = old.rfind('.');
    if (dot != std::string::npos)
        old.resize(dot);
    old += ".old";
    void *backup = Open(scope, old.c_str(), 1);
    Os::File::WriteOpen(backup, data);
    Os::File::Close(backup);
}

void *__fastcall OpenForWrite(char scope, const char *name, int write) {
    CopyToOld(scope, name);
    return Open(scope, name, write);
}

void Register() {
    Common::RedirectCall(Offsets::CALL_ACCOUNT_DATA_WRITE_OPEN_CACHE,
                         Offsets::FUN_ACCOUNT_DATA_OPEN,
                         reinterpret_cast<const void *>(&OpenForWrite));
    Common::RedirectCall(Offsets::CALL_ACCOUNT_DATA_DOWNLOAD_OPEN_CACHE,
                         Offsets::FUN_ACCOUNT_DATA_OPEN,
                         reinterpret_cast<const void *>(&OpenForWrite));
}

const Game::GlueModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace AccountData::Backup
