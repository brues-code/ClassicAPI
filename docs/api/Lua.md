# Lua

Standard-library functions that this Lua 5.0 is missing — restored by
ClassicAPI so addons find them. Most are single-function additions (several are
just the 5.0→5.1 renames — `string.gmatch`←`gfind`, `math.fmod`←`math.mod`);
`coroutine.*` restores the whole stripped coroutine library.

## Lua 5.1 syntax

The game runs Lua 5.0. It cannot compile five pieces of Lua 5.1 syntax that
many addons use. These are the length operator `#`, the modulo operator
`%`, `...` used as an expression, `0x` hexadecimal number literals, and
leveled long brackets (`[=[ ... ]=]`). ClassicAPI rewrites addon source to
the 5.0 equivalent before it compiles, so all five work:

```lua
local n = #myTable          -- length operator
local r = a % b             -- modulo operator
local args = { ... }        -- ... as an expression, not only in a parameter list
local mask = 0xFF00         -- hex number literal
local doc = [=[ has ]] in it ]=]   -- leveled long bracket
```

The rewrite is transparent. You do not call anything. It runs on every
chunk the client compiles — addon files, `loadstring`, and XML `<OnLoad>`
handlers.

What each form does:

- `#x` gives the length of a string, or a border of a table (the value
  Lua 5.1 `#` returns). It ignores `table.setn`.
- `a % b` uses the Lua 5.1 result `a - floor(a/b)*b`, which takes the sign
  of `b`. This differs from `math.mod` (C `fmod`, truncated toward zero):
  `-1 % 3` is `2`, while `math.mod(-1, 3)` is `-1`.
- `...` as an expression yields all the varargs. The `...` in a function
  parameter list stays as the vararg declaration.
- A call to a function that reads its `...` (or `arg`) makes a new table
  for the varargs. Lua 5.1 does not make this table. Do not put such a
  function on a path that runs each frame. A function that declares `...`
  and does not read it makes no table.
- `0xFF00` becomes its decimal value (`65280`) — the same number Lua 5.1
  produces. The 5.0 lexer rejects `0x` literals, so without this an addon
  needs `tonumber("0xFF00", 16)`.
- `[=[ ... ]=]` (a leveled long bracket, with any number of `=`) holds text
  a plain `[[ ... ]]` cannot, such as text that contains `]]`. ClassicAPI
  rewrites a leveled long string to a plain long string, or to a quoted
  string when its body needs one. It removes a leveled long comment
  (`--[=[ ... ]=]`).

**Addon file arguments.** An addon can read its name and its private
table from the file arguments:

```lua
local addonName, addonTable = ...
```

ClassicAPI supplies these values to any file under `Interface\AddOns\` that reads `...`. `addonName` is the
folder name. `addonTable` is one table shared by every file of that addon.
To read another addon's table, use
[`C_AddOns.GetAddOnLocalTable`](AddOns.md#c_addonsgetaddonlocaltablename), which
needs that addon's opt-in.

**Limits.**

- The rewrite reads strings and comments correctly. A `%` in `"%d"` or a
  `#` in `--[[ # ]]` is left alone.
- A plain long string that contains `[[` nests and closes by depth, the
  same as the 5.0 engine. Lua 5.1 does not nest. For text that contains
  `[[` or `]]`, use a leveled bracket (`[=[ ... ]=]`).
- ClassicAPI rewrites a leveled long string to a plain `[[ ... ]]` when it
  can, which keeps the exact value. A body that contains `[[` or `]]`, or
  ends with `]`, becomes a quoted string instead. A quoted string keeps a
  leading newline in the value. Lua 5.1 drops that newline.
- Only integer hex is converted. Hex *floats* (`0x1.8p3`) and literals
  wider than 64 bits are left as-is. Both are almost nonexistent in addon
  code.
- Error line numbers stay correct. The rewrite adds no new lines.
- The globals `__len` and `__mod` are the rewrite's helper functions.
  Treat them as internal. Do not call them directly.
- To turn a rewrite off for diagnosis, call
  `_classicapi_SetTranspileOption(name, false)`, where `name` is
  `"Length"`, `"Modulo"`, `"VarargExpansion"`, `"HexLiterals"`, or
  `"LongBrackets"`. This
  reverts affected chunks to the state that fails to compile, so use it
  only to answer "is the rewrite breaking this addon?".
- `_classicapi_TranspileStats()` returns seven numbers: the chunks loaded,
  their bytes, the chunks that needed a full token pass, those bytes,
  the milliseconds the rewrite has used since the client started, the
  number of [XML script bodies](Frame.md#xml-script-bodies-see-self-and-their-arguments)
  compiled with their parameters, and the number of unread `...`
  declarations the rewrite removed.

## Upvalue limit

A function can use up to 60 upvalues — the outer locals it refers to.

Lua 5.0 stops at 32 and rejects the whole file with `too many upvalues
(limit=32)`. A large handler that reads many file-level locals can be
valid Lua 5.1, which allows 60, and still fail to load here for that
reason alone. ClassicAPI raises the limit to the same 60.

Nothing changes for a function within the old limit. Past 60 the error is
the same message with the new number: `too many upvalues (limit=60)`.

## `for` loop variables per pass

Each pass of a `for` loop has its own loop variables, so a function made
inside the loop keeps the values of the pass that made it.

```lua
local show = {}
for i, name in ipairs({ "a", "b" }) do
    show[i] = function() return name end
end
show[1]()   -- "a"
show[2]()   -- "b"
```

This applies to both `for ... in` loops and numeric loops, and to every
function made in the loop body, at any depth.

A function sees the value the variable has at the end of its pass. If the
body changes a loop variable after it makes the function, the function sees
the changed value.

If the body assigns to a loop variable, the next pass starts from the new
value. For example, `i = i + 1` in a numeric loop skips a pass. Lua 5.1 does
not do this. Do not assign to loop variables in code that must work the same
on every client.

## String methods (`s:upper()`, `s:format(...)`)

In Lua 5.1, every string value accepts method calls: `s:method(...)`
resolves through the `string` table. Lua 5.0 has no string methods. Without
ClassicAPI, any `s:upper()` fails with `attempt to index a string value`.
ClassicAPI restores the 5.1 behavior:

```lua
("asd"):upper()              -- "ASD"
("%d gold"):format(price)    -- method call on a literal
msg:match("^!(%w+)")         -- method call on a variable
link:sub(1, 5)
```

- Both call forms work and give the same result: `s:upper()` and
  `string.upper(s)`.
- Every function in the `string` table is reachable as a method. That
  includes the ClassicAPI additions ([`match` /
  `gmatch`](#stringmatch--stringgmatch),
  [`reverse`](#stringreverses--strrevs)) and any function an addon adds to
  `string`.
- Reading an unknown key gives `nil`, the Lua 5.1 result: `("x").nope` is
  `nil`, and `("x"):nope()` fails with `attempt to call`, not `attempt to
  index`.
- Writing to a string (`("x").y = 1`) still fails, the same as Lua 5.1.
- `getmetatable("")` returns the shared string metatable, the same table
  for every string. Its `__index` is the `string` table. You can change the
  metatable, but `setmetatable` cannot replace it:

  ```lua
  getmetatable("").__index == string                -- true
  getmetatable("").__index.shout = function(s) return s:upper() .. "!" end
  ("hi"):shout()                                    -- "HI!"
  ```

- Works everywhere strings do: in the world, on the login screen, and
  inside coroutines.
- To turn method resolution off for diagnosis, call
  `_classicapi_SetStringMethods(false)`. Strings then have no metatable
  and error on index, as they do in Lua 5.0. Use it only to answer "is this backport breaking
  this addon?".

## `getfenv` / `setfenv` environment protection

A sandbox can hide the environment table that it gives to restricted code.
Put a metatable on that table with an `__environment` field:

```lua
local view = setmetatable({}, { __environment = "protected" })
setfenv(restrictedFn, view)
```

After this, `getfenv()` in the sandbox returns the `__environment` value.
It does not return the real table, so the restricted code cannot get the
true environment.

`__environment` has no effect on `setfenv`. `setfenv` returns the function
that it changed, so you can write it on one line:

```lua
local f = setfenv(loadstring(source), env)
```

`setfenv(0, env)` changes the environment of the running thread and
returns nothing.

## `select(index, ...)`

The Lua 5.1 vararg helper, added to the game's Lua 5.0. Two forms:

- `select('#', ...)` → the number of extra arguments passed after the
  index.
- `select(n, ...)` → all arguments from position `n` onward. `n` may be
  negative to count back from the end (`-1` is the last argument).

Errors on a non-numeric, non-`'#'` first argument or an index of 0 /
below the negative range (matching Lua 5.1's `luaL_checkint` +
`index out of range` behavior). Registered on **both** Lua states, so it's
available to in-game addons and glue-screen (login/char-select) code alike.

```lua
select('#', 'a', 'b', 'c')   -- 3
select(2, 'a', 'b', 'c')     -- 'b', 'c'
select(-1, 'a', 'b', 'c')    -- 'c'

-- Idiomatic vararg count inside a function:
local function log(...)
    for i = 1, select('#', ...) do
        print(i, (select(i, ...)))
    end
end
```

Ported from Lua 5.1's `luaB_select` (lbaselib.c). The numeric form pushes
nothing — the varargs are already on the stack, so it just returns the
count of the slice from `n+1` onward.

## `unpack(list [, i [, j]])`

The Lua 5.1 range form. The stock 5.0 `unpack(list)` takes no range
arguments and ignored extras **silently** — `unpack(t, 2)` returned the
whole table: wrong values, no error. ClassicAPI replaces `unpack` with
the 5.1 version (a port of `luaB_unpack`):

```lua
unpack({10, 20, 30})        -- 10, 20, 30
unpack({10, 20, 30}, 2)     -- 20, 30
unpack({10, 20, 30}, 2, 2)  -- 20
```

`i` defaults to `1` and `j` to the table length — the `table.getn`
length, so a vararg `arg` table's `n` field is honored and embedded nils
keep their slots. Errors on a non-table first argument, exactly like 5.1.

## `newproxy([proxy])`

Returns a new empty userdata. The argument sets its metatable:

- `false` or no argument: the userdata has no metatable.
- `true`: the userdata gets a new empty metatable. Use `getmetatable` to get
  this metatable and add metamethods to it.
- A userdata from `newproxy(true)`: the new userdata shares the metatable of
  that userdata.

Any other argument causes the error `boolean or proxy expected`.

```lua
local proxy = newproxy(true)
getmetatable(proxy).__gc = function() print("collected") end
local twin = newproxy(proxy)  -- same metatable as proxy
```

## `scrub(...)`

Returns its arguments. Each argument that is not a boolean, a number or a
string becomes `nil`.

```lua
scrub(1, "a", true, {}, print)  -- 1, "a", true, nil, nil
```

## `difftime(time2 [, time1])`

Returns the number of seconds from `time1` to `time2`. `time1` is 0 by
default. Both values are times in seconds, as `time()` returns.

```lua
local start = time()
-- ...
difftime(time(), start)  -- the seconds since start
```

## `xpcall(f, msgh [, arg1, ...])`

Calls `f` under the message handler `msgh`, passing the trailing arguments
to `f`. Returns `true` plus everything `f` returned, or `false` plus the
handler's return.

Stock `xpcall` takes only `(f, msgh)` and calls `f` with no arguments. It
does not error on extra arguments — it discards them, so a function that
reads its parameters receives nil. ClassicAPI forwards them instead:

```lua
local ok, sum = xpcall(function(a, b) return a + b end, geterrorhandler(), 2, 3)
-- ok = true, sum = 5
```

A two-argument call behaves exactly as before, so the capturing-closure
form stays correct and needs no change:

```lua
xpcall(function() return f(a, b) end, handler)
```

Available to in-game addons and glue-screen code alike.

`error("...")` reaches the handler, the same as a runtime error. An addon
can replace the global `error` with a function that does not raise. For
example, pfUI's `error` prints the message to the chat frame and returns.
Then `f` continues, and `xpcall` returns `true`.

## `GetCallstackHeight()` / `GetErrorCallstackHeight()` / `SetErrorCallstackHeight([height])`

An error handler uses these functions to find the code that caused an
error. The handler can then show the stack from that code, and not from
the handler.

- `GetCallstackHeight()` returns the number of call levels on the stack.
  The function that calls `GetCallstackHeight` is level 1. C functions
  count as levels. A tail call that Lua does not keep does not count, so
  the number can be less than the levels of `debugstack`. Inside a
  coroutine, the function counts the levels of the main thread.
- `GetErrorCallstackHeight()` returns the stack height of the Lua function
  that caused the error, while the game reports an error to the error
  handler. C functions such as `error` and `assert` are skipped, so the
  height is that of the function that called them. A chunk is skipped too:
  for an error raised directly in a `/run` line, the height is that of the
  chat code that ran the line. With no Lua function above the error, the
  height is `0`. When no error is being reported, the function returns nil.
- `SetErrorCallstackHeight(height)` sets the height that
  `GetErrorCallstackHeight` returns. A set height is also used for a raised
  error, until `SetErrorCallstackHeight(nil)` removes it. `CallErrorHandler`
  and `assertsafe` use this function to report from the code that called
  them. `height` must be a number in the 32-bit range, or the call raises
  an error; a fraction rounds toward `0`.

This function returns the stack from the code that caused the error:

```lua
local function ErrorStack()
    local errorHeight = GetErrorCallstackHeight()
    if not errorHeight then
        return debugstack(2)
    end
    return debugstack(GetCallstackHeight() - errorHeight + 1)
end
```

Works in the world and on the login screen.

## `debugstack(thread [, start [, count1 [, count2]]])`

With a coroutine as the first argument, `debugstack` returns the call stack
of that coroutine. `start` is 0 by default, which is the innermost level of
the coroutine. Without a coroutine, `debugstack` works as before.

```lua
local co = coroutine.create(function() coroutine.yield() end)
coroutine.resume(co)
print(debugstack(co))
```

## `debuglocals([level [, skipFunctionsAndUserdata]])`

Returns the local variables and the upvalues of a call level as one string.
An error handler uses it to show the values in the code that caused the
error. `level` counts the same as in `debugstack`, and is 1 by default.

Each variable is one `name=value` line:

- A number with no fraction shows as a whole number (`12`), any other number
  with six decimals (`2.500000`), and an infinite number or NaN as
  `Infinite`.
- A string shows in quotes, up to its first line break.
- A table shows its header, then its fields one space in, between `{` and
  `}`. A table with no field to show is its header alone. The header is the
  result of the table's `ToDebugString` method when it has one. For a frame,
  it is the frame's name (or its type, when it has no name) and where it was
  created: `MyFrame <MyAddon.lua:12>`, or `<MyAddon.xml>` for a frame from
  XML. Otherwise it is `<table>`. A table inside a table shows its header
  only.
- A field key prints as a number in the same way, as text, or as the name of
  its type.
- A function shows the file and line where it is defined.

If `skipFunctionsAndUserdata` is `true`, function and userdata values do not
show, also inside tables. The text stops at 4095 bytes. A `level` that does
not exist returns an empty string.

```lua
seterrorhandler(function(message)
    local level = GetCallstackHeight() - GetErrorCallstackHeight() + 1
    print(debuglocals(level, true))
end)
```

The error window shows these values under **Locals**.

## `collectgarbage(opt [, arg])`

Accepts Lua 5.1's string options. The stock 5.0 collector takes only an
optional numeric threshold and errored on every string option
(`bad argument #1 (number expected, got string)`).

- `"count"` — returns the KB of Lua memory in use (the `gcinfo()` value).
- `"collect"` — runs a full garbage-collection cycle. Returns `0`.
- `"step"` — accepted no-op returning `true`. The 5.0 collector cannot
  step incrementally; `true` means "cycle finished", so
  `repeat until collectgarbage("step")` loops exit immediately.
- `"stop"` / `"restart"` / `"setpause"` / `"setstepmul"` — accepted
  no-ops returning `0`. The 5.0 collector has no toggle or tuning;
  callers lose the optimization, nothing breaks.
- A number (or no argument) keeps the stock threshold behavior
  unchanged.

## `table.wipe(t)` / `wipe(t)`

Removes every key from `t`, leaving it empty but preserving its
internal hash and array capacity. Returns `t` for chaining. `wipe` is
the same function as a global.

```lua
local cache = {}
-- ... fill it up ...
table.wipe(cache)              -- cache is now {}
local also_t = table.wipe(t2)  -- also_t === t2 after wipe
```

Uses Lua 5.0's `lua_next` entry points. `lua_next` walks the hash node
array linearly, so the canonical `lua_next` + `rawset(k, nil)`
"during-iteration removal" pattern works in practice even though it's
technically undefined per the Lua reference manual.

Errors on non-table input.

## `table.count(tbl)`

Returns `(numTableNodes, numArrayNodes, maxArrayIndex)` describing how a table
is populated (a diagnostic). These are counts of live entries, **not** the
table's allocated capacity:

- **`numTableNodes`** — total number of key/value pairs.
- **`numArrayNodes`** — how many of those have an integer key in the range
  `[1..numTableNodes]` (the "contiguous array part" heuristic).
- **`maxArrayIndex`** — the largest positive integral key (`>= 1`), or `0` if
  there is none. Negative/zero integral keys don't count.

```lua
table.count({ 10, 20, 30 })           -- 3, 3, 3
table.count({ a = 1, b = 2 })         -- 2, 0, 0
table.count({ [1] = "x", foo = "y" }) -- 2, 1, 1
table.count({ [100] = "x" })          -- 1, 0, 100
table.count({ [-3] = "x" })           -- 1, 0, 0
```

Pure iteration over the table (`lua_next`), so no dependency on Lua's internal
storage layout. Errors on non-table input.

## `table.contains(tbl, value)`

Returns `true` if a value in the table is equal to `value`.

```lua
table.contains({ "a", "b" }, "b")   -- true
table.contains({ key = 5 }, 5)      -- true
table.contains({ key = 5 }, "key")  -- false (keys do not count)
```

The function compares as the `==` operator does. For a `nil` value it returns
`false`. A first argument that is not a table raises an error.

## `table.create(arraySizeHint [, nodeSizeHint])`

Returns a new empty table with space for `arraySizeHint` array entries (keys
1 to n) and `nodeSizeHint` other keys. As a result, the table does not grow
step by step while you fill it.

- Each hint is a number. The function removes the fractional part of a hint
  (it rounds toward zero).
- A hint less than 0 counts as 0. A hint more than 1048576 counts as 1048576.
- `nodeSizeHint` is optional. The default is 0.
- The hints only reserve space. The new table is empty, and `#t` is 0.

```lua
local list = table.create(100)   -- space for 100 array entries
local map = table.create(0, 16)  -- space for 16 keyed entries
```

The function gives an error in these conditions:

- `arraySizeHint` is missing.
- A hint is not a number.
- A hint is less than -2147483648 or more than 2147483647.

## `C_TableUtil.FindIndexedMismatch(t1, t2)`

Returns the first index `i` where `t1[i]` and `t2[i]` are not equal. Returns
nil when there is no such index.

- The function compares the indexes from 1 to the longer length (`#t1` or
  `#t2`).
- Each comparison is the same as the `==` operator.
- After the end of the shorter table, its values are nil. As a result, two
  tables with different lengths differ at the index after the end of the
  shorter table.
- Both arguments must be tables. Other types give an error.

```lua
C_TableUtil.FindIndexedMismatch({ 1, 2, 3 }, { 1, 2, 3 }) -- nil
C_TableUtil.FindIndexedMismatch({ 1, 2, 3 }, { 1, 5, 3 }) -- 2
C_TableUtil.FindIndexedMismatch({ 1, 2 }, { 1, 2, 3 })    -- 3
```

## `table.freeze(tbl)`

Makes `tbl` read-only and returns it. A frozen table stays frozen.

After the call:

- An assignment `tbl[k] = v` gives the error "attempted to perform indexed
  assignment on a frozen table".
- If the metatable of `tbl` has a `__newindex` field, each assignment goes to
  `__newindex` and does not give an error. This is also true for keys that
  already exist.
- `rawset`, `table.insert`, `table.remove`, `table.sort`, `table.wipe`, and
  other functions that write to the table give the same error. These
  functions do not use `__newindex`.
- `setmetatable(tbl, ...)` gives the error "attempted to replace metatable of
  a frozen table".
- Reads and iteration work as before.

Code from an addon can freeze only a table that the same addon made. Code from
a macro or `/run` can freeze only a table that macro code made. For other
tables, the function gives an error. The default UI can freeze all tables.

```lua
local t = table.freeze({ 1, 2, 3 })
print(t[2])                            -- 2
print(pcall(function() t[4] = 4 end))  -- false, "...a frozen table"
```

## `table.isfrozen(tbl)`

Returns `true` if `table.freeze` froze `tbl`. Otherwise returns `false`.

## `table.maxn(t)`

Returns the largest positive numeric key of `t`, or `0` when it has none
(Lua 5.1, `luaB_maxn`). Unlike `table.getn` it scans every key, so it
sees past nil holes in sparse arrays:

```lua
table.maxn({ 10, 20, 30 })          -- 3
table.maxn({ [1] = "x", [9] = "y" }) -- 9  (getn would say 1)
table.maxn({ a = 1 })               -- 0
```

Errors on non-table input.

## `table.removemulti(t [, pos [, count]])`

Removes `count` elements from `t`, starting at position `pos`, and returns
the removed elements in order. The elements after them move down to fill the
gap. `pos` is the last position by default, and `count` is 1 by default.

If `t` is empty, the function returns no values. If the range is not inside
the table, the function causes the error `parameters out of bounds`.

```lua
local t = { "a", "b", "c", "d", "e" }
table.removemulti(t, 2, 3)  -- "b", "c", "d"
-- t is now { "a", "e" }
```

## Stale table lengths (5.1 healing)

Lua 5.0 stores a table's `table.insert` / `table.getn` length **out of
band**. Clearing a table's keys (`for k in pairs(t) do t[k] = nil end`)
does not reset it — 5.0 code must also call `table.setn(t, 0)`. Lua 5.1
removed `setn` entirely; lengths are computed from the table itself.

ClassicAPI gives you the 5.1 behavior — code written for Lua 5.1 (or
that detects it) can skip `setn` and still get correct lengths.

When the stored length points past the last value, and the table has no
explicit `n` field, `table.getn` — and everything built on it:
`table.insert`, `table.remove`, `table.concat`, `table.sort`,
`table.foreachi`, `unpack` — returns the true border, the same answer
Lua 5.1 gives. This includes a table that is stale by exactly one slot
(a one-element table that was cleared, or a recycled table whose
previous use was one slot longer). Four things deliberately keep their
old behavior:

- A table with an explicit numeric `n` field (the vararg `arg` contract)
  keeps its stored count, so trailing nils survive
  (`unpack({10, nil, 30, n = 3})` still returns all three slots).
- A trailing nil appended by `table.insert(t, nil)` is a valid empty
  slot, not a stale length. ClassicAPI remembers the append itself, so
  the stored length stays as it is and the next `table.insert` adds
  after the nil rather than writing over it. This is the Lua 5.0
  behavior that Ace2-era argument builders depend on. Only the two-arg
  append form is remembered; `table.insert(t, pos, nil)` is not.
- A table with weak values (`__mode = "v"` or `"kv"`) keeps its stored
  length. The garbage collector clears those slots when nothing else
  holds the value, so a nil slot does not show that the length is
  stale. Table-recycling pools depend on this.
- `table.setn` still works; the heal only changes the answer when the
  stored length points past the last value and the nil was not put
  there by `table.insert`.

## `Mixin(object, ...)` / `CreateFromMixins(...)`

- **`Mixin(object, ...)`** copies each key and value of each mixin onto
  `object`, and returns `object`. If two mixins have the same key, the later
  mixin wins. The copy does not use the `__newindex` metamethod of `object`.
- **`CreateFromMixins(...)`** returns a new table with the keys and values of
  all the mixins.

All arguments must be tables, and `Mixin` must have at least one. For other
calls, the function gives the error "Usage: local outObject = Mixin(object,
...)" or "Usage: local object = CreateFromMixins(...)". The second line of
the error shows the taint of the calling code: "Lua Taint: <name>" or "No Lua
Taint".

```lua
local Greeter = {}
function Greeter:Hello() return "hi, "..self.name end
local obj = CreateFromMixins(Greeter)
obj.name = "Bob"
obj:Hello()   -- "hi, Bob"
```

## `mapvalues(func, ...)`

Calls `func` one time for each value, in order, and returns the results in
place of the values. Each call gives one result. If `func` returns nothing,
the result is `nil`. If `func` returns more than one value, only the first
value is kept.

If the first argument is not a function, the function gives the standard
"bad argument #1" error. With no values, it returns nothing.

```lua
mapvalues(tostring, 1, nil, true)            -- "1", "nil", "true"
mapvalues(function(v) return v * 2 end, 1, 2) -- 2, 4
```

## `string.match` / `string.gmatch`

The Lua 5.1 pattern helpers, added to the game's Lua 5.0 (which ships only
`find` / `gfind` / `gsub`).

- **`string.match(s, pattern [, init])`** — returns the captures of the
  first match, the whole match when the pattern has no captures, or `nil`
  when it doesn't match. Same pattern engine as `string.find` — it's `find`
  returning the captures instead of the `start, end` indices, so it reuses
  the engine's own matcher rather than reimplementing it.
- **`string.gmatch(s, pattern)`** — the match iterator, for
  `for x in string.gmatch(s, pat) do ... end`. This is exactly Lua 5.0's
  `string.gfind` (renamed in 5.1); it's registered as a direct alias.

```lua
local y, m, d = string.match("2024-01-15", "(%d+)-(%d+)-(%d+)")  -- "2024","01","15"
string.match("no digits", "%d+")                                  -- nil

for word in string.gmatch("a,bb,ccc", "[^,]+") do print(word) end -- a / bb / ccc
```

Both call forms work: `string.match(s, p)` and `s:match(p)`. See
[String methods](#string-methods-supper-sformat). `string.match` is also the
global `strmatch`, alongside the game's own `strfind`, `strsub`
and the other globals for the 5.0 string functions. `string.gmatch` is also the
global `gmatch`.

## `string.gsub` replacements

`string.gsub(s, pattern, repl [, n])` replaces each match of `pattern` in
`s`. The replacement `repl` can be a string, a number, a table, or a
function.

- **String or number**: the text replaces the match. In this text, `%0` is
  the whole match and `%1` to `%9` are the captures. If the pattern has no
  captures, `%1` is also the whole match. `%%` is one `%` character.
- **Table**: the first capture is the key. If the pattern has no captures,
  the whole match is the key. The value at that key replaces the match.
- **Function**: the function gets the captures as arguments. If the pattern
  has no captures, it gets the whole match. Its first return value replaces
  the match.

If a table value is `nil` or `false`, the original match stays in the
string. Any other table value that is not a string or a number causes the
error `invalid replacement value (a <type>)`.

If a function returns a value that is not a string or a number, the match is
removed. This includes `nil` and `false`. To keep a match, return the match
itself.

If `repl` is not one of the four types, the call fails with the error
`string/function/table expected`.

```lua
("hello world"):gsub("%w+", "<%0>")
-- "<hello> <world>", 2

("$name the $class"):gsub("%$(%w+)", { name = "Bob", class = "Druid" })
-- "Bob the Druid", 2

("$name and $unknown"):gsub("%$(%w+)", { name = "Bob" })
-- "Bob and $unknown", 2

("a b c"):gsub("%a", function(c) if c == "b" then return "B" end end)
-- " B ", 3   (the function returns nil for "a" and "c")
```

`string.gsub`, the global `gsub`, and the method form `s:gsub(...)` are the
same function.

## `strsplit(sep, str [, pieces])`

The WoW global; splits `str` on **any** character in
`sep` and returns the pieces as multiple values.

- `sep` — a set of delimiter *characters* (not a pattern); each character is
  a delimiter. `","` splits on commas; `" -"` splits on spaces and dashes.
- `pieces` (optional) — caps the number of results. After `pieces - 1`
  splits the rest of the string (delimiters and all) is returned as the final
  piece. `0` or omitted = unlimited. `1` returns the whole string unsplit.

Consecutive/trailing delimiters produce empty pieces.

```lua
strsplit(",", "a,b,c")        -- "a", "b", "c"
strsplit(",", "a,b,c,d", 2)   -- "a", "b,c,d"     (capped at 2)
strsplit(" -", "a b-c")       -- "a", "b", "c"     (space OR dash)
strsplit(",", "a,,b")         -- "a", "", "b"      (empty middle piece)
local zone, x, y = strsplit(":", "Durotar:52:38")
```

Errors `strsplit(): Stack overflow` if a string splits into more pieces than
the Lua stack can grow to hold (`lua_checkstack` guards every push).

Also registered as `string.split`. The separator comes first, so as a
string method it is called on the separator: `(","):split("a,b")`.

## `strjoin(delimiter, ...)`

The inverse of `strsplit`: concatenate the vararg pieces with `delimiter`
between each.

```lua
strjoin(",", "a", "b", "c")   -- "a,b,c"
strjoin("", "a", "b", "c")    -- "abc"
strjoin(",")                  -- ""   (no pieces)
```

A `nil` / non-string-coercible piece is treated as an empty string (so the
delimiters still line up) rather than erroring.

Also registered as `string.join`.

## `strtrim(str [, chars])`

Remove any of the characters in `chars` from both ends of `str`. `chars` is a
literal **set of characters** (not a Lua pattern); it defaults to whitespace
(space, tab, `\n`, `\v`, `\f`, `\r`).

```lua
strtrim("  hello  ")        -- "hello"
strtrim("xxhelloxx", "x")   -- "hello"
strtrim("[a]", "[]")        -- "a"
```

Also registered as `string.trim`, so it works as a
string method: `("  hello  "):trim()` is `"hello"`.

## `strreplace(str, find, replace)`

Replace every occurrence of the literal substring `find` with `replace`,
returning `(result, count)`. This is a **plain-text** replace — no pattern
magic-character escaping, unlike `string.gsub`. An empty `find` returns `str`
unchanged with count `0`.

```lua
strreplace("a.b.c", ".", "-")        -- "a-b-c", 2   (no pattern escaping)
strreplace("hello world", "o", "0")  -- "hell0 w0rld", 2
```

> Not a stock WoW global — a ClassicAPI convenience. For pattern-based
> replacement use `string.gsub`.

## `string.reverse(s)` / `strrev(s)`

Returns `s` with its bytes reversed. Lua 5.1 added `string.reverse`; 5.0's
string library lacks it. Byte-wise (not UTF-8 aware), matching stock Lua.
Registered both on the `string` table and as the `strrev` global.

```lua
string.reverse("abc")   -- "cba"
strrev("hello")         -- "olleh"
```

## `string.byte(s [, i [, j]])` / `strbyte`

Returns the numeric codes of the bytes of `s` from position `i` to position
`j`, as separate values. `i` is 1 by default, and `j` is `i` by default. A
negative position counts back from the end of the string: -1 is the last
byte. Positions outside the string are clamped to it. If the range is empty,
the function returns no values.

The range can have at most about 2,000 bytes. A longer range causes the
error `stack overflow (string slice too long)`.

```lua
string.byte("ABC")          -- 65
string.byte("ABC", 2)       -- 66
string.byte("ABC", 1, -1)   -- 65, 66, 67
strbyte("ABC", -2, -1)      -- 66, 67
string.byte("ABC", 4)       -- (no values)
```

## `strlenutf8(s)`

The number of characters in a UTF-8 string. `strlen` counts bytes, so the
two differ for text with accented or non-Latin letters.

```lua
strlenutf8("abc")       -- 3
strlen("Ärger")         -- 6   (Ä is two bytes)
strlenutf8("Ärger")     -- 5
```

## `strcmputf8i(string1, string2)`

Compares two UTF-8 strings and ignores case. The result is a number:
negative when `string1` sorts first, `0` when the two match, positive when
`string2` sorts first. Only the sign has meaning.

The case fold covers ASCII letters, the Latin-1 letters `à`..`þ`, `œ`, and
the Cyrillic alphabet. Other characters compare by code point.

```lua
strcmputf8i("Thrall", "thrall")    -- 0
strcmputf8i("Ärger", "ärger")      -- 0
strcmputf8i("abc", "abd") < 0      -- true
table.sort(names, function(a, b) return strcmputf8i(a, b) < 0 end)
```

## `strsplittable(sep, str [, pieces])`

The same split as `strsplit`, returned as one array table instead of
multiple values. The arguments have the same meaning. The table form has no
stack limit, so a string can split into any number of pieces.

```lua
strsplittable(":", "hello:world:banana")   -- { "hello", "world", "banana" }
strsplittable(",", "a,b,c,d", 2)           -- { "a", "b,c,d" }
```

## `strconcat(...)` / `string.concat(...)`

Joins every argument into one string with nothing between them, like the
`..` operator. Numbers convert to text, and any other value is an error.
With no arguments it returns `""`.

```lua
strconcat("a", "b", 1)   -- "ab1"
strconcat()              -- ""
```

## `math.fmod(x, y)`

The floating-point remainder of `x / y` (the quotient truncated toward zero),
same as C's `fmod`. A pure 5.0→5.1 rename: Lua 5.0 ships the identical C
function as `math.mod`, and 5.1 renamed the Lua-facing name to `math.fmod`.
Registered as a direct alias — `math.mod` remains available too, so code
written for either name works.

```lua
math.fmod(7, 3)     -- 1
math.fmod(-7, 3)    -- -1   (result takes the sign of the dividend)
math.fmod(5.5, 2)   -- 1.5
```

## `math.modf(x)`

Returns `(integral, fractional)` — the integral part truncated toward zero
and the fractional part carrying `x`'s sign. Lua 5.1 function, genuinely
missing from the Lua 5.0 math library (not just renamed like `fmod`).

```lua
math.modf(3.7)    -- 3, 0.7
math.modf(-3.7)   -- -3, -0.7
math.modf(5)      -- 5, 0
```

## `math.huge`

Positive infinity, as the numeric constant `math.huge` (Lua 5.1). Handy as a
"larger than anything" sentinel in min/max scans.

```lua
local best = math.huge
for _, v in ipairs(costs) do best = math.min(best, v) end
```

## `math.cosh(x)` / `math.sinh(x)` / `math.tanh(x)`

The hyperbolic cosine, sine and tangent of `x`.

```lua
math.cosh(0)  -- 1
math.sinh(0)  -- 0
math.tanh(1)  -- 0.76159415595576
```

## `math.clamp(value, minimum, maximum)`

Limits `value` to the range from `minimum` to `maximum`, and returns the
result.

```lua
math.clamp(5, 1, 3)   -- 3
math.clamp(-2, 0, 1)  -- 0
math.clamp(2, 1, 3)   -- 2
```

If `minimum` is more than `maximum`, the function returns `maximum`. The three
arguments must be numbers. Any other type raises an error.

## `math.round(value [, decimalPlaces])`

Rounds `value` to a number of decimals. `decimalPlaces` is 0 by default. A half
rounds away from zero.

```lua
math.round(2.5)          -- 3
math.round(-2.5)         -- -3
math.round(1234.567, 2)  -- 1234.57
math.round(1250, -2)     -- 1300
```

A negative `decimalPlaces` rounds to tens, hundreds and so on. For -7 or less,
the result is always 0.

## `coroutine.*`

The Lua 5.1 `coroutine` library: `create`, `resume`, `running`,
`status`, `wrap` and `yield`. It works in the world and on the login
screen. One WoW-specific quirk, with `error()`, is called out below.

### `coroutine.create(fn)`

Creates a new coroutine with `fn` as its body and returns the
resulting `thread`. `fn` must be a **Lua** function — passing a
C function (any engine global like `GetTime` or `UnitName`)
raises `bad argument #1 to 'create' (Lua function expected)`.

The new coroutine starts suspended; nothing runs until
`coroutine.resume` is called on it. The args passed to the first
resume become the body's arguments.

### `coroutine.resume(co, ...)`

Resumes a suspended coroutine, passing the trailing args to either
the body (first resume) or back as the return values of the
`coroutine.yield` that paused the coroutine.

Returns:

- `true, ...values` on success, where `values` are whatever the
  coroutine yielded (mid-execution) or returned (on completion).
- `false, errMsg` on error. Two error sources:
  - The coroutine isn't suspended. `errMsg` is
    `"cannot resume <status> coroutine"`, where `<status>` is
    `running`, `normal` or `dead`.
  - The body raised an error: a Lua VM error, or a call to `error`.
    `errMsg` is the error message, usually with a file:line prefix.

Passing more arguments, or getting back more results, than the stack
can hold raises `too many arguments to resume` /
`too many results to resume`.

**Caveat — an addon can change `error()`.** If an addon replaces
the global `error` with a function that does not raise,
`error("msg")` returns normally. pfUI does this: its `error` prints
the message to the chat frame. In a coroutine body, the body then
continues, and `resume` does not return `false`.

### `coroutine.yield(...)`

Suspends the current coroutine. Whatever's passed to `yield`
becomes the return values of the matching `coroutine.resume`
call. When the coroutine is next resumed, the args passed to
`resume` become the return values of `yield`.

Raises an error if called outside a coroutine
(`attempt to yield across metamethod/C-call boundary`) or from
a C function (`cannot yield a C function`).

### `coroutine.status(co)`

Returns the coroutine's state as a string:

| Value | Meaning |
|-------|---------|
| `"running"` | `co` is the currently-running coroutine (i.e. the same thread that called `status`). |
| `"suspended"` | `co` is paused — either initial (never resumed) or mid-yield. |
| `"normal"` | `co` is active but not running: it resumed another coroutine, which is running now. |
| `"dead"` | `co`'s body has returned or errored. |

### `coroutine.wrap(fn)`

Equivalent to `coroutine.create(fn)` followed by returning a
closure that calls `coroutine.resume(co, ...)` on each invocation
— but raises errors instead of returning `false, msg`. A string
error gets the caller's file:line added in front; any other error
value is raised unchanged. Lets you use a coroutine as if it were an
ordinary function:

```lua
local gen = coroutine.wrap(function()
    for i = 1, 5 do coroutine.yield(i) end
end)
print(gen())  -- 1
print(gen())  -- 2
print(gen())  -- 3
```

Calling the wrapped function after the body has completed raises
`cannot resume dead coroutine`. The canonical "iterator that
terminates cleanly through `for ... in`" idiom is to yield an
explicit `nil` at the end so the for-loop's nil sentinel fires:

```lua
local function range(from, to)
    return coroutine.wrap(function()
        for i = from, to do coroutine.yield(i) end
        coroutine.yield(nil)
    end)
end

for n in range(1, 5) do print(n) end
```

### `coroutine.running()`

Returns the coroutine that is currently running, or `nil` when called
from the main thread (Lua 5.1's contract — the 5.2 second return,
`ismain`, is not provided).

```lua
coroutine.running()   -- nil (main thread)
coroutine.wrap(function()
    print(coroutine.status(coroutine.running()))   -- "running"
end)()
```

### Async pattern (`RunAsync` + `C_Timer.After`)

Coroutines pair naturally with `C_Timer.After` for chunked
"do some work, wait a frame, do more" loops. The canonical
scheduler:

```lua
local function RunAsync(fn)
    local co = coroutine.create(fn)
    local function step()
        local ok, delay = coroutine.resume(co)
        if not ok or coroutine.status(co) == "dead" then return end
        C_Timer.After(delay or 0, step)
    end
    step()
end

RunAsync(function()
    for i = 1, 100 do
        DoExpensiveWork(i)
        coroutine.yield(0)     -- next frame
    end
    coroutine.yield(0.5)        -- pause half a second
    DoFinalWork()
end)
```

`coroutine.yield(n)` returns `n` to the scheduler, which schedules
the next `step` after that many seconds. `yield(0)` is the
"resume on the next frame" form (since `C_Timer.After(0, ...)`
fires on the next OnUpdate tick). `RunNextFrame(cb)` wraps the same
primitive for the non-coroutine case.
