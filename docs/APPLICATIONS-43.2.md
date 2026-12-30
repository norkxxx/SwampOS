# Awakens Applications • Live guide

**SwampOS 0.20.0-dev.43.2** · x86-64 · single-seat, RAM only

Open **Files → Apps** or enter `apps` in Terminal. The catalog reads the packaged files from the Live EXT4 volume. Select a row and choose **Verify** to check its signature and payload. Choose **Install**, then **Confirm** to add it with the shared base package. To change the package set, sign in as **swamp**, run `su` and enter the public Live password `password`. Use `exit` to return to the ordinary session. A single `sudo swp add hello` also works through the existing elevation path.

The **Run** button displays the exit code. Output goes to Terminal. **Grant I/O** allows console output for that installed version. The bundled programs deliberately exit with code 13 if they cannot print. **Revoke** takes the grant away. Use **Update** on Hello to switch the code and reset its grant. **Rollback** restores the entire preceding package set, clearing all grants. Closing Files preserves the installed set until reboot.

| In the catalog | Action |
| --- | --- |
| Up, Down or K, J | Select a row |
| V or Enter | Verify, or accept the visible confirmation with Enter |
| I, U, D | Install, update or remove |
| G, R | Toggle the console grant or run the program |
| B, Esc | Request a rollback, cancel a confirmation or return to Files |

## A first transaction

Start in an empty Live session. Use `su` before changing the package set. `swp plan` checks an entire proposed transaction without committing it. Raw installation accepts files in any order and validates all exact dependencies together. The built-in `add` command knows how to include the catalog's base dependency.

```text
swp catalog
swp verify /pkg/hello.swp
swp plan /pkg/hello.swp /pkg/base.swp
swp add hello
swp list
swp run hello
swp grant hello console
swp run hello
swp upgrade hello
swp grant hello console
swp run hello
swp rollback
swp show hello
swp export base share/readme.txt readme.txt
ramcat readme.txt
```

The two Hello versions call the SwampOS ABI directly. The first prints `VAULT_APP_HELLO`, the second prints `SWAMP_SDK_HELLO`. Removal of the base alone fails while another installed package needs it. Run `swp remove hello base` to remove both together when they are the only installed packages. A fresh commit replaces the single undo point. Failed plans, failed commits and a grant change leave that undo point intact.

## Try the same CPU with three calling conventions

The following commands assume that base is installed. Use `swp add linux`, `swp add win` or `swp add mac` to install one app with its dependencies on a fresh system.

```text
swp install /pkg/linux.swp /pkg/win.swp /pkg/mac.swp
swp grant linux console
swp grant win console
swp grant mac console
exit
swp run linux one two
swp run win
swp run mac
```

Raw `swp exec FILE [ARG...]` runs a supported foreign executable with output disabled. `sudo swp exec-console /pkg/win.exe` authorizes output for one invocation. This path rejects native SwampOS executables. Existing SwampGuard policy remains in effect for native launches from the volume. An absolute package source names a file in the mounted EXT4 volume. A relative source names an existing RAM file. No code runs during verification, installation, unpacking or export.

| Profile | Implemented surface | Deliberate limits |
| --- | --- | --- |
| SwampOS | Signed `bin/<name>` using the native user image loader | Console grant only, no supplied arguments |
| Linux x86-64 | Static ET_EXEC, argv, minimal auxv, read, write, writev, exit, exit_group, process and user IDs | No PT_INTERP, dynamic linker, TLS or general libc |
| Windows x64 | PE32+ console at preferred base, import binding for eight KERNEL32 functions, shadow space, ANSI command line | No DLL loader, ordinal imports, GUI, services, MSI engine or CLR |
| Darwin x86-64 | Static thin MH_EXECUTE with LC_UNIXTHREAD, UNIX read, write, writev, exit and identity calls | SDK-free fixture, no dyld, Objective-C frameworks, Apple Silicon, application bundles or mounted DMGs |

Supported PE imports are ExitProcess, GetStdHandle, ReadFile, WriteFile, WriteConsoleA, GetCommandLineA, GetLastError and GetCurrentProcessId. A final `<RAMFILE` argument binds a read-only input snapshot for one call. Omitting it gives end of file. The console supports synchronous output to standard output and standard error. No program receives writable disk, network, raw kernel pointers or administrator capabilities. Only the calling convention and supported OS services are supplied by SwampOS. The instructions execute on the x86-64 CPU in user mode.

## Count an actual document

Start from an empty session and use `su` before these commands. The counter treats ASCII whitespace as a word separator. Try an existing RAM text file in place of signed.txt.

```text
swp search cou
swp install count
swp grant count console
swp export base share/readme.txt signed.txt
swp run count <signed.txt
swp stage /pkg/count.deb wc
swp exec-console wc/usr/bin/count <signed.txt
swp undo wc
```

Both invocations should print `Count 1 5 31`. The signed path loads from the installed set. The other path extracts a gzip-compressed Debian archive with a regular ELF executable, then launches that file explicitly. Undo removes the unchanged extraction. No Debian package database is modified and no maintainer scripts are invoked.

`swp search` matches catalog name prefixes. `swp install NAME` is the same operation as `swp add NAME` for built-in names. To supply several files with their dependencies, specify explicit paths to the containers. The console splits arguments at spaces. There is no general shell expansion.

## Resource model

* The package set holds eight entries with one prior generation and one transaction workspace. The kernel allocates the store on demand from pinned RAM. The limit is 64 KiB per container, 8 KiB per signed manifest, 30 payload members and seven exact dependencies. The existing RAM file limit is 8 KiB, so use the volume for larger inputs.
* Version numbers are three decimal components. Updating an installed package requires a strictly higher version. A pinned dependency cannot be removed or replaced if an unchanged dependent would break.
* Each foreign process receives fresh zeroed frames. The low 4 MiB are supervisor-only. Program mappings and a guarded 64 KiB stack share a 128-page budget. Writable executable pages and page collisions are rejected. Imported functions use a small read-only executable gate. Kernel service arguments are copied through the page list after switching back to the kernel address space.
* A foreground call ends after at most 512 returns to the kernel or 100 timer ticks. A single write is limited to 4 KiB and a run to 8 KiB of sanitized console text. The synchronous dispatcher can report busy while cooperative GUI or network clients are active. Stop them in Monitor before retrying.
* `swp exec /pkg/fault.elf` deliberately tests stack execution denial. `swp exec /pkg/spin.elf` tests the timer budget. Both are isolated regression samples. The shell should remain usable afterward.

## Building your own catalog

The checked-in examples include assembly sources, prebuilt programs, seven signed packages, the public key and the matching kernel header. Ordinary builds never regenerate trust or require a signing secret. The demo signing key was ephemeral. Additional packages must be signed by a key that the running image trusts.

```sh
make build/hello.elf build/sdk-demo.elf
python3 -B tools/live_catalog.py
make depot-host-test foreign-host-test workspace-controls-test
```

To create a separate development image with your own trust root, run `python3 -B tools/live_catalog.py --sign /outside/repo/ed25519.pem` with an encrypted Ed25519 private key. This explicitly replaces the catalog and public header in your checkout. Rebuild the kernel and volume together with `make live`. Use `tools/swp.py` to build compatible SWP v1 containers with the same key. The kernel accepts a narrower canonical subset than the host packager. Check the signature with `swp verify` inside the guest.

The older `swp inspect`, `extract`, `stage`, `status` and `undo` commands retain their independent RAM file workflow. Native apt, pacman and winget, foreign installer actions, persistent installs and general desktop application compatibility are still open.


## Rebuild the distribution image

The standard `make live` route uses Clang, LLD and libext2fs. This delivery also has an independent GNU build for a Linux x86-64 host with GCC, G++, GNU binutils with i386pep, Make, Python 3, python3-cryptography and dpkg-deb. Run `python3 -B scripts/build-gnu-live.py`. The resulting image is `build/gnu-live/build/Farkuad-Live.iso`. A different compiler can change the binary and digest. Use `python3 -B scripts/package-applications.py --stage /tmp/swamp-test` in the Git checkout to reconstruct the distributed media from the two pinned ZIPs. Use a fresh destination.

The public repository is the distribution source. Current engineering evidence lives in [BUILD_STATUS.json](../BUILD_STATUS.json). The host-rendered screenshot demonstrates layout only.
