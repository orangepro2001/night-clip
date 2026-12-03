# MoonPassword

A password manager for Windows, macOS and Android. One Go core holds all the logic (KDBX 4 vault, SSH keys and
agent, self-update); each platform has a thin native shell. The vault is a standard KeePass file, so it can always
be opened with KeePassXC.

MoonPassword grew out of ClipBridge (clipboard sync over a Tailscale tailnet). Clipboard sync, file transfer and
tailnet pairing were removed in 2026-11; the old design documents are kept in
[`docs/archive-clipbridge/`](docs/archive-clipbridge). On Windows and Android, Settings offers Moon SSO sign-in
and automatic encrypted vault sync. Unlock the local vault with its own master password. Create the
cloud vault on the first device. On a second device, sign into the same account, unlock its local vault
and compare the six-digit code on both devices before approving on the first. See [vault sync](docs/vault-sync.md).

```text
core/                         Go module `moonpassword/core`: all business logic
├── facade/                   Call / NextEvent JSON API shared by every shell
├── vault/                    KDBX 4 vault: entries, groups, history, backups, merge, import/export, TOTP, health
├── sshkey/ sshagent/         SSH private keys in the vault, served by a built-in ssh-agent (docs/adr/009-ssh-agent.md)
├── store/                    SQLite: settings and secrets sealed with the device's database key
├── update/                   signed self-update from release-publish (docs/update.md)
├── migrate/                  reading what an old ClipBridge install left behind
├── markdown/                 Markdown renderer for secure notes
├── cmd/cbcore-dll/           c-shared build → moonpassword_core.dll / .dylib
└── mobile/                   gomobile surface → moonpassword-core.aar
desktop/                      Cross-platform desktop shell (C++23 + wxWidgets 3.3, initial Windows x64 target) and Catch2 unit + core interop tests
macos/MoonPassword.Mac/       macOS shell (Avalonia) with self-contained Shared C# logic
android/                      Android shell (Kotlin, Jetpack Compose), autofill service, biometric unlock
scripts/                      release, update probe, brand icons, key backup
```

## Build

```sh
make test           # Go unit tests (race detector on)
make dll            # core/dist/windows-amd64/moonpassword_core.dll
make aar            # android/app/libs/moonpassword-core.aar
make dist-windows dist-android dist-macos   # release packages (docs/update.md §7b for the Windows setup)
scripts/release-local.sh --no-build --notes "…"   # publish to https://release.moonl.cloud (app `moonpassword`)
```

Toolchain (installed on the build machine, not by this repo): Go, a MinGW gcc, Zig 0.17.1 + CMake + Ninja + vcpkg (Windows desktop),
the .NET 10 SDK (macOS shell), JDK 21, Android SDK 35 with NDK 28.2 and 27.0, `gomobile`, `rcodesign` and `relhub`.
Releases are built and published from the developer PC or KOEI.

## Conventions

- Shells call the core only through `Call` / `NextEvent`; they never import other core packages.
- No Go→C# or Go→Kotlin callbacks; shells pump `NextEvent` on a dedicated thread.
- Logs never contain secrets, vault contents or keys.
- The brand mark is generated from one source: `scripts/brand.py` (docs/brand.md).
