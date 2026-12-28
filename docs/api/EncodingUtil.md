# EncodingUtil

`C_EncodingUtil` changes a string or a Lua value into a different format, and
back. It has Base64, hexadecimal, compression, JSON and CBOR.

To make text that players can copy, for example to share settings, use three
functions in this order:

```lua
local data = C_EncodingUtil.SerializeCBOR(settings)
local text = C_EncodingUtil.EncodeBase64(C_EncodingUtil.CompressString(data))

-- back to a table
local packed = C_EncodingUtil.DecodeBase64(text)
local copy = C_EncodingUtil.DeserializeCBOR(C_EncodingUtil.DecompressString(packed))
```

Data that is not correct can cause a Lua error. If the text comes from a
different player, call the functions through `pcall`.

## `C_EncodingUtil.EncodeBase64(source [, variant])` / `C_EncodingUtil.DecodeBase64(source [, variant])`

`EncodeBase64` returns a string as Base64. `DecodeBase64` returns the string
that a Base64 text contains.

| `variant` | Value | Last two characters of the alphabet |
|---|---|---|
| `Enum.Base64Variant.Standard` (default) | 0 | `+` and `/` |
| `Enum.Base64Variant.StandardUrlSafe` | 1 | `-` and `_` |

```lua
C_EncodingUtil.EncodeBase64("Hello")     -- "SGVsbG8="
C_EncodingUtil.DecodeBase64("SGVsbG8=")  -- "Hello"
```

- `EncodeBase64` adds `=` at the end in both variants.
- `DecodeBase64` reads the characters of both variants. It ignores all other
  characters, and it stops at the first `=`.
- If the last group is not full and has no `=`, `DecodeBase64` drops it.

## `C_EncodingUtil.EncodeHex(source)` / `C_EncodingUtil.DecodeHex(source)`

`EncodeHex` returns two lowercase hexadecimal digits for each byte.
`DecodeHex` returns the string that the digits contain, and reads uppercase
and lowercase digits.

```lua
C_EncodingUtil.EncodeHex("Hi")    -- "4869"
C_EncodingUtil.DecodeHex("4869")  -- "Hi"
```

- An odd number of characters causes an error.
- If a character is not a hexadecimal digit, the bytes from that position are
  zero. The result keeps its full length.

## `C_EncodingUtil.CompressString(source [, method, level])` / `C_EncodingUtil.DecompressString(source [, method])`

`CompressString` returns a smaller string. `DecompressString` returns the
original string.

| `method` | Value |
|---|---|
| `Enum.CompressionMethod.Deflate` (default) | 0 |
| `Enum.CompressionMethod.Zlib` | 1 |
| `Enum.CompressionMethod.Gzip` | 2 |

| `level` | Value |
|---|---|
| `Enum.CompressionLevel.Default` (default) | 0 |
| `Enum.CompressionLevel.OptimizeForSpeed` | 1 |
| `Enum.CompressionLevel.OptimizeForSize` | 2 |

```lua
local packed = C_EncodingUtil.CompressString(text, Enum.CompressionMethod.Zlib)
local same = C_EncodingUtil.DecompressString(packed, Enum.CompressionMethod.Zlib)
```

- Give `DecompressString` the same `method` as `CompressString`. It does not
  find the method by itself.
- Data that is damaged or not complete causes an error.
- A result larger than 100 MiB causes an error.

## `C_EncodingUtil.SerializeJSON(value [, options])` / `C_EncodingUtil.DeserializeJSON(source)`

`SerializeJSON` returns a Lua value as JSON. `DeserializeJSON` returns the Lua
value that a JSON text contains.

```lua
C_EncodingUtil.SerializeJSON({ 1, 2, 3 })         -- "[1,2,3]"
C_EncodingUtil.SerializeJSON({ name = "Bob" })    -- '{"name":"Bob"}'
C_EncodingUtil.DeserializeJSON("[1,2,3]")[2]      -- 2
```

- A table with the keys 1 to n becomes an array. An empty table is also an
  array. Any other table becomes an object, and its keys must be strings.
- These values cause an error: infinity, NaN, a function, a userdata, a
  thread, a key that is not a string, a table that contains itself, and more
  than 100 tables inside each other.
- If `options` is `{ ignoreSerializationErrors = true }`, a value that causes
  an error becomes `null`. A key that is not a string is left out.
- `DeserializeJSON` reads `null` as `nil`.
- Text that does not start with a JSON value causes an error. If the error
  comes after the start of an array or an object, the function returns the
  part that it read. For example, `[1,2,x` gives `{ 1, 2 }`.

## `C_EncodingUtil.SerializeCBOR(value [, options])` / `C_EncodingUtil.DeserializeCBOR(source)`

`SerializeCBOR` returns a Lua value as CBOR, a binary format. `DeserializeCBOR`
returns the Lua value. In CBOR, the keys of a table can be any numbers. In JSON,
they cannot.

```lua
local data = C_EncodingUtil.SerializeCBOR({ [133] = "Fireball" })
C_EncodingUtil.DeserializeCBOR(data)[133]   -- "Fireball"
```

- A function, a userdata, a thread, a table that contains itself, and more
  than 100 tables inside each other cause an error.
- If `options` is `{ ignoreSerializationErrors = true }`, a value that causes
  an error becomes `nil` when you read it back.
- If the source contains more than one value, `DeserializeCBOR` returns all of
  them, up to 100.
- Tags, indefinite lengths and data that is not complete cause an error.

## `Constants.EncodingLimits`

| Field | Value | Limit |
|---|---|---|
| `EncodingDecompressSizeLimit` | 104857600 | The largest result of `DecompressString`, in bytes. |
| `EncodingStackSizeLimit` | 100 | The number of tables inside each other in the JSON and CBOR functions. |
