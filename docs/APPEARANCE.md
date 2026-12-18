# Aegis appearance for the next desktop iteration

Scheduled after the Live login and display work. The current Live image still uses the original SwampOS desktop themes. Preserve them as legacy choices. Keep SwampOS branding and the independent UEFI boot experience.

## Reference

Use the Aegis 12003 iOS messenger as the primary reference. The shared palette in Style.swift matches Android ChatTheme.java and Windows chat_appearance.hpp. The seven opaque colors match across all three clients. Use the same order and the same color roles throughout the desktop. Treat hex values as sRGB in RGB order before converting to the firmware pixel format.

| Theme | Night | Surface | Edge | Gradient start | Gradient end | Accent | Light |
|---|---|---|---|---|---|---|---|
| Northern Lights · Северное сияние | #0A1718 | #193936 | #397368 | #18564F | #385531 | #B5FB92 | #66E5DB |
| Ultraviolet · Ультрафиолет | #151022 | #322445 | #6A5087 | #60338C | #343B80 | #E6BCFF | #A4C7FF |
| Pacific · Тихий океан | #0B1528 | #17334B | #386784 | #234E94 | #12646B | #96EAFF | #98F1CF |
| Copper Sunset · Медный закат | #200F19 | #412737 | #775364 | #723452 | #84472C | #FFCEA4 | #FF96B3 |

Use Northern Lights on first boot. For foreground text, blend white toward Light by 12%. Blend Night toward that foreground by 69% for secondary text. Match the desktop client's integer channel rounding. Use the two gradient stops for active surfaces, the accent for actions and focus, and Light for highlights. Keep status meaning visible without relying on color alone.

## Desktop adaptation of the iOS interface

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

Build these as native SwampOS components. Use the existing compositor, focus and damage tracking. Keep the console and recovery path usable independently if a graphical asset fails. The style study is a design reference only.

## Work and acceptance

1. Implement a shared palette with a single active selection. Apply it to sign-in, lock, classic and windowed desktops, panels, menus, title bars, the console, settings, permission prompts and all built-in applications. Never recolor user drawings, images, file data or a client framebuffer.
2. Follow the messenger's visual language for layered rounded panels, hairline borders, quiet gradients, restrained constellation detail, text hierarchy, icons and focus rings. Replace solid placeholder squares with recognizable app icons. Check mixed-case and Cyrillic labels at supported scales.
3. Offer immediate previews and keyboard and pointer selection in Settings. In Live, keep the theme through elevation, lock and unlock until reboot. Use per-user settings on installed systems once persistent profiles exist. Theme changes cannot alter grants, mount state or account identity.
4. Check RGB and BGR, padded stride, all four palettes, inactive and focused windows, disabled controls, denied actions, password masking and the elevated shell. Verify corner clipping and text fit at 1024×768, 1280×720, 1600×900 and 1920×1080.
5. Capture real QEMU and VirtualBox screens of sign-in, the launcher, console, Files and Settings. Compare sampled colors and layout against Aegis. Confirm moving the cursor alone still repaints only its old and new footprints.
