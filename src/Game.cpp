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

#include "Game.h"
#include "MinHook.h"
#include "Offsets.h"
#include "api/Documentation.h"
#include "compat/WowTurbo.h"
#include "debug/Log.h"

#include <cstdio>

namespace Game {

void *ResolveUnitToken(const char *token) {
    using ResolveUnitToken_t = void *(__fastcall *)(const char *token);
    if (token == nullptr)
        return nullptr;
    return reinterpret_cast<ResolveUnitToken_t>(Offsets::FUN_RESOLVE_UNIT_TOKEN)(token);
}

float PixelToInternal(float px) {
    const float mul = Read<float>(Offsets::VAR_COORD_DDC_WIDTH_SCALE);
    const float div = Read<float>(Offsets::VAR_COORD_ASPECT_COMPENSATION);
    if (div == 0.0f)
        return 0.0f;
    return px * mul / (div * Read<float>(Offsets::FLOAT_SCRIPT_COORD_SCALE));
}

void ReleaseHandle(void *handle) {
    using Fn = void(__fastcall *)(void *handle);
    if (handle != nullptr)
        reinterpret_cast<Fn>(Offsets::FUN_HANDLE_RELEASE)(handle);
}

double InternalToPixel(float internal) {
    using GetScaledScreenAspect_t = float(__cdecl *)();
    // Declared double so the quotient is read from ST0, as the engine's
    // pushes store it with `fstp qword`, not narrowed to float.
    using DivideByScreenScaleX_t = double(__stdcall *)(float);
    if (Read<float>(Offsets::VAR_COORD_DDC_WIDTH_SCALE) == 0.0f)
        return 0.0;
    // `aspect * 1024` is exact, so the float product rounds once, as the
    // engine's `fstp dword` does.
    const float aspect =
        reinterpret_cast<GetScaledScreenAspect_t>(Offsets::FUN_COORD_GET_SCALED_SCREEN_ASPECT)();
    const float scaled = aspect * Read<float>(Offsets::FLOAT_SCRIPT_COORD_SCALE) * internal;
    return reinterpret_cast<DivideByScreenScaleX_t>(Offsets::FUN_COORD_DIVIDE_BY_SCREEN_SCALE_X)(
        scaled);
}

bool StringToFlag(const char *text) {
    using StringToFlag_t = int(__fastcall *)(const char *text);
    return reinterpret_cast<StringToFlag_t>(Offsets::FUN_XML_ATTR_TO_BOOL)(text) != 0;
}

int StrCmpI(const char *a, const char *b, int n) {
    using SStrCmpI_t = int(__stdcall *)(const char *a, const char *b, int n);
    return reinterpret_cast<SStrCmpI_t>(Offsets::FUN_SSTR_CMP_I)(a, b, n);
}

namespace Lua {
// Each entry binds a typed function pointer in `Game::Lua::` to the
// corresponding raw VA in `Offsets`. The X-macro keeps the column-aligned
// list visually scannable and removes 27 lines of identical cast boilerplate.
#define CLASSICAPI_LUA_BINDINGS(F)              \
    F(IsNumber,    lua_isnumber,    LUA_IS_NUMBER)    \
    F(IsString,    lua_isstring,    LUA_IS_STRING)    \
    F(ToNumber,    lua_tonumber,    LUA_TO_NUMBER)    \
    F(ToBoolean,   lua_toboolean,   LUA_TO_BOOLEAN)   \
    F(ToString,    lua_tostring,    LUA_TO_STRING)    \
    F(StrLen,      lua_strlen,      LUA_STR_LEN)      \
    F(PushNumber,  lua_pushnumber,  LUA_PUSH_NUMBER)  \
    F(PushNil,     lua_pushnil,     LUA_PUSH_NIL)     \
    F(PushBoolean, lua_pushboolean, LUA_PUSH_BOOLEAN) \
    F(PushString,  lua_pushstring,  LUA_PUSH_STRING)  \
    F(PushLString, lua_pushlstring, LUA_PUSH_LSTRING) \
    F(PushValue,   lua_pushvalue,   LUA_PUSH_VALUE)   \
    F(PushCClosure,lua_pushcclosure,LUA_PUSH_CCLOSURE)\
    F(NewTable,    lua_newtable,    LUA_NEW_TABLE)    \
    F(GetTable,    lua_gettable,    LUA_GET_TABLE)    \
    F(RawGet,      lua_rawget,      LUA_RAW_GET)      \
    F(RawGetI,     lua_rawgeti,     LUA_RAWGETI)      \
    F(RawSetI,     lua_rawseti,     LUA_RAW_SET_I)    \
    F(SetTable,    lua_settable,    LUA_SET_TABLE)    \
    F(RawSet,      lua_rawset,      LUA_RAW_SET)      \
    F(GetMetatable,lua_getmetatable,LUA_GET_METATABLE)\
    F(SetMetatable,lua_setmetatable,LUA_SET_METATABLE)\
    F(Insert,      lua_insert,      LUA_INSERT)       \
    F(Remove,      lua_remove,      LUA_REMOVE)       \
    F(Replace,     lua_replace,     LUA_REPLACE)      \
    F(GetTop,      lua_gettop,      LUA_GET_TOP)      \
    F(SetTop,      lua_settop,      LUA_SET_TOP)      \
    F(Call,        lua_call,        LUA_CALL)         \
    F(PCall,       lua_pcall,       LUA_PCALL)        \
    F(Next,        lua_next,        LUA_NEXT)         \
    F(Type,        lua_type,        LUA_TYPE)         \
    F(TypeName,    lua_typename,    LUA_TYPE_NAME)    \
    F(Error,       lua_error,       LUA_ERROR)        \
    F(ToPointer,   lua_topointer,   LUA_TO_POINTER)   \
    F(ToThread,    lua_tothread,    LUA_TO_THREAD)    \
    F(IsCFunction, lua_iscfunction, LUA_IS_C_FUNCTION)\
    F(ToCFunction, lua_tocfunction, LUA_TO_C_FUNCTION)\
    F(GetStack,    lua_getstack,    LUA_GET_STACK)    \
    F(GetInfo,     lua_getinfo,     LUA_GET_INFO)     \
    F(GetFenv,     lua_getfenv,     LUA_GET_FENV)     \
    F(XMove,       lua_xmove,       LUA_X_MOVE)       \
    F(NewThread,   lua_newthread,   LUA_NEW_THREAD)   \
    F(Resume,      lua_resume,      LUA_RESUME)       \
    F(Yield,       lua_yield,       LUA_YIELD)        \
    F(ArgError,    luaL_argerror,   LUAL_ARG_ERROR)   \
    F(CheckType,   luaL_checktype,  LUAL_CHECK_TYPE)  \
    F(Equal,       lua_equal,       LUA_EQUAL)        \
    F(CheckLString,luaL_checklstring,LUAL_CHECK_LSTRING)\
    F(CheckNumber, luaL_checknumber,LUAL_CHECK_NUMBER)\
    F(OptNumber,   luaL_optnumber,  LUAL_OPT_NUMBER)  \
    F(SetN,        luaL_setn,       LUAL_SETN)         \
    F(Ref,         luaL_ref,        LUA_REF_REF)       \
    F(Unref,       luaL_unref,      LUA_REF_UNREF)     \
    F(CheckStack,  lua_checkstack,  LUA_CHECK_STACK)  \
    F(Concat,      lua_concat,      LUA_CONCAT)       \
    F(NewUserdata, lua_newuserdata, LUA_NEW_USERDATA) \
    F(ToUserdata,  lua_touserdata,  LUA_TO_USERDATA)

#define CLASSICAPI_BIND_LUA(Name, Typedef, Offset) \
    const Typedef##_t Name = reinterpret_cast<Typedef##_t>(Offsets::Offset);
CLASSICAPI_LUA_BINDINGS(CLASSICAPI_BIND_LUA)
#undef CLASSICAPI_BIND_LUA
#undef CLASSICAPI_LUA_BINDINGS

void CreateTable(void *L, int narr, int nrec) {
    using luaC_collectgarbage_t = void(__fastcall *)(void *L);
    using luaH_new_t = void *(__fastcall *)(void *L, int narray, int lnhash);

    // luaO_ceillog2, except that 1 node takes lnhash 1: lnhash 0 is the
    // shared dummy node, which holds nothing. Past 24 luaH_new raises its own
    // "table overflow", so the count stops at 25.
    int lnhash = 0;
    if (nrec > 0)
        for (lnhash = 1; lnhash < 25 && (1 << lnhash) < nrec; ++lnhash) {
        }

    // lua_newtable (0x6F3C90) step for step: the GC step first (it can move
    // the stack), then the TValue at top, then luaH_new, then top += 1.
    const uint8_t *g = Game::Read<const uint8_t *>(L, Offsets::OFF_LUA_STATE_G);
    if (Game::Read<uint32_t>(g, Offsets::OFF_LUA_G_NBLOCKS) >=
        Game::Read<uint32_t>(g, Offsets::OFF_LUA_G_GCTHRESHOLD))
        reinterpret_cast<luaC_collectgarbage_t>(Offsets::FUN_LUA_C_COLLECTGARBAGE)(L);

    uint8_t *slot = Game::Read<uint8_t *>(L, Offsets::OFF_LUA_STATE_TOP);
    Game::Ref<int>(slot, Offsets::OFF_LUA_TVALUE_TT) = TYPE_TABLE;
    Game::Ref<uint32_t>(slot, Offsets::OFF_LUA_TVALUE_CONTEXT) =
        Game::Read<uint32_t>(Offsets::VAR_FRAMESCRIPT_EXEC_CONTEXT);
    Game::Ref<void *>(slot, Offsets::OFF_LUA_TVALUE_VALUE) =
        reinterpret_cast<luaH_new_t>(Offsets::FUN_LUAH_NEW)(L, narr > 0 ? narr : 0, lnhash);
    Game::Ref<uint8_t *>(L, Offsets::OFF_LUA_STATE_TOP) =
        Game::Read<uint8_t *>(L, Offsets::OFF_LUA_STATE_TOP) + Offsets::SIZEOF_LUA_TVALUE;
}

namespace {
using FrameScript_RegisterFunction_t = void(__fastcall *)(const char *name, CFunction func);
using RegisterFrameMethods_t = void(__fastcall *)(const FrameMethodEntry *table, int count,
                                                  void *context);
} // namespace

void *State() {
    return Game::Read<void *>(Offsets::VAR_LUA_STATE);
}

void *ResolveObject(void *L, int idx) {
    // The Set* method prologue's own path: the frame table's [0] is the
    // lightuserdata CFrameScriptObject *.
    RawGetI(L, idx, 0);
    void *result = ToUserdata(L, -1);
    SetTop(L, -2);
    return result;
}

int ObjectLuaRef(void *object) {
    using ScriptRegister_t = void(__thiscall *)(void *object, void *nameOrNull);
    if (Game::Read<int>(object, Offsets::OFF_COBJECT_LUA_REFCOUNT) == 0)
        reinterpret_cast<ScriptRegister_t>(
            Offsets::FUN_FRAMESCRIPT_OBJECT_SCRIPT_REGISTER)(object, nullptr);
    return Game::Read<int>(object, Offsets::OFF_COBJECT_LUA_REF);
}

void PushObject(void *L, void *object) {
    RawGetI(L, REGISTRY_INDEX, ObjectLuaRef(object));
}

bool ToFlag(void *L, int index, bool defaultValue) {
    // Returns a full int in EAX on every path (Ghidra's `bool` is wrong).
    using ToFlag_t = int(__fastcall *)(void *L, int index, int defaultValue);
    return reinterpret_cast<ToFlag_t>(Offsets::FUN_LUA_TO_BOOLEAN_LOOSE)(L, index,
                                                                          defaultValue ? 1 : 0) != 0;
}

const char *ObjectName(void *object) {
    using GetName_t = const char *(__thiscall *)(void *);
    const void *vtable = Game::Read<const void *>(object, 0);
    return Game::Read<GetName_t>(vtable, Offsets::VTBL_SCRIPTOBJECT_GET_NAME)(object);
}

const char *FrameObjectType(void *frame) {
    using GetObjectType_t = const char *(__thiscall *)(void *);
    const void *vtable = Game::Read<const void *>(frame, 0);
    return Game::Read<GetObjectType_t>(vtable, Offsets::VTBL_FRAME_GET_OBJECT_TYPE)(frame);
}

void FormatClientMethodError(char (&out)[kClientErrorSize], const char *name, const char *fn,
                             const char *message) {
    if (name != nullptr)
        std::snprintf(out, sizeof out, "%s:%s(): %s", name, fn, message);
    else
        std::snprintf(out, sizeof out, "%s(): %s", fn, message);
}

void RaiseClientMethodError(void *L, const char *name, const char *fn, const char *message) {
    char text[kClientErrorSize];
    FormatClientMethodError(text, name, fn, message);
    Error(L, "%s", text);
}

void FormatClientPendingError(char (&out)[kClientErrorSize], const char *name, const char *fn,
                              const char *message) {
    // Only the first 199 characters of the result survive, so the pending
    // text needs no more room than that.
    char pending[kClientErrorSize];
    const char *taint = Game::Read<const char *>(Offsets::VAR_FRAMESCRIPT_EXEC_CONTEXT);
    if (taint != nullptr)
        std::snprintf(pending, sizeof pending, "%s\nLua Taint: %s", message, taint);
    else
        std::snprintf(pending, sizeof pending, "%s\nNo Lua Taint", message);
    if (fn == nullptr)
        std::snprintf(out, sizeof out, "%s", pending);
    else
        FormatClientMethodError(out, name, fn, pending);
}

void RaiseClientPendingError(void *L, const char *name, const char *fn, const char *message) {
    char text[kClientErrorSize];
    FormatClientPendingError(text, name, fn, message);
    Error(L, "%s", text);
}

const char *ObjectDisplayName(void *object) {
    const char *name = ObjectName(object);
    return name != nullptr ? name
                           : reinterpret_cast<const char *>(Offsets::VAR_STR_UNNAMED);
}

namespace {
using FrameScriptIsA_t = char(__thiscall *)(void *self, int typeId);

const char *EngineString(uintptr_t address) {
    return reinterpret_cast<const char *>(address);
}

// Shared body: the engine's prologue with N accepted type ids.
void *ResolveChecked(void *L, int idx, const uintptr_t *typeIdVars, int count,
                     bool raiseError) {
    if (Type(L, idx) != TYPE_TABLE) {
        if (raiseError)
            Error(L, EngineString(Offsets::STR_FS_THIS_NON_TABLE));
        return nullptr;
    }
    void *obj = ResolveObject(L, idx);
    if (obj == nullptr) {
        if (raiseError)
            Error(L, EngineString(Offsets::STR_FS_THIS_NON_OBJECT));
        return nullptr;
    }
    for (int i = 0; i < count; ++i) {
        if (IsA(obj, typeIdVars[i]))
            return obj;
    }
    if (raiseError)
        Error(L, EngineString(Offsets::STR_FS_WRONG_OBJECT_TYPE));
    return nullptr;
}
} // namespace

int FrameScriptTypeId(uintptr_t typeIdVar) {
    auto &typeId = Game::Ref<int>(typeIdVar);
    if (typeId == 0) {
        auto &counter = Game::Ref<int>(Offsets::VAR_FRAMESCRIPT_TYPE_ID_COUNTER);
        counter += 1;
        typeId = counter;
    }
    return typeId;
}

void GrowStack(void *L, int n) {
    // lua_checkstack 0x006F2F50..0x006F2F75, past the cap test.
    using GrowStack_t = void(__fastcall *)(void *L, int n);
    const int bytes = n * Offsets::SIZEOF_LUA_TVALUE;
    if (Read<intptr_t>(L, Offsets::OFF_LUA_STATE_STACK_LAST) - Read<intptr_t>(L, Offsets::OFF_LUA_STATE_TOP) <= bytes)
        reinterpret_cast<GrowStack_t>(Offsets::FUN_LUAD_GROWSTACK)(L, n);
    const uintptr_t need = Read<uintptr_t>(L, Offsets::OFF_LUA_STATE_TOP) + bytes;
    auto *ci = Read<uint8_t *>(L, Offsets::OFF_LUA_STATE_CI);
    if (Read<uintptr_t>(ci, Offsets::OFF_LUA_CALLINFO_TOP) < need)
        Game::Ref<uintptr_t>(ci, Offsets::OFF_LUA_CALLINFO_TOP) = need;
}

int PushErrorHandler(void *L) {
    const int ref = Read<int>(static_cast<uintptr_t>(Offsets::VAR_FRAMESCRIPT_ERROR_HANDLER_REF));
    if (ref <= 0)
        return 0;
    RawGetI(L, REGISTRY_INDEX, ref);
    return GetTop(L);
}

bool IsA(void *object, uintptr_t typeIdVar) {
    auto **vtable = *reinterpret_cast<void ***>(object);
    auto isA = reinterpret_cast<FrameScriptIsA_t>(
        vtable[Offsets::OFF_VMT_FRAMESCRIPT_ISA / sizeof(void *)]);
    return isA(object, FrameScriptTypeId(typeIdVar)) != 0;
}

void *ResolveTypedObject(void *L, int idx, uintptr_t typeIdVar, bool raiseError) {
    return ResolveChecked(L, idx, &typeIdVar, 1, raiseError);
}

void *ResolveTypedObjectAny(void *L, int idx, const uintptr_t *typeIdVars,
                            int count, bool raiseError) {
    return ResolveChecked(L, idx, typeIdVars, count, raiseError);
}

void *ResolveTooltip(void *L, int idx, bool raiseError) {
    return ResolveTypedObject(L, idx, Offsets::VAR_GAMETOOLTIP_LUA_TYPE_ID, raiseError);
}
void *ResolveFrame(void *L, int idx, bool raiseError) {
    return ResolveTypedObject(L, idx, Offsets::VAR_FRAME_LUA_TYPE_ID, raiseError);
}
void *ResolveRegion(void *L, int idx, bool raiseError) {
    return ResolveTypedObject(L, idx, Offsets::VAR_REGION_LUA_TYPE_ID, raiseError);
}
void *ResolveTexture(void *L, int idx, bool raiseError) {
    return ResolveTypedObject(L, idx, Offsets::VAR_TEXTURE_LUA_TYPE_ID, raiseError);
}
void *ResolveFontString(void *L, int idx, bool raiseError) {
    return ResolveTypedObject(L, idx, Offsets::VAR_FONTSTRING_LUA_TYPE_ID, raiseError);
}
void *ResolveEditBox(void *L, int idx, bool raiseError) {
    return ResolveTypedObject(L, idx, Offsets::VAR_EDITBOX_LUA_TYPE_ID, raiseError);
}
void *ResolveModel(void *L, int idx, bool raiseError) {
    return ResolveTypedObject(L, idx, Offsets::VAR_MODEL_LUA_TYPE_ID, raiseError);
}
void *ResolvePlayerModel(void *L, int idx, bool raiseError) {
    return ResolveTypedObject(L, idx, Offsets::VAR_PLAYERMODEL_LUA_TYPE_ID, raiseError);
}
void *ResolveDressUpModel(void *L, int idx, bool raiseError) {
    return ResolveTypedObject(L, idx, Offsets::VAR_DRESSUPMODEL_LUA_TYPE_ID, raiseError);
}

// Looks up `_G[name]`. If absent, creates a fresh table and binds it.
// Leaves the resulting table on top of the stack.
namespace {
void EnsureGlobalTable(void *L, const char *name) {
    PushString(L, name);
    GetTable(L, GLOBALS_INDEX);
    if (Type(L, -1) == TYPE_TABLE)
        return;
    SetTop(L, -2);                 // pop the non-table.        []
    NewTable(L);                   //                           [tbl]
    PushValue(L, -1);              //                           [tbl, tbl]
    PushString(L, name);           //                           [tbl, tbl, name]
    Insert(L, -2);                 //                           [tbl, name, tbl]
    SetTable(L, GLOBALS_INDEX);    // _G[name] = tbl; pops k+v. [tbl]
}

// Same, one level down: ensures `parent[name]` is a table, with `parent`
// on top of the stack. Leaves `[parent, sub]`. Raw access, so a namespace
// carrying a metatable can't divert the read or the write.
void EnsureSubTable(void *L, const char *name) {
    PushString(L, name);           //                           [parent, name]
    RawGet(L, -2);                 //                           [parent, parent[name]]
    if (Type(L, -1) == TYPE_TABLE)
        return;
    SetTop(L, -2);                 // pop the non-table.        [parent]
    NewTable(L);                   //                           [parent, sub]
    PushString(L, name);           //                           [parent, sub, name]
    PushValue(L, -2);              //                           [parent, sub, name, sub]
    RawSet(L, -4);                 // parent[name] = sub.       [parent, sub]
}

// The escape-hatch namespace. Registering a name is not the same as owning
// it: the engine's registrars write `_G`, FrameXML and every addon load
// after that, and whoever writes last wins with no error and no way for the
// loser to notice. `GetServerTime` is the case on record — a client whose
// GameTime.lua declares its own replaced ours on every login.
//
// So every name the registrars below bind is also bound under
// `_G.ClassicAPI`, which nothing else writes. Two properties earn their
// keep, and both depend on doing this HERE rather than from Lua:
//
//   - It runs at registration, so the mirror captures OUR function. A
//     Lua-side `ClassicAPI.X = X` in the embedded addon would run after
//     FrameXML and faithfully copy the clobbered version.
//   - It mirrors by VALUE, reading the name back instead of making a
//     second closure over the same C function. So `ClassicAPI.X == X`
//     holds until something replaces the global, and the pair doubles as
//     a clobber check for addons and for us.
//
// Not covered: frame methods (`obj:Method()` lives in the per-frame-type
// registry, not `_G`) and `RegisterIntegerEnum` values (a mirrored number
// is a copy, not a reference).
constexpr const char *kMirrorTable = "ClassicAPI";

void MirrorRegistration(const char *tableName, const char *name) {
    void *L = State();
    if (L == nullptr)
        return;
    const int top = GetTop(L);

    // Read back whatever the registration actually bound.
    if (tableName != nullptr) {
        EnsureGlobalTable(L, tableName); // [src]
        PushString(L, name);             // [src, name]
        RawGet(L, -2);                   // [src, value]
    } else {
        PushString(L, name);             // [name]
        GetTable(L, GLOBALS_INDEX);      // [value]
    }
    if (Type(L, -1) != TYPE_FUNCTION) {
        SetTop(L, top); // registration didn't land; nothing to mirror
        return;
    }
    const int valueIdx = GetTop(L); // absolute, so the pushes below can't skew it

    EnsureGlobalTable(L, kMirrorTable);  // [..., mirror]
    if (tableName != nullptr)
        EnsureSubTable(L, tableName);    // [..., mirror, sub]
    PushString(L, name);
    PushValue(L, valueIdx);
    RawSet(L, -3);                       // target[name] = value
    SetTop(L, top);
}
} // namespace

void RegisterGlobalFunction(const char *name, CFunction func, const Doc::Function *doc) {
    auto fn = reinterpret_cast<FrameScript_RegisterFunction_t>(
        Offsets::FUN_FRAMESCRIPT_REGISTER_FUNCTION);
    fn(name, func);
    MirrorRegistration(nullptr, name);
    Api::Documentation::RecordGlobal(name, doc);
}

// Aliased to the same engine entry; the engine reads VAR_LUA_STATE
// internally to decide which state to write to, and the glue hook
// runs while that pointer is set to the glue state. Wrapped as a
// named function (rather than `using RegisterGlueFunction = ...`) so
// callers express intent at the call site.
void RegisterGlueFunction(const char *name, CFunction func, const Doc::Function *doc) {
    auto fn = reinterpret_cast<FrameScript_RegisterFunction_t>(
        Offsets::FUN_FRAMESCRIPT_REGISTER_FUNCTION);
    fn(name, func);
    // `State()` is the glue state here for the same reason the engine
    // registrar writes there, so the mirror lands on the glue `_G`.
    MirrorRegistration(nullptr, name);
    Api::Documentation::RecordGlobal(name, doc);
}

void RegisterFrameMethods(void *context, ArrayRef<FrameMethodEntry> methods,
                          Doc::MethodList docs) {
    auto fn = reinterpret_cast<RegisterFrameMethods_t>(Offsets::FUN_REGISTER_FRAME_METHODS);
    fn(methods.data, methods.count, context);
    Api::Documentation::RecordFrameMethods(context, methods, docs);
}

// Registers `func` at `_G[tableName][methodName]`. If the namespace
// doesn't already exist, creates an empty table for it.
void RegisterTableFunction(const char *tableName, const char *methodName, CFunction func,
                           const Doc::Function *doc) {
    void *L = State();
    if (L == nullptr)
        return;
    EnsureGlobalTable(L, tableName);     // [tbl]
    PushString(L, methodName);           // [tbl, methodName]
    PushCClosure(L, func, 0);            // [tbl, methodName, closure]
    SetTable(L, -3);                     // tbl[m]=c; pops k+v. [tbl]
    SetTop(L, -2);                       // pop tbl. []
    MirrorRegistration(tableName, methodName);
    Api::Documentation::RecordTable(tableName, methodName, doc);
}

// `_G[alias] = _G[tableName][methodName]`, by VALUE. The engine binds its
// short aliases this way (`tinsert = tab.insert` in the compat snippet it
// runs at Lua init), so a module that registers over a library function has
// to re-bind the alias to the same closure — that keeps `tinsert ==
// table.insert` true, as the engine left it, instead of minting a second
// closure. A plain raw write, exactly what the snippet's assignment did. No-op
// if the source is not a function (nothing was registered to alias).
void RegisterGlobalAlias(const char *alias, const char *tableName, const char *methodName,
                         const Doc::Function *doc) {
    void *L = State();
    if (L == nullptr)
        return;
    const int top = GetTop(L);
    EnsureGlobalTable(L, tableName);     // [tbl]
    PushString(L, methodName);           // [tbl, m]
    RawGet(L, -2);                       // [tbl, value]
    if (Type(L, -1) != TYPE_FUNCTION) {
        SetTop(L, top);
        return;
    }
    PushString(L, alias);                // [tbl, value, alias]
    PushValue(L, -2);                    // [tbl, value, alias, value]
    RawSet(L, GLOBALS_INDEX);            // _G[alias] = value.  [tbl, value]
    SetTop(L, top);
    MirrorRegistration(nullptr, alias);
    Api::Documentation::RecordGlobal(alias, doc);
}

// `_G[parent][sub] = { entries }`, creating `_G[parent]` if needed.
static bool SetIntegerTable(const char *parent, const char *sub,
                            const EnumIntegerEntry *entries, int count) {
    void *L = State();
    if (L == nullptr)
        return false;
    EnsureGlobalTable(L, parent); // [parentTbl]
    PushString(L, sub);           // [parentTbl, subName]
    NewTable(L);                  // [parentTbl, subName, subTbl]
    for (int i = 0; i < count; ++i) {
        PushString(L, entries[i].key);
        PushNumber(L, static_cast<double>(entries[i].value));
        SetTable(L, -3); // subTbl[key] = value
    }
    SetTable(L, -3); // parentTbl[sub] = subTbl
    SetTop(L, -2);   // pop parentTbl
    return true;
}

void RegisterIntegerEnum(const char *parent, const char *sub, ArrayRef<EnumIntegerEntry> entries,
                         const char *docSystem) {
    if (SetIntegerTable(parent, sub, entries.data, entries.count))
        Api::Documentation::RecordEnum(parent, sub, entries, docSystem);
}

void RegisterConstants(const char *sub, ArrayRef<EnumIntegerEntry> entries,
                       const char *docSystem) {
    if (SetIntegerTable("Constants", sub, entries.data, entries.count))
        Api::Documentation::RecordConstants(sub, entries, docSystem);
}

double GetFieldNumber(void *L, int index, const char *key, double fallback) {
    PushString(L, key);
    GetTable(L, index);
    const double value = IsNumber(L, -1) ? ToNumber(L, -1) : fallback;
    SetTop(L, -2);
    return value;
}

void SetFieldNumber(void *L, const char *key, double value) {
    PushString(L, key);
    PushNumber(L, value);
    SetTable(L, -3);
}

void SetFieldString(void *L, const char *key, const char *value) {
    PushString(L, key);
    PushString(L, value != nullptr ? value : "");
    SetTable(L, -3);
}

void SetFieldBool(void *L, const char *key, bool value) {
    PushString(L, key);
    PushBoolean(L, static_cast<int>(value));
    SetTable(L, -3);
}

bool PushOutTable(void *L, int idx) {
    if (Type(L, idx) == TYPE_TABLE) {
        PushValue(L, idx);
        return true;
    }
    NewTable(L);
    return false;
}

void ClearArrayFrom(void *L, int idx, int first) {
    if (idx < 0 && idx > REGISTRY_INDEX)
        idx = GetTop(L) + idx + 1; // absolute, so the pushes below can't skew it
    for (int k = first;; ++k) {
        RawGetI(L, idx, k);
        const bool hole = Type(L, -1) == TYPE_NIL;
        SetTop(L, -2);
        if (hole)
            return;
        PushNil(L);
        RawSetI(L, idx, k);
    }
}

void SetFieldNil(void *L, const char *key) {
    PushString(L, key);
    PushNil(L);
    SetTable(L, -3);
}

void SetGlobalNumber(void *L, const char *name, double value) {
    PushString(L, name);
    PushNumber(L, value);
    RawSet(L, GLOBALS_INDEX);
}

bool PushGlobalFunction(void *L, const char *name) {
    PushString(L, name);
    GetTable(L, GLOBALS_INDEX);
    if (Type(L, -1) == TYPE_FUNCTION)
        return true;
    SetTop(L, -2); // pop the non-function
    return false;
}

void CallGlobal(void *L, const char *name) {
    const int top = GetTop(L);
    if (PushGlobalFunction(L, name))
        Call(L, 0, 0);
    SetTop(L, top);
}

bool CallGlobalString(void *L, const char *name, const char *arg) {
    const int top = GetTop(L);
    const bool called = PushGlobalFunction(L, name);
    if (called) {
        PushString(L, arg);
        Call(L, 1, 0);
    }
    SetTop(L, top);
    return called;
}

const char *GlobalText(const char *name) {
    using GetText_t = const char *(__fastcall *)(const char *name, int count, int gender);
    return reinterpret_cast<GetText_t>(static_cast<uintptr_t>(Offsets::FUN_FRAMESCRIPT_GET_TEXT))(
        name, -1, 0);
}

const char *GlobalTextOr(const char *name, const char *fallback) {
    const char *text = GlobalText(name);
    return *text != '\0' ? text : fallback;
}
} // namespace Lua

namespace Console {
namespace {
using RegisterCommand_t = int(__fastcall *)(const char *name, void *handler,
                                            int category, const char *description);
using UnregisterCommand_t = void(__fastcall *)(const char *name);
using Write_t = void(__fastcall *)(const char *line, int color);
} // namespace

void RegisterCommand(const char *name, CommandHandler handler, int category,
                     const char *description) {
    auto fn = reinterpret_cast<RegisterCommand_t>(Offsets::FUN_CONSOLE_COMMAND_REGISTER);
    fn(name, reinterpret_cast<void *>(handler), category, description);
}

void UnregisterCommand(const char *name) {
    reinterpret_cast<UnregisterCommand_t>(Offsets::FUN_CONSOLE_COMMAND_UNREGISTER)(name);
}

void Write(const char *line, Color color) {
    auto fn = reinterpret_cast<Write_t>(Offsets::FUN_CONSOLE_WRITE);
    fn(line, color);
}

void(__cdecl *const Printf)(const char *format, ...) =
    reinterpret_cast<void(__cdecl *)(const char *, ...)>(Offsets::FUN_CONSOLE_PRINTF);
} // namespace Console

namespace {
HookAutoRegister *g_hookHead = nullptr;
} // namespace

void RunModuleRegistrations() {
    Api::Documentation::BeginPass(Api::Documentation::ENV_GAME);
    for (auto *node = ModuleAutoRegister::head; node != nullptr; node = node->next)
        node->fn();
    Api::Documentation::EndPass();
}

void RunGlueModuleRegistrations() {
    Api::Documentation::BeginPass(Api::Documentation::ENV_GLUE);
    for (auto *node = GlueModuleAutoRegister::head; node != nullptr; node = node->next)
        node->fn();
    Api::Documentation::EndPass();
}

void RunReloadCleanups() {
    for (auto *node = ReloadAutoRegister::head; node != nullptr; node = node->next)
        node->fn();
}

void RunGlueBootCleanups() {
    for (auto *node = GlueBootAutoRegister::head; node != nullptr; node = node->next)
        node->fn();
}

HookAutoRegister::HookAutoRegister(uintptr_t target, void *hook, void **original,
                                   const char *file, int line)
    : target(target), hook(hook), original(original), file(file), line(line),
      next(g_hookHead) {
    g_hookHead = this;
}

namespace {

// `path` from its `src` directory on (`text/InlineTexture.cpp`), or `path`
// itself when it has none.
const char *SourceRelativePath(const char *path) {
    const char *rel = path;
    for (const char *p = path; *p != '\0'; ++p)
        if ((p[0] == '\\' || p[0] == '/') && p[1] == 's' && p[2] == 'r' && p[3] == 'c' &&
            (p[4] == '\\' || p[4] == '/'))
            rel = p + 5;
    return rel;
}

void LogHookFailure(const char *step, const HookAutoRegister &node, MH_STATUS status) {
    Debug::Log::Printf("[install] %s(0x%08X) failed: %s, registered at %s:%d. "
                       "No ClassicAPI hook was enabled.",
                       step, static_cast<unsigned>(node.target), MH_StatusToString(status),
                       SourceRelativePath(node.file), node.line);
}

} // namespace

bool RunHookRegistrations() {
    for (auto *node = g_hookHead; node != nullptr; node = node->next) {
        auto *targetPtr = reinterpret_cast<LPVOID>(node->target);
        // A hook must wrap the engine's body, not wow_turbo's reimplementation.
        Compat::WowTurbo::Reclaim(node->target);
        MH_STATUS status =
            MH_CreateHook(targetPtr, node->hook, reinterpret_cast<LPVOID *>(node->original));
        if (status != MH_OK) {
            LogHookFailure("MH_CreateHook", *node, status);
            return false;
        }
        // Queue, don't enable. The caller (InstallHooks) applies every
        // queued hook with a single MH_ApplyQueued, so all ~90 hooks share
        // ONE thread-freeze instead of one freeze per hook. This is the
        // difference that keeps install cheap on machines whose security
        // stack intercepts SuspendThread / VirtualProtect per call.
        status = MH_QueueEnableHook(targetPtr);
        if (status != MH_OK) {
            LogHookFailure("MH_QueueEnableHook", *node, status);
            return false;
        }
    }
    return true;
}

} // namespace Game
