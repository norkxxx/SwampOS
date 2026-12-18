# SwampOS roadmap — proposed engineering milestones

Do not treat numbers as estimates of guaranteed completion. The user requested fewer, larger builds, real implementation and no intermediate confirmations. Keep the target 0.20.0 until its acceptance gates are met. Adjust build numbers as required; no artificial caps.

| Proposed checkpoint | Integrated work | Acceptance direction |
|---|---|---|
| 36 | Retained desktop, damage tracking and cursor composition | Host pixel comparisons and QEMU/OVMF PS/2 input passed. VirtualBox and physical display confirmation remain open. |
| 37 | xHCI, dual USB input and VT-d | Q35 guest keyboard/mouse, table inspection, revocation and disconnect passed. Physical platform qualification remains open. |
| 38 | AHCI/NVMe, persistent storage, VFS | Two native Q35 transports passed explicit mount, alternating commits, cold boot, corrupt-record recovery and refusal tests. General file allocation and hardware qualification remain open. |
| 39 | SwampGuard, sandbox, processes, Ring 3 | Per-app GUI revocation and executable-volume detach covered by Build 39. Build 40 adds two independently revocable GUI clients. Authenticated persistent policy remains open. |
| 40 (delivered) | Dual ring-3 Paint clients | Selective revocation in both directions, mount detach, separate address spaces and verified split-canvas output. |
| 41 | Kernel network transactions | DHCPv4, ARP, DNS A, UDP and bounded TCP exchanges in the trusted VM profile. The release ISO also booted on VirtualBox 7.2.22 with a SATA DVD. Windows-host and interactive input qualification remain open. See BUILD_STATUS.json for acceptance. |
| 42 (delivered) | SwampGuard and SwampWall application sockets | UDP/TCP request and reply, two ring-3 clients, cancellation in both directions, remount cleanup. |
| Next | Shared network interface and stream I/O | Concurrent flows, backpressure, incremental read/write, cancellation and lease renewal under load. |
| After application sockets | SwampVPN and SwampWall | Tunnel backend, kill switch and end-to-end policy tests. |
| Planned | SwampLogin, SwampVault, protected boot | Verified chain, separate auth partition, authenticated disk unlock, recovery and negative tests |
| 43 | SWP, SDK/libc, native applications | Real package lifecycle, ABI and app isolation, dependency/licensing checks |
| 44 | Integration and optimization | Clean builds, regressions, performance, hardware/VM acceptance |
| 45+ | Release candidate | Stable Live ISO, rollback, docs, honest scope, unresolved blockers tracked |

## Long-term proposed milestones
0.20.0 The Swamp Awakens — stable Live Desktop. 0.30.0 Iron Onion — hardware. 0.40.0 Deep Roots — storage. 0.50.0 Swamp Fortress — security. 0.60.0 Connected Swamp — network/VPN. 0.70.0 Swamp Ecosystem — package/SDK/apps. 0.80.0 Beyond the Swamp — Linux/Windows ABI compatibility. 0.90.0 Swamp Titan — GPU/compute/optimization. 0.95.0 The Last Onion — installer/recovery. 0.99.0 release candidate. 1.0.0 stable supported release.

Names and numbering are prior assistant proposals, not user-approved release tags. Full original scope is in AGENTS.md. DEB/RPM package parsing is not Linux binary compatibility; PE parsing is not Win32 execution; GPU inventory is not CUDA. For all, define supported hardware/ABI, dependencies and actual acceptance tests. No numeric readiness estimate substitutes for release gates.
