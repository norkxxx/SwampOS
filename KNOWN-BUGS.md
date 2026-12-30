## Awakens Applications · 0.20.0-dev.43.2 · 30 December 2026

The package store is volatile. Eight entries and a single undo generation are supported. The desktop is a single Live seat. Installing a package or running a console sample while background clients are active can require stopping those clients first. No application sees arbitrary host or guest file paths. Only simple, space-separated arguments are parsed. The counter needs a redirected RAM file to read nonempty input.

The catalog uses a demo verification key. Its secret was discarded. To produce third-party packages, build a separate image with your own trust root. External publisher discovery, revocation and recovery remain open. These development images have public demo credentials. Use an isolated VM.

# Desktop revision 43.1 · Validation boundaries

The [earlier QEMU run](https://github.com/norkxxx/SwampOS/actions/runs/52330143871) with Ubuntu 24.04 OVMF 2024.02 observed unexpected traffic on the isolated link. The kernel refused a VirtIO adapter that already had bus mastering enabled. That firmware and VirtIO combination remains unqualified for Live networking. The final network tests use the signed Ubuntu OVMF 2025.11 package. DMA ownership and no-traffic assertions remain in place.

The initial test run exposed a case-sensitive Paint Studio shortcut. Both **t** and **T** now switch modes. The guest test checks for a saved Studio project in RAM. Hardware boot, international keyboard layouts, full plug-in support and exhaustive window-manager interactions remain unqualified. Older entries below describe historical checkpoints.

# Known bugs and validation debt — Build 42

Network requests are serialized on one NIC. Each application transaction has a 64-byte request and a 256-byte response limit. The current programs depend on a request/reply peer.

Network acceptance covers legacy VirtIO in QEMU. Live activation requires the Q35 firmware opt-in and controller release. Physical hardware and VirtualBox networking have not been qualified.

The desktop supports two fixed GUI slots. Policy edits last for the current boot. Authenticated policy storage, arbitrary application windows and physical display validation remain open. A hardware and VirtualBox retest of this build is outstanding.

The storage profile is limited to one fixed file, one controller and an exclusive VT-d domain. Physical devices, VirtualBox storage and concurrent xHCI plus storage remain unverified.

## Build 37

The USB profile currently requires Q35, optical boot, a single idle legacy VT-d unit and up to two directly attached USB2 HID devices. Port disconnect ends the session for both devices. COM1 remains available for restart. VirtualBox PS/2 display confirmation and physical USB qualification are pending.

## Build 36 display record

The blank intermediate redraw was removed from the desktop path. Build 36 guest checks at 1280 × 800 compared the complete PS/2 frames with the expected pixels during movement, drag and resize. VirtualBox user confirmation and hardware scanout timing remain open. The QEMU guest also completed the native GUI resume test. The full host regression passed.

## Build 35 investigation (historical)

### P0: Screen flicker while moving mouse (reported by user)
Source inspection: `desktop/window.c` mouse handling sets `s->dirty=1` even for ordinary movement. `wm_render()` clears the entire visible surface with `surface_rect(s,0,0,...)` before drawing the background/windows/taskbar/cursor. `kernel/desktop.c` calls `wm_render(&fb,...)` or `live_render(&fb,...)` directly against the visible framebuffer whenever dirty. This exposes intermediate redraws; it is a strong code-based explanation for the reported flicker, not a reproduced VM diagnosis.

Build 36 acceptance:
- Render complete frames into validated supervisor-owned back buffer. Account for pitch, pixel format, dimensions, overflow, allocation bounds and failure paths. Keep Classic mode working.
- Add damage rectangles (old/new cursor bounds, window movement, resize, open/close, z-order, theme changes), clip and coalesce; use full redraw only when necessary. Cursor composited independently from scene where possible; no stale cursor trails.
- Bounded frame pacing and event coalescing without losing button/key transitions, drag or resize semantics. Preserve serial recovery and PS/2.
- Test real C renderer with synthetic surfaces, pitch/padding canaries, edge and overlap cases, high-frequency input, deterministic frames, allocation failures; run existing regressions, build ISO, verify extraction. Test actual guest mouse movement and window operations with QEMU/OVMF or VirtualBox if available. Compare framebuffer writes/redraw count, not just LOC.
- Double buffering avoids exposing the blank intermediate frame; tearing may remain without scanout synchronization. Do not claim flicker fixed on hardware until tested there.

### Other open issues recorded at Build 35
- Physical xHCI USB activation, real IOMMU translation, interrupt input delivery and physical validation absent; PS/2 is prior confirmed input path.
- Ring 3 GUI actual IRETQ/yield/timer behavior guest validation pending; single fixed client only. Ten desktop tools still kernel-trusted.
- Volatile RAMFS and policy table; no general persistent storage. Live disk write remains disabled.
- Build 35 full aggregate regression not complete; several previous builds also had time limits. Re-establish clean full test baseline.
- ISO size need not grow on every checkpoint; verify kernel/EFI hashes and image report. Retain all historical logs (Build 31 packaging regression).
- See existing MISSING.md for detailed open scope. No new hardware or security guarantee is implied by this file.
