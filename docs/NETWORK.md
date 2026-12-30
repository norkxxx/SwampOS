# Network stack

[Build 43 ring-3 socket and stream API, grants and examples](SOCKETS.md)

## Build 44 · Direct DNS and application routes

This source checkpoint follows the 43.2 ISO. Open **Settings → Network** or right-click the desktop and choose **Network**. Press **V** in Settings to toggle this page. Use the arrow keys or **H J K L** to move the underline. **Enter** applies a choice. The current setting uses the accent color. Changes require an elevated Live session. Use `su` in Terminal and leave Terminal open. Ordinary users can inspect the state. These policies last until reboot. Loading a desktop preferences file cannot change network policy.

![Network settings in a VirtualBox Live session](evidence/44-policy/network-vbox.png)

| Control | Console | Behavior |
| --- | --- | --- |
| Adapter | `net-on`, `net-off` | Only the existing supported VM profiles can activate an adapter. |
| VPN lock | `vpn-lock on`, `vpn-lock off` | Stops all active clients on lock and denies direct device access. Clearing the lock still requires matching grants. |
| DNS | `vpn-dns` | Shows the policy without elevation. Default is direct. |
| DNS | `vpn-dns block`, `vpn-dns required` | Denies hostname requests before opening a NIC. Revokes existing TCP and UDP destination-port 53 grants, rejects replacements for that port and cancels affected clients. |
| DNS | `vpn-dns direct` | Restores the ordinary resolver path. Applications must obtain new DNS grants. |
| Clients | `net-route /bin/http required` | The choices are `direct`, `required` and `block`. Each route change revokes the current endpoint. The panel covers net-udp, net-tcp, net-stream and http. |

### Edit a client grant

Click the client name or select its row and press **E**. The editor displays the current grant and chooses UDP for the datagram client or TCP for the other three. Type an IPv4 address and port separated by a space or colon. For example, enter `10.0.2.2 4242` for a local UDP test peer. **Apply** or **Enter** replaces that single endpoint. **Revoke** or **R** cancels access. **C** clears only the input field. **Esc** returns to the policy page.

![UDP grant applied in VirtualBox](evidence/44-policy/endpoint-vbox.png)

The client must use a direct route before applying a grant. The global lock still prevents direct I/O. The kernel rejects invalid or stale edits and keeps the previous grant in place. A changed endpoint, route, DNS policy or executable volume invalidates the draft. Reopen the client to refresh it. Leaving the privileged session discards the editor state.

**VPN only** blocks direct traffic. No tunnel backend is connected. No encryption or proxy transport is provided by this policy. The DNS filters cover the built-in IPv4 resolver and TCP/UDP destination 53. They do not classify traffic by its payload. Other destinations, literal IPv4, DHCP and ICMP remain subject to their own rules. Use the global lock when all direct networking must stop.

For a quick check on a disposable VM, use `vpn-dns required`, then `nslookup swamp.test`. Expect a denial before DHCP or ARP. Use `vpn-dns direct` to restore resolution and `net-show /bin/net-udp` to check the endpoint. The automated socket test also exercises an unrelated TCP session.

[Guest runs and host checks](evidence/44-policy/README.md) · [Socket and routing model](SOCKETS.md)

## Build 43 · Shared networking

See [device profiles, command examples and the stream ABI](SOCKETS.md). The QEMU tests use the same userspace programs over legacy VirtIO and an emulated 82540EM. No physical adapter is enabled. The ordinary Live path remains offline. Older sections below describe their respective checkpoints.

## Original offline frame engine

`kernel/net.c` implements a bounded stateless Ethernet-II frame processor for one configured MAC/IPv4 endpoint. It constructs ARP replies, ICMP echo replies and checksummed UDP port-7 echo replies into a separate caller-provided output buffer. It rejects nonlocal destinations, invalid source MACs, invalid lengths/checksums, IP fragments/options and unsupported protocols. UDP zero checksums are deliberately rejected by this narrow profile. `net` prints the scope; `nettest` runs three positive and three negative fixtures using documentation-only IP addresses (192.0.2.0/24). The engine is not attached to any NIC, does not transmit on a wire, has no routing, ARP cache, DHCP, DNS, IPv6, TCP, sockets or per-app network grants. Guest commands launch without an attached network adapter. This is a protocol foundation, not a system VPN or firewall. Future NIC DMA requires device isolation; network access remains default-deny for all applications.

## 0.9.0 Connectivity update (supersedes the offline-only scope above)

The original frame engine is retained. The explicit `netlab` kernel-console command can initialize one legacy transitional VirtIO PCI network device (vendor/device 1af4:1000), with only the MAC feature, split RX/TX rings, no offloads, no mergeable RX, polling, static low-memory DMA buffers and a finite polling window (up to 1000 PIT ticks or an iteration limit). It rejects an already bus-mastering device and requires a recognized TCG/KVM CPUID signature, which is not a security attestation. It resets the device and disables PCI bus mastering on exit. A failed reset prevents subsequent sessions until reboot. No physical hardware testing; without IOMMU the device is trusted. Normal QEMU targets still use `-nic none`. `make network-lab-runtime` attaches a local loopback socket peer only, exercises ARP and ICMP, and records the real guest serial log if available. No NAT, bridge, forwarding, real Internet or Ring 3 network syscalls. The driver is built, not runtime verified.

`transport.c` validates TCP over fixed IPv4 headers and checksums, bounded TCP options, compressed DNS message structure (not resolver semantics), DHCP response TLVs (not leases), and basic IPv6 fixed header/length only (no extension headers or transport checksum). These parsers do not handle live TCP/IPv6/DNS/DHCP traffic. `swampwall.c` implements a bounded exact IPv4 endpoint grant table keyed by app ID, protocol and destination port; revoke removes all grants for that app. Build 42 attaches this table to the ring-3 network scheduler. `vpn_policy.c` models drop/tunnel/direct decisions, including no fallback when a tunnel is required, and a global kill switch blocking direct routes. No actual VPN backend, route, DNS or IPv6 leak prevention exists. `tools/vpn_inspect.py` handles a constrained local URI metadata subset; never connects or logs userinfo/query/fragment. No source discovery, subscriptions, VMess/JSON/YAML or tunnel configuration validation. Use the Build 42 API for the two network process slots.

## Build 41 · Interactive kernel client

From a Linux graphical session with QEMU, OVMF, GTK and unprivileged user/network namespaces, run `make network-desktop`. In Terminal, enter:

```text
net-tcp 10.0.2.2 hello-swamp
```

This profile starts TCP and UDP echo services on loopback port 7 in a fresh Linux network namespace and boots the Live desktop with an explicitly enabled transitional VirtIO NIC. The guest uses QEMU's DHCP service. The namespace contains no external interface. Close the QEMU window to stop the service. For headless acceptance use `make network-interop`. The CI runner invokes that target with `NET_NAMESPACE="sudo unshare --net"`.

The kernel terminal supports `net-resolve HOST`, `net-echo HOST TEXT` (UDP port 7), and `net-tcp HOST TEXT` (TCP port 7). Each command establishes a fresh bounded session. Hostnames use direct A/IN answers; dotted IPv4 literals skip DNS. Text payloads are 1–64 bytes. The interactive namespace includes a TCP echo service; the programmable Ethernet fixture in `make network-check` also supplies DNS and UDP echo. Ordinary Live boots keep the network profile disabled.

DHCP SELECTING and REQUESTING match the transaction ID, client MAC and server identifier. An ACK supplies the address, mask, DNS server and optional router. The client resolves the next hop with ARP. The DNS path verifies the response endpoint, question, ID and answer owner. The TCP client handles a small advertised window, cumulative ACKs, retransmits, in-order data, overlap, sequence wrap, FIN and reset. Gaps trigger a duplicate ACK. Sessions have a retry budget and a lease deadline. No persistent lease or DNS cache is kept.

This implementation is a privileged kernel client for a trusted VM NIC. General TCP sockets, congestion control for bulk traffic, DHCP renewal/relays, DNS CNAME chains, TLS and physical NIC qualification are open. A DNS reply or a DHCP lease does not authenticate its sender.
