# Aegis appearance on SwampOS Live

## Desktop controls

Open **Settings** with the bottom-right sliders, the launcher, eight Tab presses from Terminal or the `settings` command. All appearance controls work under the public Live account. Choosing a value previews it immediately on the desktop and keeps the change for the current RAM session. Escape returns focus to Terminal. Use `display` to see the actual GOP resolution and UI percentage.

| Settings control | Keyboard | Result |
|---|---|---|
| UI scale | `[`, `]`, `0` | Step down, step up or reset to the default for this screen. Click a percentage for direct selection. |
| Icons | `I` | Cycle the desktop tile size. The button reports its current physical width in pixels. |
| Terminal text | `-`, `+` | Select a size from 14 through 25, or click and drag the slider. The terminal reflows long lines and follows the editing cursor. |
| Theme cards | `1`–`4` | Northern Lights, Ultraviolet, Pacific and Copper Sunset. |
| Classic themes | `5`–`7` | Swamp, Matrix and Slate. The console command `theme N` works in both windowed and Classic sessions for N from 1 to 7. |
| Motion | `M` | Toggle the constellation at the top right. Off by default. |
| Transparent panels | `T` | Switch between translucent and opaque backgrounds. |

## Physical pixels and logical coordinates

Resolution sets the framebuffer dimensions at boot. UI scaling changes how many pixels each interface element uses within that framebuffer. It never writes the firmware mode. The normal desktop requires at least 640 × 360 layout units. Disabled percentages would leave too little room for a usable workspace. The default is the largest supported percentage up to 100%.

| GOP resolution | Default desktop | Available choices | Default tile |
|---|---|---|---|
| 1024 × 768 | 75% | 50%, 75% | 36 px |
| 1280 × 720 or 1366 × 768 | 100% | 50%, 75%, 100% | 48 px |
| 1600 × 900 | 100% | 50%, 75%, 100%, 125% | 48 px |
| 1920 × 1080 | 100% | 50%, 75%, 100%, 125%, 150% | 48 px |

At 100% the four desktop tile sizes are 40, 48, 56 and 64 px. At 150% they are 60, 72, 84 and 96 px. This control changes the tile with its rounded background. The internal line symbol resizes with the tile. The terminal text value is its nominal size at 100%.

The window manager repositions windows and their restore bounds as the usable area changes. The painter maps rectangle edges to native framebuffer pixels before drawing. The inverse mapping handles pointer hits, including fractional scales. A retained scene and an optional background cache use pinned frames. Loss of cache space only affects drawing cost. Insufficient contiguous scene space can fall back to a centered 640 × 360 layout with fixed magnification. Classic keeps its five keyboard-oriented tabs and fixed geometry. A live change of firmware mode, installation profiles and automatic monitor DPI detection remain future work.

## Window controls and tools

The upper desktop strip shows the focused app, link status and account. Select the connection area to open Monitor or the right edge to open Settings. Each window has its own title bar. Hover over the left group for symbols. Red closes, amber minimizes and green toggles between the previous rectangle and the available work area. Drag the rest of the title bar to move the window or the bottom right corner to resize it. The action strip lives directly below the title. The dock opens every app, including minimized ones. Click the focused app to hide it. The launcher lists all names even on a narrow screen.

| App | Pointer controls |
| --- | --- |
| Terminal | Change text size, open Monitor or Settings and view shortcuts. Typing returns to the prompt. |
| Notes | Type up to 512 bytes. Save and Load use notes.txt in volatile RAM. Load replaces the current text. |
| Calculator | Enter two integers and one operator. Clear, Backspace and equals also work by mouse. |
| Monitor | Switch between Processes and Windows. Each window can be opened, focused, hidden, restored or closed. Closing the elevated terminal drops root. |
| Files | Read welcome.txt, inspect the first 64 pattern bytes or list /bin on the mounted EXT4 volume. Switch to RAM files for writable content. |
| RAM files | Select a row. Open the [inspector](PACKAGES.md#live-inspection-and-export) or Hex view. |
| Hex view | Navigate files, then advance or retreat eight bytes. The view shows offsets, hex and printable ASCII. |
| Paint | Choose one of six swatches and drag to draw. Save and Load use paint.swpaint. Start Demo or Wave, stop both, or open Monitor for individual control. |
| Settings | Change appearance, scale, icons and text. Network controls require administrator privileges. |
| Guard | Switch between audit events and policy. Choose the app, change permission limits, then apply or reload. Deny all edits only the draft. Existing grant and stale-edit checks still apply. |

### Client processes

Open Monitor from the dock or enter `monitor` in the windowed terminal. The process tab lists the two asynchronous graphics slots and two network slots when occupied. It shows the kernel PID, image, dispatch count and pause state. Tick counts and free and total physical memory frames come from the kernel. A running client may be waiting for I/O. Built-in app windows share the desktop process and are managed separately.

Select **+ Demo** or **+ Wave** to launch a client in Paint. Pause suspends its userspace dispatch. The device layer can still make progress on previously submitted network I/O. Permission revocation, closing Paint, unmount and explicit cancellation can still terminate a paused client. **End** asks for a second click on the same PID. Select **Processes** to cancel. A reused slot receives a fresh PID.

In the shell, `ps` lists the active clients. Use `pause PID`, `resume PID` and `kill PID` with a positive decimal PID. Shell termination is immediate. The public Live seat owns these controls. They do not operate on kernel tasks or add any grants. This is a single-seat manager, with no cross-user process policy yet.

The renderer uses an embedded 4-bit coverage atlas for Latin, Cyrillic and monospaced text. The normal build reads `gui/ui_font.inc`. To regenerate it, run `python3 tools/build_ui_font.py` with Pillow and DejaVu Sans, Sans Bold and Sans Mono installed. See [the font license](../gui/SwampUI-FONT-LICENSE.txt). The firmware boot menu remains independent of these fonts.

## Reference

Use the Aegis 12003 iOS messenger as the primary reference. The shared palette in Style.swift matches Android ChatTheme.java and Windows chat_appearance.hpp. The seven opaque colors match across all three clients. Use the same order and the same color roles throughout the desktop. Treat hex values as sRGB in RGB order before converting to the firmware pixel format.

| Theme | Night | Surface | Edge | Gradient start | Gradient end | Accent | Light |
|---|---|---|---|---|---|---|---|
| Northern Lights · Северное сияние | #0A1718 | #193936 | #397368 | #18564F | #385531 | #B5FB92 | #66E5DB |
| Ultraviolet · Ультрафиолет | #151022 | #322445 | #6A5087 | #60338C | #343B80 | #E6BCFF | #A4C7FF |
| Pacific · Тихий океан | #0B1528 | #17334B | #386784 | #234E94 | #12646B | #96EAFF | #98F1CF |
| Copper Sunset · Медный закат | #200F19 | #412737 | #775364 | #723452 | #84472C | #FFCEA4 | #FF96B3 |

Use Northern Lights on first boot. For foreground text, blend white toward Light by 12%. Blend Night toward that foreground by 69% for secondary text. Match the desktop client's integer channel rounding. Use the two gradient stops for active surfaces, the accent for actions and focus, and Light for highlights. Keep status meaning visible without relying on color alone.

## Desktop design targets

Follow the hierarchy in the iOS access screen, home view, preferences and composer. The design includes spacing, typography, interactions and layering. A palette-only port does not complete this stage. Use these reference dimensions as a starting point at normal UI scale.

| Area | Desktop behavior |
|---|---|
| Background | Use the iOS Aurora treatment with a Night base, a soft top-right radial glow from Start at 52% opacity and a sparse network of faint points and short links. Start still. Offer optional motion capped at 10 updates per second. Respect reduced motion. |
| Sign-in and lock | Center one compact panel with the SwampOS mark, a circular account portrait or initial, a clear title, masked entry and one wide action. Keep the error message next to the entry. Support Tab, Enter, Escape, click and visible keyboard focus. |
| Typography | Use a readable rounded face with true mixed case, Cyrillic and Latin. Aim for a 22–23 unit bold brand, a larger page heading, semibold controls and smaller secondary labels. Keep terminal output, paths and IDs monospace. Offer a 14–25 text-size preview. |
| Controls | Match the iOS fields with 14-unit corners and 15-unit padding. Use 15-unit action corners, dark text on Accent, 70% opacity while pressed and 38% when disabled. Show a distinct hover and keyboard outline. |
| Windows and navigation | Use 20-unit rounded surfaces, Panel at 78% opacity, a thin Edge outline and restrained depth. Offer solid surfaces for legibility. Combine the iOS segmented capsule with desktop title bars, resizable windows and an application switcher. Preserve close, restore, minimize and keyboard navigation. |
| Lists and settings | Use the iOS row hierarchy with an icon, title, secondary text and trailing control. Group related actions with a 9-unit gap. Use 44-unit interactive targets where space permits. Show theme swatches with a check mark, live preview, motion and transparency switches. |
| Alerts and permissions | Show compact inline notices with a dismiss action. Reserve a modal dialog for a decision. Show the exact requested privilege, app and operation. Never use palette changes as a substitute for authorization state. |
| Rendering | Cache gradients and static decoration. Blend the current window over the retained scene before compositing the pointer. Isolate animation damage, never repaint a full background solely because of mouse motion. |

These are design targets. Check BUILD_STATUS.json for the implemented and tested subset. Use the existing compositor, focus and damage tracking. Keep the console and recovery path usable independently if a graphical asset fails. The style study is a design reference only.

## Acceptance checklist

1. Implement a shared palette with a single active selection. Apply it to sign-in, lock, classic and windowed desktops, panels, menus, title bars, the console, settings, permission prompts and all built-in applications. Never recolor user drawings, images, file data or a client framebuffer.
2. Follow the messenger's visual language for layered rounded panels, hairline borders, quiet gradients, restrained constellation detail, text hierarchy, icons and focus rings. Replace solid placeholder squares with recognizable app icons. Check mixed-case and Cyrillic labels at supported scales.
3. Offer immediate previews and keyboard and pointer selection in Settings. In Live, keep the theme through elevation, lock and unlock until reboot. Use per-user settings on installed systems once persistent profiles exist. Theme changes cannot alter grants, mount state or account identity.
4. Check RGB and BGR, padded stride, all four palettes, inactive and focused windows, disabled controls, denied actions, password masking and the elevated shell. Verify corner clipping and text fit at 1024×768, 1280×720, 1600×900 and 1920×1080.
5. Capture real QEMU and VirtualBox screens of sign-in, the launcher, console, Files and Settings. Compare sampled colors and layout against Aegis. Confirm moving the cursor alone still repaints only its old and new footprints.
