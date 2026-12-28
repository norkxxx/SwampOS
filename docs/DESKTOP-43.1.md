# SWAMP MATRIX // AWAKENS DESKTOP

[Live sessions](LIVE-SESSION.md) · [Package support](PACKAGES.md) · [Source credits](../third_party/README.md) · [Validation](../TEST-REPORT.md)

## First session

Attach the extracted **Live.iso** to the virtual DVD drive in an x64 EFI machine. Use 1 GiB of RAM, VBoxSVGA with 128 MiB of video memory, PS/2 mouse, Secure Boot off and 3D off. The default entry starts after ten seconds. Press **R** in the firmware menu to select a resolution. Sign in as **swamp** with **password**. Use **su** and the same public demo password for a root shell. Run **exit** to drop privileges.

The hardware mode and desktop scale are independent. At 1920 × 1080 start with **100%**. Use **[** and **]** in Settings to adjust scale. **0** resets it. Adjust desktop icon size separately. Some scales require more screen area than the current mode provides. RAM files, undo, Trash and the saved desktop profile last only for the current session.

![Settings in a 1920 × 1080 QEMU guest](evidence/43.1/appearance-1.png)

## Windows and processes

The three lights on the right maximize, minimize and close the window. Use the title bar to drag and the lower corner to resize. Right-click a taskbar icon to pin the app, then use **Settings → Pinned** to change the order. Opening a pinned app reuses its dock entry. **Tab** cycles windows. **Esc** returns to the shell after closing the active prompt or menu.

Open **Monitor** and select **Processes**. Select a client to see its PID and cooperative progress. Pausing preserves client state. Ending discards it. The action stays bound to the PID even if the list changes. Use **Windows** for desktop windows. The graph is measured in completed work steps between samples and cannot be read as CPU percent.

![Two suspended clients in QEMU](evidence/43.1/processes.png)

## Notepad++ components and Calculator

The native editor has four independent RAM documents. Save each tab before loading another file into it. Use **Ctrl+O** to open a RAM path, **Ctrl+S** to save, **Ctrl+F** to search and **Ctrl+H** to replace. **Ctrl+Z** and **Ctrl+Y** undo and redo edits. **Ctrl+I** inserts an indent. The Apps settings can also assign indentation to Tab. Document capacity is 8192 bytes. Non-ASCII content uses UTF-8. The Win32 plug-in host is unavailable.

![Editor in VirtualBox](evidence/43.1/editor.png)

Use **Standard** for arithmetic, **Scientific** for functions and **Programmer** for bitwise work. Enter `19*23` and press Enter for `437`. Select HEX and 16 bits in Programmer, then evaluate `FF<<8|3` to get `FF03`. Calculator and the editor share the text clipboard with **Ctrl+C** and **Ctrl+V**.

![Calculator in VirtualBox](evidence/43.1/calculator.png)

## Paint

Quick canvas preserves the display path used by the two native demo clients. Press **t** or **T** for Studio. Pick a layer, color and drawing tool. Drag on the canvas to preview a shape. Save the layered project as `studio.swpaint`. The BMP option exchanges a flattened, uncompressed indexed 96 × 48 image. It cannot restore layers.

![Saved Paint Studio project in VirtualBox](evidence/43.1/paint.png)

## Files and package inspection

**Files** shows the read-only Live volume. **RAM files** contains writable documents. Use its context menu to duplicate, rename, move to Trash or restore. Open a supported package to inspect its members. Export one file or choose **Unpack folder** for supported archives.

![A DEB payload opened inside VirtualBox](evidence/43.1/packages.png)

With a compatible DEB already present as `sample.deb`, the commands below unpack it into a new RAM directory and then remove that unchanged directory.

```text
swp inspect sample.deb
swp stage sample.deb demo
swp status
ramls demo
swp undo demo
```

Each successful stage replaces the previous undo record. Keep the destination unchanged if you intend to undo. Editing a member causes undo to refuse the whole operation. The inspector runs no scripts. Direct Windows, Linux and macOS binary execution remains open.
