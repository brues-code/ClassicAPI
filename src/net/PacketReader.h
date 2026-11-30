// This file is part of ClassicAPI.
//
// ClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// ClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.

#pragma once

#include "Offsets.h"

#include <cstdint>
#include <cstring>

// Reads the engine's `CDataStore` packet buffer through the engine's own
// getters, for the packet-observer subscribers (`Aura::Source`'s SpellGo,
// `Spell::Cast`'s SpellStart, …) that read incoming SMSGs via
// `Net::PacketDispatch` and outgoing CMSGs via `Net::SendObserver`.
//
// `CDataStore` is POLYMORPHIC in the engine (virtual Internal*/Reset/etc.),
// so a vtable pointer sits at offset 0 and the data members start at +0x04.
// The layout is still spelled out: `Overrun` reads the cursor, and callers
// save `m_read` before reading and restore it before handing the packet to
// the original handler.
//
// A short packet is the engine's rule, not ours: the failing getter sets
// `m_read = m_size + 1`, so every later read fails too and one `Overrun` test
// after a run of reads covers them all (see FUN_DATASTORE_GET_U32).

namespace Net {

struct CDataStore {
    void *vtable;       // +0x00
    uint8_t *m_buffer;  // +0x04
    uint32_t m_base;    // +0x08
    uint32_t m_alloc;   // +0x0C
    uint32_t m_size;    // +0x10
    uint32_t m_read;    // +0x14
};

// Whether a read ran past the packet's end (the engine's poisoned cursor).
inline bool Overrun(const CDataStore *p) { return p->m_read > p->m_size; }

// Reads a fixed-width field and advances the cursor. The engine leaves its
// destination unwritten on a short packet, so that reads as zero here.
template <typename T>
T Read(CDataStore *p) {
    static_assert(sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8,
                  "CDataStore has getters for 1, 2, 4 and 8 bytes");
    using Get8_t = CDataStore *(__thiscall *)(CDataStore *, uint8_t *);
    using Get16_t = CDataStore *(__thiscall *)(CDataStore *, uint16_t *);
    using Get32_t = CDataStore *(__thiscall *)(CDataStore *, uint32_t *);
    using Get64_t = CDataStore *(__thiscall *)(CDataStore *, uint64_t *);
    T val{};
    if constexpr (sizeof(T) == 1) {
        uint8_t raw = 0;
        reinterpret_cast<Get8_t>(Offsets::FUN_DATASTORE_GET_U8)(p, &raw);
        std::memcpy(&val, &raw, sizeof(T));
    } else if constexpr (sizeof(T) == 2) {
        uint16_t raw = 0;
        reinterpret_cast<Get16_t>(Offsets::FUN_DATASTORE_GET_U16)(p, &raw);
        std::memcpy(&val, &raw, sizeof(T));
    } else if constexpr (sizeof(T) == 4) {
        uint32_t raw = 0;
        reinterpret_cast<Get32_t>(Offsets::FUN_DATASTORE_GET_U32)(p, &raw);
        std::memcpy(&val, &raw, sizeof(T));
    } else {
        uint64_t raw = 0;
        reinterpret_cast<Get64_t>(Offsets::FUN_DATASTORE_GET_GUID)(p, &raw);
        std::memcpy(&val, &raw, sizeof(T));
    }
    return val;
}

// Returns the next `n` bytes in place and advances the cursor past them
// (`CDataStore::GetDataInSitu`); null on a short packet. The bytes live in
// the packet, so read them before the subscriber returns.
inline const uint8_t *ReadBytes(CDataStore *p, uint32_t n) {
    using GetInSitu_t = CDataStore *(__thiscall *)(CDataStore *, const uint8_t **, uint32_t);
    const uint8_t *at = nullptr;
    reinterpret_cast<GetInSitu_t>(Offsets::FUN_DATASTORE_GET_DATA_IN_SITU)(p, &at, n);
    return at;
}

// Copies a C string of at most `capacity` bytes, NUL included, into `dest`
// and advances the cursor past its NUL (`CDataStore::GetCString`). With no
// NUL inside `capacity` or before the end, `dest` is "" and the packet reads
// as short.
inline void ReadCString(CDataStore *p, char *dest, uint32_t capacity) {
    using GetCString_t = CDataStore *(__thiscall *)(CDataStore *, char *, uint32_t);
    reinterpret_cast<GetCString_t>(Offsets::FUN_DATASTORE_GET_CSTRING)(p, dest, capacity);
}

// Reads a WoW packed GUID (`CDataStore::GetPackGuid`): a mask byte, then one
// byte per set bit. The engine's version can leave stack garbage in the
// result on a short packet, so that reads as zero here.
inline uint64_t ReadPackedGuid(CDataStore *p) {
    using GetPackGuid_t = CDataStore *(__fastcall *)(CDataStore *, uint64_t *);
    uint64_t guid = 0;
    reinterpret_cast<GetPackGuid_t>(Offsets::FUN_DATASTORE_GET_PACK_GUID)(p, &guid);
    return Overrun(p) ? 0 : guid;
}

} // namespace Net
