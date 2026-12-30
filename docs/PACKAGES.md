# SwampPKG v1 — host tools and Live profiles

See [Awakens Applications](APPLICATIONS-43.2.md) for the in-kernel signed SWP subset, catalog, console profiles and end-to-end DEB example. The host staging store below has separate limits and a separate database.

`.swp` is a bounded ZIP_STORED container with exactly `manifest.json`, `signature.ed25519` and `payload/<path>` entries. Manifest is canonical ASCII JSON, signed with Ed25519 over `SwampPKG manifest v1\0` followed by the exact bytes. It identifies a package, exact numeric version, exact dependencies, requested permissions and SHA-256/size for each file. No compression, extra members, symlinks, path traversal, duplicate members or scripts. Max archive 16 MiB, 128 files. There is no package repository or automatic trust discovery; choose the trusted public key out of band. Console permission is metadata, not a grant. No key is bundled.

## Host usage (Linux/WSL)

```sh
python3 tools/swp.py keygen publisher-private.pem publisher-public.pem
mkdir -p demo-payload/bin
cp build/sdk-demo.elf demo-payload/bin/demo
python3 tools/swp.py build sdk-demo 1.0.0 demo-payload publisher-private.pem sdk-demo.swp --console
python3 tools/swp.py verify sdk-demo.swp publisher-public.pem
python3 tools/swp.py install ./local-store publisher-public.pem sdk-demo.swp
python3 tools/swp.py list ./local-store publisher-public.pem
python3 tools/swp.py read ./local-store publisher-public.pem sdk-demo bin/demo exported.elf
python3 tools/swp.py remove ./local-store publisher-public.pem sdk-demo
python3 tools/swp.py rollback ./local-store publisher-public.pem
```

Exact dependency: `--depends base=1.0.0`; pass all required packages to one install transaction. The store holds SHA-256-addressed archives, not extracted trees. A file lock serializes changes. State switches atomically via fsync + rename; dependency closure and cycles are checked before commit. The previous active mapping is retained for one-step rollback/redo. Unreferenced archives are retained (no GC). A lower version is rejected during installation; explicit rollback is allowed. No anti-rollback security against someone controlling the host directory, no key rotation/revocation, transparency, repository or SBOM pipeline yet. Store must be under a trusted, single-user host path. Root and object directories must not be symlinks or group/world writable. Not a hardened multi-user service. No guest filesystem writes, script execution or native package integration.

## Local development tools

Use `python3 tools/swp.py inspect FILE` on the host. Input and expanded TAR data are limited to 16 MiB. The inspector reads PE DLL imports, ELF interpreters and DT_NEEDED, 64-bit Mach-O images and universal slices, RPM header sizes, DEB control fields, Arch package metadata, AppX/MSIX manifests, zipped macOS bundle information and UDIF resource lists. Reported publisher fields come from the file. They are unverified.

Use `python3 tools/swp.py extract FILE INDEX DESTINATION` for one listed archive member, numbered from one. The destination must be new. No archive name chooses a host path. The reader accepts regular ZIP or TAR entries, skips directories and rejects links and unsupported extension records. Compressed TAR support includes gzip, bzip2, xz and optional python-zstandard. The signed SwampPKG store is separate. The foreign reader neither signs nor installs these inputs.

### Windows Installer on the host

Run the following inspection commands with a local input. External cabinets are named explicitly. No file is opened just because the MSI requested it.

    python3 tools/swp.py inspect setup.msi
    python3 tools/swp.py inspect setup.msi --payload
    python3 tools/swp.py inspect setup.msi --cab data.cab
    python3 tools/swp.py extract setup.msi 1 output.bin --cab data.cab

The first command lists database streams. With --payload or --cab, the numbered entries refer to cabinet files. The reader matches cabinet names, File IDs and sizes. It supports flat CFB root streams and bounded, single-volume stored or MSZIP cabinets. Nested storages, transforms, LZX, custom actions, registry changes and installation are outside this reader. The reported manufacturer comes from the database.

The host regression used [LessMSI's external cabinet fixture](https://github.com/activescott/lessmsi/tree/80a04db7172e326afe1c579b999edef38fefbe85/src/Lessmsi.Tests/TestFiles). The reference MSI, CAB and extracted WXS are not part of this source tree.

## Live inspection and export

The in-kernel reader accepts one file per operation. In **RAM files**, select a file and choose **Inspect** or press Enter. Select a member, then **Extract to RAM**. The GUI uses a snapshot of the selected bytes. It refuses to overwrite an existing extracted.bin. Use the shell to choose another output name. Closing the inspector returns to the same file list.

The following commands work entirely in a Live session with the bundled hello ELF. No network connection is required.

    swp inspect /bin/hello
    swp extract /bin/hello 1 hello-code.bin
    ramls

A leading slash selects a path in the mounted read-only EXT4 volume. Otherwise the source comes from RAM. The member number starts at 1. The destination must be a new RAM file. Neither operation runs code, verifies a publisher, grants permissions, writes physical storage or changes an installed package database. RAM contents disappear on reboot.

| Input | Readable content | Current boundary |
| --- | --- | --- |
| Windows PE32 and PE32+ | Raw sections, library or UEFI indicators, machine type | No import resolution, installer execution or Win32 runtime |
| Compound files | First directory sector when the root storage marker is present | The reader never treats a generic compound file as a verified MSI |
| ELF64 | Little-endian load segments and interpreter indicator | An ELF header alone cannot identify Linux ABI compatibility |
| Debian ar | Plain and gzip data.tar regular files, checksums and padding | Three-member Debian 2.0 layout. Unsupported compression exposes the raw data member. No dependencies or maintainer scripts |
| macOS | Little-endian Mach-O 64 segments, XAR compressed table of contents and UDIF resource plist | No application launch, PKG script execution, filesystem or DMG mount |
| ZIP | Stored or Deflate members with CRC checked on export | Single disk, no encryption, data descriptors, ZIP64 or archive comments |

The source limit is 64 KiB for EXT4 and 8 KiB for RAM. The decoded TAR or XAR limit is 64 KiB. Up to 32 regular items can be shown and a single export can contain up to 8192 bytes. For single-member export the archive name is only a display label. The caller supplies the RAM name. A structural match confers no trust. Short, malformed or unsupported inputs can fail inspection. Damaged compressed data or a checksum mismatch can fail export even after a successful listing.

Run `make packages-host-test` to exercise the kernel reader with GNU ld output, dpkg-deb packages, ZIP archives and small synthetic Apple and compound-file fixtures. The VirtualBox test builds fresh PE, Mach-O object and DEB inputs, serves them only on the runner loopback interface and checks the guest through its serial console.

## RAM staging in the local source

The older data-only staging path was exercised on 43.1. Check the current release report for 43.2. It also adds individual streams from flat MSI databases and individual 64-bit Mach-O slices from Universal images. These are inspection and single-export formats. In RAM files choose Inspect, then Unpack folder. The source remains a snapshot until the inspector closes. A folder name is required and must be new. The shell uses the following commands.

    swp stage sample.zip workspace
    swp status
    swp undo workspace

Staging accepts supported ZIP files, plain or gzip DEB data members and regular TAR or gzip TAR archives. Arch packages with .PKGINFO are recognized in these two TAR encodings. The guest does not decode zstd yet. The four Arch metadata names .PKGINFO, .BUILDINFO, .MTREE and .INSTALL use a leading underscore in RAM. The file set is limited to 32 regular entries of at most 8192 bytes each. Canonical RAM paths and capacity limits apply. Empty directories are omitted. No scripts, permissions or archive link semantics are applied.

A failed stage rolls back just the newly created entries. One successful stage retains its input bytes for undo until the next successful stage or the end of the session. Undo compares all bytes and checks the full directory and file set, including additions. Changed or missing files prevent cleanup. These operations are independent of publisher verification, native loaders and system installation.

## Builds 48 and 49

The criteria below are long-term targets. Revision 43.2 introduces an offline fixed catalog and selected direct x86-64 console calls. The full installer and manager acceptance matrix remains open.

**Planned work.** The current host tools above remain available. The signed installer and transaction database are scheduled for Build 47 under the existing command name `swp`. Build 48 introduces direct execution and installation. Build 49 tests the complete user experience and fixes compatibility issues before stabilization.

### First use on a clean installation

Test with a fresh ordinary account, the default desktop, an empty package cache and no developer tools. Use the normal network settings to opt in to connectivity. The default Live profile stays offline. A local package with all required dependencies available locally must also install offline.

1. Open a supported file in Files by double-click or Enter. Run a portable EXE directly. For an installer or package show the publisher, origin, required changes and permissions in one installation view. Request authentication only when the operation needs it. Never silently grant new privileges.
2. Select **Install**. SwampOS must choose the correct manager, check trust, fetch compatible dependencies, and handle paths and runtime selection. The supported sources and their trust settings must be ready on first use. Manual repository edits, environment variables, compatibility profiles, DLL downloads and shell repairs fail this test.
3. Launch the installed program from the menu, search, or **Open** on the completion screen. Test a real task such as opening, editing, saving and reopening a document. Verify file associations, icons, clipboard, keyboard input, paths with spaces and Cyrillic text. Close the program and reopen it after reboot.
4. Update through either the graphical application manager or the original command. Both views must show the same version and owner. Preserve user data, associations and settings. Uninstall through the other interface. Remove obsolete shortcuts and keep user files unless deletion was explicitly selected.
5. Interrupt a download and an installation, reconnect and retry from the same screen. Recover a consistent installed state without user repair commands. With an unsupported program, explain the missing capability before making lasting changes. Show a short remedy, with detailed diagnostics available on request.

### One session for all formats

Files and the shell must dispatch by verified content and executable architecture with no OS mode selector. Handle a portable PE application, an EXE installer and an MSI package as separate cases. Check the Windows Installer database before treating a compound document as MSI. Renaming a file must never select a privileged handler. Reject an unknown format without executing it or modifying the package inventory.

Use the current account and a common authorization decision for per-user and machine-wide changes. Unix-style `su` and `sudo` apply across all supported formats including future macOS workflows. `fa`, `fark` and `Admin-Priv` use that same policy. An ordinary install must not require starting a root shell. A one-command approval ends with the transaction and must not elevate the installed app on subsequent launches.

For acceptance, open a DEB, EXE, MSI and native SWP consecutively from one ordinary session. Repeat from the CLI with no profile changes. Test cancellation, bad credentials, per-user installation, a system-level install, upgrade and rollback. Verify the inventory and the process identity after each operation. These are future integration tests. Live shell elevation alone provides no foreign binary or package support.

### Direct execution in Build 48

Run unmodified x86-64 code as SwampOS processes with per-application SwampGuard permissions. The OS supplies its own loaders and the interfaces used by the tested programs. Exclude Wine, Proton, CPU emulation, another guest OS and delegation to the host from the accepted execution path. A VM may host the entire SwampOS test.

- **Windows.** Implement PE32+ mapping, relocations, imports, thread initialization, exceptions and the required Windows APIs. Test a portable console program, a graphical application and an installer that launches the installed application. Test real MSI installation, repair and removal against Windows Installer metadata. Track MSIX separately. A PE header check is insufficient.
- **Linux.** Implement ELF64 loading, dynamic linking, required system calls, process and file semantics. Install DEB, RPM and Arch packages, resolve their dependencies and run the actual binaries. Exercise both a command-line utility and a graphical application. Track required graphics, fonts and other desktop services per program.
- **Isolation.** Give each ecosystem its own dependency roots, package database and transaction ownership. SwampOS resolves them transparently at launch. Test two packages that require incompatible versions of the same library. Updating or removing either one must leave the other working. Constrain installer scripts and child processes to their granted rights.

### Four package managers required by Build 49

Use the actual upstream manager or a source port that retains its package engine and command behavior. Record the version, source and modifications. A command alias, a parser, a simulated result or a substitute backed only by SwampPKG fails acceptance. The native manager is SwampPKG itself. Preserve its signed SWP format and rollback functionality.

| Manager | Required implementation | Exercise inside SwampOS |
|---|---|---|
| `apt` | Debian APT and dpkg with repository metadata, signatures and dependency handling | `apt update`, `apt search NAME`, `apt install NAME`, `apt upgrade`, `apt remove NAME` |
| `pacman` | Arch pacman and libalpm with signed repositories, dependency resolution and transaction hooks | `pacman -Ss NAME`, `pacman -S NAME`, `pacman -Syu`, `pacman -R NAME` |
| `winget` | Microsoft WinGet client with source access, manifest selection, installed-app inventory and supported Windows installer types | `winget search NAME`, `winget install --id ID -e`, `winget list`, `winget upgrade --id ID -e`, `winget uninstall --id ID -e` |
| `swp` | In-OS SwampPKG with a signed catalog, dependency resolution and atomic rollback | `swp search NAME`, `swp install NAME`, `swp list`, `swp upgrade NAME`, `swp rollback`, `swp remove NAME` |

Replace NAME and ID with recorded real packages. Use normal privilege prompts where required. For each manager, compare syntax, options, exit status, prompts and results with its reference system. Exercise an install with dependencies, a working launch, a real version change, another launch, a reboot and removal. Repeat the lifecycle for RPM files through the graphical installer. Include at least one test against the intended live source per manager in addition to repeatable signed repository fixtures.

Test a bad signature, a missing dependency, insufficient space, offline operation, an interrupted commit and a conflicting package. Reject unsafe changes without corrupting another manager's database. Preserve existing grants on upgrade and request approval for additional permissions. Record the app version, source, architecture, expected result, observed behavior, logs and unsupported features. Keep Build 49 open if any required manager or first-use workflow fails. Publish supported combinations without extrapolating to entire catalogs.

### macOS feasibility study

Evaluate opening an unencrypted DMG in Files as a read-only volume, browsing it, copying a known document, verifying its hash and ejecting the volume. Test the image encoding and contained filesystem independently, starting with HFS+ and assessing APFS separately. Reject damaged images and unsupported encryption cleanly. Opening a disk image must never execute its contents automatically.

Track execution of a Mac application separately. Identify the x86-64 slice in a Mach-O binary, required Darwin interfaces, dynamic libraries and frameworks. Test a command-line binary before attempting a graphical bundle. On this x86-64 target, report ARM64-only software as unsupported for direct execution. Do not count extraction of an app bundle as a launch. This study does not gate the four managers.

### Reference behavior

- [Debian package management tools](https://www.debian.org/doc/manuals/debian-faq/pkgtools)
- [Arch pacman manual](https://man.archlinux.org/man/pacman.8.en)
- [Microsoft WinGet](https://learn.microsoft.com/en-us/windows/package-manager/winget) and [client source](https://github.com/microsoft/winget-cli)
- [Apple disk images](https://support.apple.com/en-euro/guide/mac-help/mchlp1700/mac) and [Mach-O framework binding](https://developer.apple.com/library/archive/documentation/MacOSX/Conceptual/BPFrameworks/Concepts/FrameworkBinding.html)
