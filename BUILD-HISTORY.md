# Development history (condensed, not a chat transcript)

## Awakens Applications · 0.20.0-dev.43.2 · 30 December 2026

Integrated signed Live applications and three x86-64 console profiles. Two local GNU builds produced the same 45,217,792-byte Hybrid UEFI ISO. The same ISO passed the QEMU/OVMF DVD and USB tests and the VirtualBox EFI64 guest scenario. [Guest evidence](docs/evidence/43.2/guests/README.md).

## Desktop revision 43.1 · 28 December 2026

[Source 44095938](https://github.com/norkxxx/SwampOS/commit/44095938ca1d1fc7956b2137b247c4cb7424b543) passed [the build and QEMU suites](https://github.com/norkxxx/SwampOS/actions/runs/52332405688) and [the VirtualBox guest checks](https://github.com/norkxxx/SwampOS/actions/runs/52332405654). Both runners produced the same ISO digest. The [engineering prerelease](https://github.com/norkxxx/SwampOS/releases/tag/v0.20.0-dev.43.1) includes corresponding source, upstream notices, the Live image and test evidence.

The desktop now has compact configurable panels, context menus, process controls with stable PIDs, RAM file management, an editor with four tabs, three calculator modes and layered Paint Studio. The guest package reader can stage supported archives and undo unchanged files. Foreign application execution and native package managers remain open.

Early releases: 0.1 Genesis, 0.2 Onion, 0.3 Deep Onion, 0.4 Donkey, 0.5 SwampBox, 0.6 Vault, 0.7 SwampBoot, 0.8 Hardware Awakening, 0.9 Connectivity, 0.10 Ecosystem, 0.11 Integration, 0.12 Overlord, 0.13 Farkuad (including ISO revision), 0.13.1 Farkuad Take Control (user-confirmed VirtualBox fallback).

Build 01–42 are cumulative development checkpoints for target 0.20.0, not separate public versions. For exact implementation and evidence read existing HANDOFF.md, FEATURES.md, CHANGELOG.md, RELEASE.md, TEST-REPORT.md and build/logs. Past host PASS does not establish guest or physical PASS.

| Build | Focus |
|---|---|
| 01 | Window Manager |
| 02 | Writable RAMFS |
| 03 | Kernel Expansion & Terminal |
| 04 | Desktop Applications |
| 05 | Hierarchical RAMFS |
| 06 | Native GUI Client |
| 07 | Hardware Groundwork |
| 08 | SwampFS Expansion |
| 09 | ATA Storage Driver |
| 10 | Onion Resource Security |
| 11 | Native Resource Streaming |
| 12 | SwampGuard Security |
| 13 | SwampGuard Policy Editor |
| 14 | Asynchronous Native GUI |
| 15 | Volume Identity & SwampGuard |
| 16 | xHCI Ring Transport |
| 17 | xHCI Controller Lifecycle |
| 18 | USB Device Enumeration |
| 19 | xHCI EP0 Control Transfers |
| 20 | Integrated USB EP0 Transport |
| 21 | Device Context & Slot Lifecycle |
| 22 | USB2 Root Port Management |
| 23 | xHCI Interrupt Endpoint Contexts |
| 24 | xHCI Interrupt Transfer Ring |
| 25 | Nonblocking HID Transport |
| 26 | Full-Speed EP0 Support |
| 27 | Integrated USB2 HID Session |
| 28 | Pinned DMA Memory |
| 29 | PCI BAR & UC MMIO |
| 30 | BIOS/OS Firmware Ownership |
| 31 | Dynamic Live Image & Build System |
| 32 | Runtime xHCI PCI Discovery |
| 33 | UEFI PCI Resource Handoff |
| 34 | Read-only xHCI Capability Probe |
| 35 | Intel VT-d / DMAR Inventory |
| 36 | Retained desktop, cursor damage and guest input validation |
| 37 | Native USB keyboard and mouse with per-device VT-d translation on Q35 |
| 38 | AHCI and NVMe, persistent note and cold-boot recovery |
| 39 | Per-application GUI revocation, volume detach and frame-count diagnostics |
| 40 | Two independently scheduled Paint clients and per-process GUI revocation |
| 41 | DHCPv4, neighbor and gateway routing, DNS, UDP and TCP echo over native VirtIO |
| 42 | Two ring-3 network clients, endpoint grants, mount-scoped revocation and shell status |

Build 31 archive packaging was corrected to restore missing historical logs. Build 42 is the current source checkpoint. The Build 35 migration materials remain the historical baseline.
