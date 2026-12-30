# Awakens Applications · Guest evidence

[Exact image and checks](https://github.com/norkxxx/SwampOS/commit/4e9c360dc893617c904e145ba0bf1b2d460143be) · [Guest steps](https://github.com/norkxxx/SwampOS/actions/runs/52829518188/job/163535359335) · [Original artifact](https://github.com/norkxxx/SwampOS/actions/runs/52829518188/artifacts/18273304603)

The two guest steps passed on 30 December 2026. The next step stopped during source packaging because Git tried to normalize a vendored CRLF header. The packaging correction preserves upstream bytes. The ISO and kernel are unchanged.

| Check | Result |
| --- | --- |
| Image SHA-256 | `112e12ab5c0b29b9f10728567f66820024f3960e67e715ef62a9e0226cf67809` |
| Evidence archive SHA-256 | `e4a7523e5e687b5de7361f0d7ee4321ada78bc5a99323f55c32b4792b21a7ae5` |
| QEMU OVMF | DVD at 1920 × 1080 and USB at 1280 × 720. Scaling, pointer, drag, resize and selective client revocation passed. |
| VirtualBox EFI64 | One CPU, 1024 MiB RAM, VBoxSVGA, 128 MiB VRAM, 3D off, SATA DVD. PS/2 login, 82540EM DHCP and local HTTP passed. |
| Both optical guests | Live SWP signatures, installation, exact dependencies, upgrade, rollback and grant revocation. Console ELF64, PE32+ and Mach-O, input and output, stack fault and runaway exit. |
| Linux counter | SWP and staged DEB both printed `Count 1 5 31` for the signed input. The shell returned after the intentional CPU loop. VirtualBox host time including serial input was 1.548 s. |

The catalog screenshot is the guest framebuffer converted from PPM. The remaining PNGs come from VirtualBox. These tests cover the listed samples. General desktop compatibility, upstream package managers and reboot persistence remain open.

![QEMU catalog](apps-ovmf.png)

[Sign in](login.png) · [Desktop](desktop.png) · [Settings](compact.png) · [Calculator](calculator.png) · [Editor](editor.png) · [Layered Paint save](studio-save.png)
