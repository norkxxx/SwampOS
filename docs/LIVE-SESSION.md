# Live sign-in and display

The Live DVD and USB share a single local session across the desktop keyboard, USB HID when enabled, and COM1. Only attach the serial port to a trusted local console. A logged-in operator on one input also enables the other. The serial recovery choice requires the same login. The BIOS and non-Live laboratory images keep their original shells.

## Sign in

Enter `swamp`, press Enter, then enter `password`. Use Tab to move between fields or Escape to start again. On the windowed desktop, click a field or the sign-in button. A direct login as `root` is refused. The published Live administrator account is `root` with the same demo password. Enter it at the password prompt for an elevated command or shell. The terminal does not echo password characters. The login panel masks them. Three failed attempts cause a three-second pause.

These credentials are public and disposable. They demonstrate local roles and do not protect sensitive data. This session cannot unlock SwampVault or override the firmware boot policy. Never reuse these defaults for an installed account. The separate protected boot manager retains its locked behavior.

## Console

| Input | Effect |
|---|---|
| `id`, `whoami` | Inspect the local console identity. The Live user has UID 1000. The elevated shell has UID 0. |
| `su`, `su root`, `su -`, `sudo -i`, `sudo -s` | Request a root shell. |
| `fa`, `fark`, `Admin-Priv` | Request the same elevated shell. All spellings work in one session. |
| `sudo guard-list`, `sudo -u root id`, `fa id`, `fark id`, `Admin-Priv id` | Authenticate one built-in command. Subsequent commands remain unprivileged. |
| `exit` | Return from root to swamp. In the ordinary shell, lock the session. |
| `lock`, `logout` | Close elevated access, clear line history and return to sign-in. RAM files and app state survive. Reboot to discard the Live session. |
| `display` | Show the active framebuffer mode, stride and scale. |

Use the same commands regardless of package type. This is the SwampOS shell's built-in privilege model. Foreign loaders, third-party Unix utilities and Windows Installer are separate milestones. Console elevation does not remove per-app limits, enable hardware outside its approved profile or grant the kernel's identity to an application.

A root shell expires after five minutes without keyboard input, or when the terminal is closed. Elevation also covers the Settings network switches and applying Guard changes. Commands to mount or unmount volumes, alter grants or routes, control network and USB ownership, write the disposable persistence fixture, or halt the system require root. Normal file operations in RAM, network status and ordinary application commands remain available to swamp.

For an explicitly enabled VirtualBox 82540EM NAT profile, press N at boot, sign in, run `sudo net-vbox on`, then use `ipconfig` and `ping 10.0.2.2`. Neither the login nor a root shell enables the network automatically.

## Resolution

Press R in the ten-second UEFI menu to cycle through Auto, 1280×720, 1600×900, 1920×1080, 1024×768 and the current firmware mode. Select the boot entry after choosing a resolution. The choice lasts for one boot. Auto prefers 1280×720. Unsupported requests fall back to another usable GOP mode. A guest resize after firmware handoff does not change the mode.

The windowed desktop adapts the retained scene to the available framebuffer, including its stride. Scale is 2× at 1280×720 and above when both dimensions fit, otherwise 1×. Low memory can force a centered 640×360 scene. Classic keeps its fixed keyboard-oriented layout. Recovery uses the serial console.
