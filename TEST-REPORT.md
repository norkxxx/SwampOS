# Awakens Applications · 0.20.0-dev.43.2

**At packaging.** The same ISO passed the QEMU/OVMF DVD and USB tests and the VirtualBox EFI64 guest scenario. [Guest evidence](docs/evidence/43.2/guests/README.md). [Follow exact-media tests](https://github.com/norkxxx/SwampOS/actions/workflows/desktop-publish.yml).

| Layer | Evidence |
| --- | --- |
| Local toolchain | Linux x86-64, GCC 14, GNU ld 2.44, GNU make and Python. Two cleanly separated GNU builds gave SHA-256 `112e12ab5c0b29b9f10728567f66820024f3960e67e715ef62a9e0226cf67809`. |
| Requalification | The [first GNU image](https://github.com/norkxxx/SwampOS/actions/runs/52802135687) booted on VirtualBox but exceeded the host deadline on the CPU loop. The [standard build](https://github.com/norkxxx/SwampOS/actions/runs/52828612125) passed. The new image uses a single shared deadline across dispatches and returns directly from timer interrupts inside the budget. |
| Volume | Byte-identical EXT4 writer output against the previous libext2fs image when given the same program bytes. Actual catalog read through the kernel EXT4 driver. Seven package signatures and payloads verified. |
| Transactions | Six SWP host tests under UBSan including tampering, dependencies, cycle and capacity failures, updates, permission reset, rollback and stored-data damage. |
| Executable profiles | 3,072 malformed and truncated image cases, plus permission, copy, stack, import and syscall response checks. These tests do not enter a guest CPU context. |
| DEB | dpkg-deb built the input. The extracted Linux utility ran on the development host over nine inputs from 0 to 8,192 bytes. Guest staging code extracted the same bytes in a host test and undid the extraction. |
| Desktop | Host controls, keyboard and pointer selection, confirmation, app authorization and compositor regressions. The catalog image in the guide is a host rendering. |
| Guard and BIOS | SwampGuard tests used the generated GNU volume. 100,000 capability-boundary cases, revocation and GUI policy checks passed. Static BIOS DAP and ELF geometry checks passed. |
| Boot structure | Both boot files extracted from the hybrid ISO match the EFI application. The EFI contains the new kernel and EXT4 image. The ISO reconstructed from the EFI is byte identical. |
| VM tests | Confirmed console denial, successful exits, rollback, redirected input, stack NX, timer budget and shell recovery in OVMF and VirtualBox. The first stopwatch in VirtualBox measured 1.548 seconds including serial input. |

The earlier reports below apply only to their listed revisions. The Live demo remains volatile. No real-device, persistent-install or general binary-compatibility claim.

# Awakens Desktop · 0.20.0-dev.43.1

[Qualified source](https://github.com/norkxxx/SwampOS/commit/44095938ca1d1fc7956b2137b247c4cb7424b543) · [Build and QEMU](https://github.com/norkxxx/SwampOS/actions/runs/52332405688) · [VirtualBox](https://github.com/norkxxx/SwampOS/actions/runs/52332405654)

| Gate | Evidence |
| --- | --- |
| Host | C and C++ kernel link, BIOS staging, menus, session, package formats, display controls, compositor reference frames, calculator, editor, files and Studio tests |
| QEMU and OVMF | BIOS, x64 UEFI optical and USB, Full HD scale and themes, PS/2, USB input, isolated network checks and disposable storage guests |
| VirtualBox | EFI64 DVD, 1024 MiB, 128 MiB VBoxSVGA, login, su, UI scale, lock, HTTP downloads, PE and Mach-O inspection and DEB extraction |
| RAM transaction | Unpack a DEB, reject collisions, undo unchanged data and refuse rollback after an edit |
| Paint | Lowercase t opens Studio. The guest saved studio.swpaint. The host also tested uppercase T, shape drawing, undo and indexed BMP exchange. |
| Image | Hybrid MBR, El Torito, both embedded EFI paths, exact ISO reconstruction, matching VirtualBox digest |

The full archive contains logs under `build/logs`, guest captures under `build/virtualbox` and the component-size report `build/Farkuad-Live.iso.report`. [Machine-readable status](BUILD_STATUS.json) lists commands and checks.

For QEMU Live network checks use the OVMF 2025.11 firmware profile from [the CI setup](scripts/ci-net-firmware.sh). The Ubuntu 24.04 system firmware was used for general Live boot and display checks. See [known limitations](KNOWN-BUGS.md) for the older VirtIO handoff issue.

The package checks exercise inspection and extraction. Direct Win32, Linux and macOS execution, unattended installs, native upstream managers and real hardware were outside this qualification.

# Build 42 · Ring-3 socket acceptance

Linux with GCC, Clang/LLD 19, QEMU 10.0.13 and OVMF. Each command below exited 0. The archive retains the console logs under `build/logs/`.

| Gate | Observation |
|---|---|
| `make socket-check` | Host ABI, range checks, binary payload, 10,000 stale handles, two owners. The BIOS guest ran both real ELF clients against Linux loopback sockets. |
| `make socket-live-runtime` | Live DVD, different server replies, default denial, two concurrent processes, active and queued cancellation, capacity rejection, regrant and same-volume remount. |
| `make network-live-client-runtime` | No emitted packet in the default profile, including a ring-3 send attempt. Explicit Q35 profile passed lease, routing, DNS, UDP and TCP checks. |
| `make network-check` and `make network-interop` | Legacy echo commands, TCP retry and wrap, malformed inputs and a real libslirp peer. |
| `make live-runtime` and `make live-optical-runtime` | USB and optical desktop, PS/2 cursor, drag and resize, two independent Paint clients and 288 final framebuffer cells. |
| `make test` | Host regression suite including SwampGuard graphical revocation and native EXT4 staging. |
| `make -n build/SwampOS.img build/vault.ext4 live` | All three outputs up to date. |

The initial host regression caught an outdated EXT4 fixture and an extra Paint color key. Both were corrected before final image acceptance. Four protected boot artifacts matched Build 41 byte for byte. The VirtualBox profile is tested separately in CI. The physical NIC, physical USB boot and Windows-host input remain open.

# Build 41 · Kernel IPv4 network transactions

The tested hybrid UEFI ISO contains 44,988,416 bytes. SHA-256 `f6af72e0448c1b833bde4c3e07d556e0ca26ea61e6ae18483cd5eec0c07e8f6d`.

| Environment | Acceptance evidence |
|---|---|
| Host | Hostname bounds, packet truncation, duplicate DHCP options, peer and DNS owner matching, invalid compression, lease expiry and bounded retransmission. Existing connectivity and UEFI handoff suites passed. |
| BIOS and Q35/OVMF Live | Guest acquired leases on two subnets, resolved on-link and routed destinations, verified UDP payloads and completed TCP transfers. The peer dropped an ACK, constrained the send window, reordered and overlapped segments, wrapped sequence numbers, replayed FIN and reset a connection. |
| Default Live profile | Denied NIC activation and emitted no Ethernet frame during the check. |
| Independent TCP peer | QEMU libslirp supplied DHCP and ARP. A Linux process in a loopback-only network namespace received and echoed the original byte sequence. |
| Incremental build | A no-change BIOS target invoked no compiler, linker or image tool. |

The first interoperability attempt used a libslirp guest-forward alias whose inbound Ethernet address differed from its ARP reply. The final interoperability profile uses a direct Linux socket on the virtual gateway and retains peer checks. CI and local acceptance use actual VM boots. Physical NICs and VirtualBox are outside this milestone.

See BUILD_STATUS.json for commands and logs.

# Build 40 verification

The hybrid UEFI ISO is 44,980,224 bytes. SHA-256 `98a7035301e5895f7c11451f9ed6d5db62d966d265126562f87c66d39b49f39b`.

| Gate | Result |
|---|---|
| Native build and host suite | `make -j8 all`, `make -j8 test` and `make checksums` passed. Host exercises cover separate process IDs, page roots and register frames, failed allocation of the second client, selective teardown and 2,000 single-client lifecycles. |
| USB and optical Live boot | QEMU/OVMF booted the ISO both ways. The desktop launched both applications. Removing either grant stopped its client while the other completed. Remounting stopped both. A new pair published 24 and 48 frames. |
| Display | Both runs checked the RGB value of every cell in the final 24 × 12 split canvas. The screenshot was captured from the guest using QMP. |
| Scope | Two guest CPU contexts scheduled on one core. Physical systems and VirtualBox remain untested for this checkpoint. |

The BIOS, locked boot manager, kernel, storage, network and GUI lab guests passed. AHCI and NVMe passed fourteen persistence and refusal scenarios. Six USB input profiles, IOMMU inventory, classic desktop and serial recovery also passed.

The initial CI test typed the revoke command after launch. On a slower terminal, the 24-frame client could exit first. The regression test now submits a staged terminal command immediately after the launch. Both boot paths and the original CI-built optical image passed the updated guest test.

Local transcripts use the `build/logs/build40-` prefix.

## Build 39 verification (historical)

The GitHub downloads were rebuilt from the same sources on an Ubuntu runner. The public ISO SHA-256 is `ab80fd88fdee08fa2e37f4a0ceb0f095957f332156e87338a876b75bdf297e5d`. The runner booted this artifact as USB and optical media and verified both release ZIPs. The four protected Farkuad components in the cumulative ZIP match Build 38 r1. The values below identify the local development build.

Hybrid UEFI Live ISO, 44,980,224 bytes, SHA-256 `ee27999ecef9396f1819cd329eed4328b79ad740dab7949b9c4b686a54ab7880`.

| Gate | Observed result |
|---|---|
| `make -j8 all`, `make -j8 test`, `make checksums` | Clean image build and full host suite passed. The host storage test verifies an unrelated edit, removal of a ceiling, revoke/regrant within one slice, same-volume remount and zero writes into the cancelled frame buffer. |
| QEMU 10.0, USB media | Started Paint through the desktop keyboard path. The native ring-3 client completed 24 frames across a second app's edit, stopped after its own permission was withdrawn, then completed another 24 frames after relaunch. |
| QEMU 10.2, optical media | Repeated the same sequence on the Ubuntu OVMF profile. Guest navigation, pointer damage, drag and resize passed on both boot paths. |

The BIOS, locked UEFI manager, kernel, storage, isolated network and GUI lab boot tests also passed. AHCI and NVMe passed all 14 persistence and refusal scenarios on disposable disk images. Six USB input profiles and the Live IOMMU inventory profile also passed.

Command output and serial transcripts are in `build/logs/build39-*`. Physical hardware and VirtualBox were not tested for this build.

## Build 38 revision 1 verification (historical)

The x64 hybrid UEFI Live ISO contains 44,980,224 bytes. SHA-256 `2558f4083259eada94a59bf9a7243f62888f2b2cc021987a193854ad53dc641d`. Component sizes are in `build/Farkuad-Live.iso.report`.

| Gate | Evidence |
|---|---|
| AHCI and NVMe | Seven Q35/OVMF boots per transport on 4 MiB images. Two successive writes, abrupt VM termination, cold boot, unmount/remount and exact payload checks passed. |
| Torn latest record | Host damaged 80 bytes after shutdown. Both guests selected the preceding valid generation and committed a replacement. The host checked all 4 MiB. |
| Refusal and isolation | Missing opt-in, absent VT-d, wrong serial and wrong label each prevented writes. All eight images matched the originals byte for byte. |
| Host failures | Rejected equal generations, wrap, invalid length and characters. Injected write, flush and readback errors each required a remount. |
| Regression | Aggregate host tests, optical and USB-media Live boots, locked UEFI manager and paired xHCI input passed. |
| Packaging | Retained historical archive paths and logs. Protected EFI and GPT hashes matched Build 37. The extracted component and deliverable SHA-256 manifests matched. |

Revision 1 adds host coverage for a 1,024-entry VirtIO split ring. The guest exchanged ARP and ICMP packets over an isolated QEMU link, then shut the device down. The BIOS shell, UEFI kernel lab, protected manager, storage lab, GUI framebuffer, Live desktop and USB pair also passed locally. The independent KernelLab GPT guest booted with 256 MiB on Ubuntu QEMU 10.2.1 and OVMF 2025.11. All fourteen storage boots, the USB input pair and the IOMMU probe passed on the Ubuntu packages with the versioned pc-q35-8.2 machine and 128 MiB. Revision 1 logs use the prefix `build/logs/build38-r1-`. The original Build 38 logs remain in the archive. The automated tests used headless QEMU. Physical hardware, VirtualBox storage and the GTK storage launcher window were not tested.

## Commit from the integrated checkout

```sh
git switch -c build/38-persistent-storage
git add -u
git add -- kernel tests docs/PERSISTENCE.md
python3 scripts/check-git-index.py && git commit -m "storage: persist a guest file through AHCI and NVMe"
```

---

## Build 37 verification (historical)

Clean source build on Debian with GCC 14.2, Clang/LLD 19.1.7 and QEMU 10.0.13 / OVMF. The Live ISO SHA-256 is `d480878ebf9de1b3400407a4bb15d7a3142412d984fd0bfffebeee6e1942594a`. The size is 44,972,032 bytes. The component report is in `build/Farkuad-Live.iso.report`.

| Command / profile | Result | Observed behaviour |
|---|---|---|
| `make -j4 all` in an empty build directory | 0 | Kernel, EFI applications, lab images and the hybrid ISO were generated |
| `make -j4 test` | 0 | Full host regression, including USB rings, MMIO isolation, renderer, parser and image checks |
| `make live-usb-input-runtime` — pair | 0 | Keyboard typed version, USB Tab opened Notes, USB mouse moved the cursor and dragged/resized the window, USB Esc restored Terminal |
| Keyboard-only and mouse-only profiles | 0 | Each device worked independently on the same Live ISO |
| No VT-d, missing opt-in, three connected devices | 0 | Three explicit activation refusals, shell remained available |
| `make live-runtime live-optical-runtime` | 0 | USB-media and optical boot with the existing PS/2 desktop, native ELF, read-only storage checks |
| `make live-classic-runtime live-recovery-runtime` | 0 | Classic desktop and serial recovery |
| `make live-iommu-runtime uefi-runtime` | 0 | Read-only firmware inventory and the separate locked SwampLogin boot chain |
| `make checksums` / `sha256sum -c` | 0 | Bundle and image manifests matched |

## Guest evidence

Q35 used 128 MiB, optical boot, i8042 disabled, and one xHCI controller. The test injected events through QEMU, observed the shell response and compared guest pixels at 1280 × 800. Notes moved by 24 × 16 logical pixels and its resize grip shifted by 36 × 20. Each motion frame matched a pointer-free background composited with the expected cursor.

The monitor read the VT-d translation status and guest-physical table entries. The xHCI BDF was the only present requester. With both devices, seven sparse windows contained twelve distinct pinned pages. Every other leaf and the table pages were outside the DMA domain. Each positive profile halted and restarted the driver, verified an empty root after revocation, then unplugged a device and observed session teardown.

The physical input path and VirtualBox graphics still require a separate run. The local GTK frontend requires a graphical QEMU installation. Automated guest framebuffer tests used QEMU's headless display. A separate desktop-window smoke test could not start an X11 display in this environment because the X server could not create its local listening sockets.

## Commit from the integrated checkout

```sh
git switch -c dev/build-37-usb-input
git lfs install --local
git add -A -- .
git add -f -- build/logs
python3 scripts/check-git-index.py && git commit -m "usb: drive keyboard and mouse through a VT-d isolated xHCI controller"
git lfs fsck
```

## Commit from the integrated checkout

```sh
git switch -c build/38-persistent-storage
git add -u
git add -- kernel tests docs/PERSISTENCE.md
python3 scripts/check-git-index.py && git commit -m "storage: persist a guest file through AHCI and NVMe"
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
