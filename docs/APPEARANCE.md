# Aegis appearance for the next desktop iteration

Scheduled after the Live login and display work. The current Live image still uses the original SwampOS desktop themes. Preserve them as legacy choices. Keep SwampOS branding and the independent UEFI boot experience.

## Reference

Use the Aegis 12003 messenger theme definitions from Android ChatTheme.java and Windows chat_appearance.hpp. The seven opaque colors match across both clients. Use the same order and the same color roles throughout the desktop. Treat hex values as sRGB in RGB order before converting to the firmware pixel format.

| Theme | Night | Surface | Edge | Gradient start | Gradient end | Accent | Light |
|---|---|---|---|---|---|---|---|
| Northern Lights · Северное сияние | #0A1718 | #193936 | #397368 | #18564F | #385531 | #B5FB92 | #66E5DB |
| Ultraviolet · Ультрафиолет | #151022 | #322445 | #6A5087 | #60338C | #343B80 | #E6BCFF | #A4C7FF |
| Pacific · Тихий океан | #0B1528 | #17334B | #386784 | #234E94 | #12646B | #96EAFF | #98F1CF |
| Copper Sunset · Медный закат | #200F19 | #412737 | #775364 | #723452 | #84472C | #FFCEA4 | #FF96B3 |

Use Northern Lights on first boot. For foreground text, blend white toward Light by 12%. Blend Night toward that foreground by 69% for secondary text. Match the desktop client's integer channel rounding. Use the two gradient stops for active surfaces, the accent for actions and focus, and Light for highlights. Keep status meaning visible without relying on color alone.

## Work and acceptance

1. Implement a shared palette with a single active selection. Apply it to sign-in, lock, classic and windowed desktops, panels, menus, title bars, the console, settings, permission prompts and all built-in applications. Never recolor user drawings, images, file data or a client framebuffer.
2. Follow the messenger's visual language for layered rounded panels, hairline borders, quiet gradients, restrained constellation detail, text hierarchy, icons and focus rings. Replace solid placeholder squares with recognizable app icons. Check mixed-case and Cyrillic labels at supported scales.
3. Offer immediate previews and keyboard and pointer selection in Settings. In Live, keep the theme through elevation, lock and unlock until reboot. Use per-user settings on installed systems once persistent profiles exist. Theme changes cannot alter grants, mount state or account identity.
4. Check RGB and BGR, padded stride, all four palettes, inactive and focused windows, disabled controls, denied actions, password masking and the elevated shell. Verify corner clipping and text fit at 1024×768, 1280×720, 1600×900 and 1920×1080.
5. Capture real QEMU and VirtualBox screens of sign-in, the launcher, console, Files and Settings. Compare sampled colors and layout against Aegis. Confirm moving the cursor alone still repaints only its old and new footprints.
