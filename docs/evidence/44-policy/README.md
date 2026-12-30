# Network controls · Development checkpoint 44

[Code under test](https://github.com/norkxxx/SwampOS/commit/3969f2652dbb6240a5256e386651ac726567e4f2) · [Public 43.2 media](https://github.com/norkxxx/SwampOS/releases/tag/v0.20.0-dev.43.2) · [Usage](../../NETWORK.md)

On 30 December 2026 the two suites passed on the same source revision. The guest used a fresh CI image. The public 43.2 ISO predates these network settings.

| Environment | Evidence |
| --- | --- |
| [VirtualBox EFI64](https://github.com/norkxxx/SwampOS/actions/runs/52833573900) | VirtualBox 7.2.24, one CPU, SATA DVD, VBoxSVGA, 128 MiB VRAM, 3D off, 1024 MiB RAM and 82540EM NAT. The command tests and keyboard controls share the same kernel state. |
| [Full regression suite](https://github.com/norkxxx/SwampOS/actions/runs/52833573835) | Host tests and QEMU runtime checks, including the Live networking profiles. The new interactive grant scenario ran in VirtualBox. |
| [Host window and policy tests](host-editor.log) | Editing, invalid input, denial, volume remounts, stale drafts, selective revocation, 50,000 UI transitions and framebuffer comparisons. |
| [Host sanitizers](host-sanitizers.log) | GCC at `-O1` with `-fsanitize=address,undefined -fno-omit-frame-pointer -no-pie` on the window, connectivity and guard tests. Leak detection was disabled on this host. |
| [Earlier DNS host checks](host-dns.log) | Separate resolver and packet checks, including 393,210 UDP and TCP policy decisions. |

## What the guest verified

1. Requiring a tunnel blocked hostname lookup. Direct ICMP to the local gateway still succeeded. The global lock then disabled direct network use.
2. With elevated rights the keyboard changed the DNS policy from Settings. After returning to direct DNS, the editor applied `10.0.2.2 4242` to the mounted UDP client. The shell reported `udp 10.0.2.2 4242`. After revocation it reported `Network denied`. This checks permission state. No echo service at that address was required.
3. After returning to the ordinary Live user, a Settings change left direct DNS in place.

[Serial log excerpt](vbox-policy.log) · [Network page](network-vbox.png) · [Applied UDP permission](endpoint-vbox.png) · [Original evidence archive](https://github.com/norkxxx/SwampOS/actions/runs/52833573900/artifacts/18275161431)

| Item | SHA-256 |
| --- | --- |
| VirtualBox test ISO | `5d38c00e978de2ff8689839276ceeb3a7f86cf5b9651e6b4e900b696b39fcaab` |
| Uploaded test evidence | `875035b6c211b7dd9a6c0008e27274e1a891fd63b62d5b1b3a5f0d5ba4d73258` |

Policies are volatile. A required tunnel blocks direct access because the transport is still missing. DNS checks cover the built-in resolver and traffic to TCP or UDP port 53. Testing used Linux VM hosts. Physical hardware and Windows-hosted VirtualBox remain unverified.
