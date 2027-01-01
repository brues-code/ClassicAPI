-- The text the table inspector shows for a value that is not a number, a
-- string, a boolean or a region. Retail shows "N/A" for all of them.
local _, ns = ...;

-- The most entries a row or its tooltip lists. It also keeps the sort cheap on
-- a table with thousands of entries.
local MAX_KEYS = 30;
-- A string is cut here because its tooltip line does not wrap.
local MAX_STRING_LENGTH = 100;
-- A row shows about 50 characters; the filter box searches all of them.
local MAX_ROW_LENGTH = 200;

local function FormatString(text)
	if #text > MAX_STRING_LENGTH then
		text = string.sub(text, 1, MAX_STRING_LENGTH) .. "...";
	end
	text = string.gsub(text, "|", "||");
	text = string.gsub(text, "\n", "\\n");
	return '"' .. text .. '"';
end

local function FormatKey(key)
	if type(key) ~= "string" then
		return "[" .. tostring(key) .. "]";
	elseif string.find(key, "^[%a_][%w_]*$") then
		return key;
	end
	return "[" .. FormatString(key) .. "]";
end

-- A value inside a previewed table. The [0] test is for a region itself: a
-- table of region methods also has GetDebugName, and calling it there fails.
local function FormatEntryValue(value)
	local valueType = type(value);
	if valueType == "string" then
		return FormatString(value);
	elseif valueType == "function" then
		return valueType;
	elseif valueType ~= "table" then
		return tostring(value);
	elseif type(rawget(value, 0)) == "userdata" and value.GetDebugName then
		return ns.FrameName(value);
	elseif next(value) == nil then
		return "{}";
	end
	return "(" .. table.count(value) .. ") {...}";
end

-- The entries of `tbl` as a table constructor writes them, one string each, in
-- key order: the first MAX_KEYS keys, or fewer once the text reaches
-- `maxLength` characters. A last "..." stands for the entries left out.
function ns.FormatEntries(tbl, maxLength)
	local keys = {};
	for key in pairs(tbl) do
		table.insert(keys, key);
		if #keys == MAX_KEYS then
			break;
		end
	end
	table.sort(keys, ns.KeyLess);

	local entries, length = {}, 0;
	for index, key in ipairs(keys) do
		local entry = FormatEntryValue(tbl[key]);
		if key ~= index then
			entry = FormatKey(key) .. " = " .. entry;
		end
		table.insert(entries, entry);
		length = length + #entry;
		if maxLength and length >= maxLength then
			break;
		end
	end

	if #entries < table.count(tbl) then
		table.insert(entries, "...");
	end
	return entries;
end

-- One line for a row. A table shows its number of entries, then the entries:
-- (3) { file = "a.wav", muted = false, time = 12 }
function ns.DescribeValue(value)
	local valueType = type(value);
	if valueType == "table" then
		if next(value) == nil then
			return "{}";
		end
		return "(" .. table.count(value) .. ") { " .. table.concat(ns.FormatEntries(value, MAX_ROW_LENGTH), ", ") .. " }";
	elseif valueType == "function" then
		return tostring(value) .. " (" .. ns.OwnerLabel(ns.Owner(value)) .. ")";
	end
	return tostring(value);
end
