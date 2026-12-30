# SWAMP MATRIX // AWAKENS APPLICATIONS

**ITS YOUR SWAMP - ITS YOUR LIFE** · 0.20.0-dev.43.2 · 30 December 2026

[Hybrid UEFI image in ZIP](https://raw.githubusercontent.com/norkxxx/SwampOS/refs/heads/engineering/43-shared-network/downloads/build43.2/SwampOS-0.20.0-dev.43.2-Live.iso.zip) · [Release checks](https://github.com/norkxxx/SwampOS/actions/workflows/desktop-publish.yml) · [Application guide](docs/APPLICATIONS-43.2.md) · [Component sizes](docs/evidence/43.2/Farkuad-Live.iso.report)

Open **Files → Apps** or type `apps`. Install Hello, authorize console access, run it and upgrade to a second signed version. Rollback restores the previous package snapshot and clears runtime grants. The two counter packages show how identical x86-64 code can be delivered in a signed SWP and a Debian package. The processes use the CPU directly with a small set of kernel services.

**Qualification at packaging.** The same ISO passed the QEMU/OVMF DVD and USB tests and the VirtualBox EFI64 guest scenario. [Guest evidence](docs/evidence/43.2/guests/README.md). The matching GitHub Release requires same-image QEMU and VirtualBox evidence. Avoid inferring compatibility with desktop Win32, glibc, macOS frameworks, apt, pacman or winget.

**Boot.** Extract the ISO once, attach it as a virtual DVD and select x64 EFI. Use 1024 MiB RAM, VBoxSVGA with 128 MiB, a PS/2 mouse, Secure Boot off and 3D acceleration off. The menu defaults to Live Desktop after ten seconds. The Live account is **swamp / password**. Run **su** and enter **password** to elevate. Changes are lost at reboot.

| File | Purpose |
| --- | --- |
| SwampOS-0.20.0-dev.43.2-Live.iso | Hybrid DVD and USB image, 45,217,792 bytes |
| SwampOS-0.20.0-dev.43.2-Live.iso.zip | The same ISO compressed with its checksum |
| SwampOS-0.20.0-dev.43.2-Full.zip | Source, kernel, EFI, BIOS image, EXT4, Live ISO, reports and available evidence |
| SwampOS-0.20.0-dev.43.2-Source.zip | Source, examples, tests and build scripts |

**ISO SHA-256** `112e12ab5c0b29b9f10728567f66820024f3960e67e715ef62a9e0226cf67809`

# SWAMP MATRIX // AWAKENS DESKTOP

**ITS YOUR SWAMP - ITS YOUR LIFE** · 28 December 2026

[Download](https://github.com/norkxxx/SwampOS/releases/tag/v0.20.0-dev.43.1) · [Tested source](https://github.com/norkxxx/SwampOS/commit/44095938ca1d1fc7956b2137b247c4cb7424b543) · [QEMU](https://github.com/norkxxx/SwampOS/actions/runs/52332405688) · [VirtualBox](https://github.com/norkxxx/SwampOS/actions/runs/52332405654)

ISO · 45,174,784 bytes · SHA-256 `020eaee5b323175a9731e92189c9e00391b2c3dfbc5cf83921d660dd4196283a`

## Awakens Desktop · 0.20.0-dev.43.1

[Desktop and screenshots](docs/DESKTOP-43.1.md) · [Build evidence](BUILD_STATUS.json) · [Package support](docs/PACKAGES.md) · [Upstream code and licenses](third_party/README.md)

Boot the extracted ISO as an **x64 EFI optical disc**. In VirtualBox select EFI, 1024 MiB RAM, VBoxSVGA with 128 MiB VRAM and a PS/2 mouse. Disable Secure Boot and 3D acceleration. The unsigned image also supports a raw write to a disposable USB drive. Live files and settings are held in memory.

| Live session | Sign in as | Password |
| --- | --- | --- |
| Desktop | **swamp** | password |
| Terminal elevation | Run **su** to switch to **root** | password |

These are public demo credentials. Keep the VM isolated. Press R in the boot menu for display modes. Adjust scaling in Settings → Appearance independently of resolution. Right-click a dock item to pin it. Use Tab to cycle applications and Esc to return to the terminal.

## What changed

* **Workspace** · The dock groups running and pinned instances. The six Settings pages control appearance, panel density, windows, desktop, pins and app defaults.
* **Monitor** · Sort clients, check their PID and recent step counts, then pause, resume or end a client. Step counts measure cooperative work.
* **Files** · Browse RAM directories, duplicate, rename, open associated documents, move files to a four-entry Trash and restore without overwriting newer files.
* **Editor** · Four RAM tabs of 8192 bytes each, search and replace, syntax dictionaries, clipboard and six undo levels per tab. Upstream components include PowerEditor and Scintilla. Windows plug-ins are unavailable.
* **Calculator** · Standard arithmetic, fixed-point scientific functions, selectable bit widths and base conversion. Large whole-number operations have a checked integer path.
* **Paint** · T toggles Studio with three layers, shape previews, undo and redo. Save a project or exchange a 96 × 48 indexed 4-bit BMP. Quick canvas remains available for existing clients.
* **Packages** · Inspect PE, ELF, Mach-O and supported containers. Run `swp stage sample.deb demo`, `swp status` and `swp undo demo` with a compatible RAM package. Undo refuses a modified tree. The Python host tool adds metadata and cabinet readers.
* **Boot** · Larger BIOS payload window and pinned desktop scene allocation. The release medium remains the unsigned hybrid UEFI ISO.

## Scope

Direct Win32, Linux and macOS execution, native package managers, disk installation and physical-device qualification remain open. The [test report](TEST-REPORT.md) separates host and guest checks. The [roadmap](ROADMAP.md) tracks milestones 44–50.

## Git handoff

```sh
git fetch origin engineering/43-shared-network --tags
git switch -c desktop-work v0.20.0-dev.43.1
git show --stat 44095938ca1d1fc7956b2137b247c4cb7424b543
git status --short
# After your own edits
git add -p
git diff --cached --check
git commit -m "Continue Awakens Desktop"
```

---

# THE SWAMP AWAKENS · Build 42

**SWAMP MATRIX // 0.20.0-dev.42**
`ITS YOUR SWAMP - ITS YOUR LIFE`

## Build 42 · Application sockets

Two ring-3 ELF clients can exchange messages with approved IPv4 services. SwampGuard sets a per-application network ceiling. SwampWall pins the protocol, IP address and port for the current mount. Dropping a permission cancels the affected request and discards its pending reply. The other process keeps its own descriptors and address space.

[Hybrid ISO (ZIP)](https://raw.githubusercontent.com/norkxxx/SwampOS/main/downloads/build42/SwampOS-Awakens-dev42-Live.iso.zip) · [Ready-to-open VirtualBox VM](https://raw.githubusercontent.com/norkxxx/SwampOS/main/downloads/build42/SwampOS-Build42-VirtualBox.zip) · [Full archive](https://raw.githubusercontent.com/norkxxx/SwampOS/main/downloads/build42/SwampOS-v0.20.0-dev-build42.zip) · [Checksums](https://github.com/norkxxx/SwampOS/blob/main/downloads/build42/SwampOS-build42-SHA256SUMS.txt)

Run `make network-desktop` on Linux with QEMU, OVMF, GTK and user namespaces. In the SwampOS terminal enter the following commands. The test namespace contains only loopback. The QEMU host gateway reaches two echo services on port 7.

```text
net-allow /bin/net-udp udp 10.0.2.2 7
net-allow /bin/net-tcp tcp 10.0.2.2 7
net-run /bin/net-udp hello-udp
net-run /bin/net-tcp hello-tcp
net-status
```

Repeat `net-status` after the TCP close interval to see both replies. Run `net-revoke /bin/net-tcp` to remove one endpoint. Open GUARD, press **P**, select an application with **J/K**, toggle **6 NETWORK** and apply with **A**. A ceiling permits a later grant. Only `net-allow` chooses the destination.

The ordinary Live and VirtualBox profiles keep network hardware inactive. [Socket ABI, limits and tests](docs/SOCKETS.md)


Hybrid UEFI ISO SHA-256
`7276894552ef63a1a669865b3f8e663d38f242642688bf2f28aec51d407ad787`

## Build 41 · Native IPv4 network client

SwampKernel obtains a DHCPv4 lease, resolves an on-link neighbor or gateway with ARP, queries DNS and exchanges data over UDP or TCP. A fresh terminal transaction owns the VM NIC until completion or timeout.

Run `make network-desktop` on Linux and enter `net-tcp 10.0.2.2 hello-swamp` in Terminal. This exercises the native client against a Linux loopback socket. [Network profiles and commands](docs/NETWORK.md)

## Build 40 · Two native Paint clients

Paint runs two ring-3 ELF applications side by side. Each owns a separate address space, register frame, process ID and pixel buffer. The desktop gives each live client one slice per update. Revoking GUI access from either executable stops that process before its next slice. Detaching the executable volume stops both.

From Terminal, press Tab seven times to focus Paint. Press Shift+G for the color demo and Shift+B for Wave. The first client uses the full canvas. Starting the second splits it into two panes. Shift+X stops both. Esc returns to Terminal. Use `gui-status` to inspect the separate frame counters, or `guard-set /bin/gui-wave 0` to revoke Wave. After `guard-reset /bin/gui-wave`, launch it again with Shift+B.

The desktop supports two fixed GUI slots. Policy edits last for the current boot. Authenticated policy storage, arbitrary application windows and physical display validation remain open.

## Build 39 · SwampGuard live revocation

A running ring-3 Paint client keeps rendering when another application's ceiling changes. Revoking its own GUI capability stops it before its next slice. Restoring permission allows a new launch. Unmounting the executable volume also stops the old client, including a remount of the same EXT4 UUID.

In the Live desktop, press Tab seven times from Terminal to open Paint, then press Shift+G to launch the native demo. Press Esc to return to Terminal. Run `gui-status` to see the last client state and its published frame count. A completed demo reports `completed frames=24`. To revoke GUI access, run `guard-set /bin/gui-demo 0`. Restore the launch ceiling with `guard-reset /bin/gui-demo` before starting a new client.

The session policy lives in RAM. Authenticated policy storage and concurrent GUI clients remain open. The existing synchronous process paths retain their launch-time checks.

Boot the hybrid UEFI ISO to use the ordinary RAM-backed desktop. Launch the storage profile to mount a disposable disk and preserve `/persist/note` across boots. Both native transports passed cold-boot, torn-record and write-denial checks in QEMU/OVMF. The cumulative ZIP contains the sources, historical logs, ISO and lab images.

## Build 38 · Persistent storage

SwampKernel can preserve a note across guest shutdowns on an emulated AHCI disk or NVMe namespace. Mount the disposable volume explicitly, then use the same shell path with either controller. The Live root stays in RAM.

```sh
make live-storage-desktop                         # Linux/QEMU GTK, NVMe
make live-storage-desktop STORAGE_CONTROLLER=ahci # independent AHCI image
make live-storage-runtime                         # headless persistence and recovery tests
```

In SwampOS, enter `persist-mount`, `write /persist/note hello swamp`, then `cat /persist/note`. Close QEMU, repeat the same launch command, mount again and read the file. Each interactive profile keeps its own 4 MiB image under `build/`. [Storage format and limits](docs/PERSISTENCE.md)

## Commit from the integrated checkout

```sh
git switch -c engineering/42-app-sockets
git add -u
git add -- kernel include userspace tests docs downloads/build42
python3 scripts/check-git-index.py
git commit -m "Connect per-process network descriptors to SwampGuard and SwampWall"
git push -u origin HEAD
```

## Git handoff

Run these commands from a development checkout to record follow-up changes.

```sh
git switch engineering/43-shared-network
git status --short
git add -p
git diff --cached --check
git commit -m "Validate the Live application catalog and x64 console profiles"
git push origin HEAD:engineering/43-shared-network
```
