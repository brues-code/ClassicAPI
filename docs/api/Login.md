# Login

These functions log in from the login screen and keep cached credentials, so
that a player can log in again without the password. They are available only
on the login screen. In the world, `C_Login` does not exist.

## Cached credentials

Cached credentials are not the password. They are a hash that the game makes
from the account name and the password, and the login server accepts it in
place of the password. The hash cannot log in to a different server, and it
does not show the password. Anyone who reads the hash can still log in to
this server with it.

The game caches the credentials of an account only after a login with a typed
password succeeds. The login must also remember the account name: after the
login call, `GetSavedAccountName()` must return that account. The "Remember
account name" check box on the login screen sets this name. If the login
fails, the game caches nothing. If the cached credentials are already
correct, the game does not write them again.

Each realmlist has its own cached credentials. The realmlist is the address
in `realmlist.wtf`, not the realm name. An account that has cached
credentials on one realmlist does not show on a different realmlist.

Cached credentials are kept in the Windows Credential Manager, under
"Generic Credentials", with names that start with `ClassicAPI/SRP6/`. Windows
encrypts them for your Windows user. Other Windows users cannot read them.
Programs that run as your Windows user can read them. You can remove them
there, or with `C_Login.DeleteCachedCredentials`.

Entries with names that start with `ClassicAPI/WoW/` contain passwords. The
login screen deletes these entries the first time that it opens. To cache the
credentials of such an account again, type its password one more time.

## `C_Login.Login(accountName, passwordEditBox)`

Logs in with `accountName` and the text of the edit box `passwordEditBox`.
The function reads the password from the edit box and then empties the edit
box. The password does not go through Lua as a string.

If the account name or the password is empty, the login screen shows the
usual error. If `accountName` is not a string or `passwordEditBox` is not an
edit box, the call is an error.

```lua
function AccountLogin_Login()
    C_Login.Login(AccountLoginAccountEdit:GetText(), AccountLoginPasswordEdit)
    if AccountLoginSaveAccountName:GetChecked() then
        SetSavedAccountName(AccountLoginAccountEdit:GetText())
    else
        SetSavedAccountName("")
    end
end
```

## `C_Login.CachedLogin(accountName)`

Logs in with the cached credentials of `accountName` on the current
realmlist. The login screen shows the same dialogs as for a typed login. If
the account has no cached credentials, nothing occurs.

```lua
function CachedLoginButton_OnClick()
    C_Login.CachedLogin(this.account)
end
```

## `C_Login.GetCachedCredentials()`

Returns a table with the names of the accounts that have cached credentials
on the current realmlist. The names are in upper case and in alphabetical
order. If there are none, the table is empty.

```lua
local accounts = C_Login.GetCachedCredentials()
for i = 1, table.getn(accounts) do
    print(accounts[i])
end
```

## `C_Login.GetLastLoginTime(accountName)`

Returns the time of the last login of `accountName` on the current
realmlist, in seconds since 1970-01-01 UTC. The game records this time for
each login that succeeds with an account that has cached credentials. The
time comes from the clock of your computer. If no time is recorded, the
function returns `nil`.

The time is kept in the Windows registry of your Windows user, under
`HKEY_CURRENT_USER\Software\ClassicAPI\CachedLogins`.
`C_Login.DeleteCachedCredentials` also removes the time.

```lua
local lastLogin = C_Login.GetLastLoginTime("MYACCOUNT")
if lastLogin then
    print("Last logged in: "..date("%m/%d/%Y", lastLogin))
end
```

## `C_Login.DeleteCachedCredentials(accountName)`

Removes the cached credentials of `accountName` on the current realmlist.
The case of `accountName` is not important. If the account has no cached
credentials, nothing occurs.

```lua
C_Login.DeleteCachedCredentials("OLDACCOUNT")
```
