# Verify a download

GitHub builds and signs the `ClassicAPI.dll` of each release. If you got the
DLL from a different place, for example a launcher or a chat, you can verify
that it is the same file.

1. Install the [GitHub CLI](https://cli.github.com/).
2. Run `gh auth login` to sign in to GitHub.
3. Open a terminal in the folder that contains the DLL.
4. Run this command:

```
gh attestation verify ClassicAPI.dll --repo brues-code/ClassicAPI
```

If the file is a signed release, the command shows `Verification succeeded!`.
If the command shows `no attestations found`, the file is not a signed release.
Download the
[latest release](https://github.com/brues-code/ClassicAPI/releases/latest)
instead.
