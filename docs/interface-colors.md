# Interface colors

Experience owns the interface color policy. **Dark** is the default for a fresh configuration. **System** follows the KDE desktop scheme and supplies no product-specific color values. The choice is in Settings → Winix → Experience → Interface colors. Apply/OK commit it; Cancel discards the draft and Restore Defaults stages Dark.

## Source of truth

- `explorer-experience/colors/CurrentDark.colors` freezes the desktop palette used on 2026-11-21, including View, Window, Button, Selection, Tooltip, complementary colors, links, semantic status colors, disabled and inactive effects. It contains appearance data only.
- `explorer-experience/colors/dark-tokens.json` owns the captured product-specific surfaces, text, borders, focus, hover, checked states, storage bars and transfer graphics, plus subsequent Dark additions such as neutral scrollbar feedback. Eight-digit values are **#AARRGGBB**.
- `changes/additions/src/plugins/experiencecolors.h` is the header-only consumer API. It reads the active policy from the GUI application's properties and resolves a requested role to its supplied native palette role when Experience is unavailable or System is active.
- `explorer-experience/colors/runtime.{h,cpp}` applies the policy. It sets the KDE scheme hint as well as the Qt palette in Dark, clears the product scheme hint and custom tokens in System (or uses the desktop-owned file when KDE stores only a scheme name), and refreshes native KDE readers and the application palette. It watches the appearance file and desktop palette for changes. It never writes `kdeglobals` or changes the desktop theme.

The shared choice is `[Appearance] Mode=Dark|System` in `winixexplorer-appearancerc` in the desktop configuration directory. The development launcher supplies `WINIXEXPLORER_DESKTOP_CONFIG_HOME`, so the file is shared with the standalone Preview and Copy processes rather than hidden inside Explorer's isolated development profile. `WINIX_COLOR_CONFIG` is an explicit test override. Unknown values fall back to Dark. Merely opening Settings does not save a choice.

The application's `winix.colors.mode`, `winix.colors.tokens` and `winix.colors.semantic` properties are implementation details; use the consumer functions instead. A missing provider means native System behavior. An addon must not load Experience just to draw a widget.

## Adding a component

Ordinary Qt widgets inherit the application's palette automatically. Do not add literal text, background, selection or disabled colors to them. Layout, sizing and geometry belong to the component; colors belong to the policy.

For custom drawing, include the consumer header from the host SDK:

```cpp
#include "plugins/experiencecolors.h"
using WinixExplorer::Colors::color;

// Native QWidget backgrounds/text normally need no explicit painting at all.
painter.fillRect(rect(), color("my-addon.surface", palette(), QPalette::Window));
painter.setPen(color("my-addon.text", palette(), QPalette::WindowText));

// Use the system's selection pair together, and pass the widget's color group.
const auto group = isEnabled() ? QPalette::Active : QPalette::Disabled;
const auto text = color("my-addon.text", palette(), QPalette::WindowText, group);
```

Reuse an existing semantic role whenever it expresses the same visual purpose. For a new surface, add its Dark value to `dark-tokens.json`, and choose its native **System** fallback role at the call site. A missing Dark token intentionally falls back to the native role, so older SDK/provider combinations remain usable; test new roles for presence to catch typos.

For custom status graphics use `Colors::semantic("positive"|"negative"|"neutral", palette())` in System, not literal red/green/yellow. For selected text use `QPalette::HighlightedText`; for inactive or disabled content use the corresponding `QPalette::ColorGroup`. Preserve these state distinctions in both modes.

If a component already uses QSS, generate its color substitutions through `Colors::color()` and `Colors::css()`. The latter preserves alpha; `QColor::name()` alone does not. Do not layer independent hard-coded QSS colors over the application palette. Rebuild color substitutions on `QEvent::PaletteChange` and update custom drawing/caches. A mode switch is notified even when the two base palettes happen to match.

## Standalone programs

The Experience build installs a small **static**, relocatable SDK as `ExperienceColors::Runtime`. It has no runtime dependency on Explorer or on loading the Experience addon. It depends on the same Qt Widgets, KF6 Config and ColorScheme libraries used by the applications.

```cmake
find_package(ExperienceColors CONFIG REQUIRED)
target_link_libraries(my_gui PRIVATE ExperienceColors::Runtime)
```

```cpp
#include <runtime.h>
QApplication app(argc, argv);
WinixExplorer::Colors::initialize(); // once, before creating GUI widgets
```

Copy and the standalone Preview use this SDK when found at configure time. Without it they remain buildable and use native System colors; Copy's fallback has no product color literals. Build/install Experience first, then provide its install prefix through `CMAKE_PREFIX_PATH` (or `ExperienceColors_DIR`) when configuring those applications. Rebuild a standalone consumer after editing the snapshot or runtime because the SDK is static. Hosted Preview widgets inherit Explorer's policy without linking the runtime a second time.

## Scope

This policy covers interface backgrounds, normal/secondary/disabled/selected text, controls, menus, focus/hover states, borders, checkboxes, storage bars and Copy progress/log graphics. Native colors come from the desktop even when custom layout and drawing geometry remain in System.

In Dark, the file-view drag-selection rectangle uses a Windows-like blue border (`#0078d7`) and the same blue at 64/255 opacity (about 25%) for its translucent fill. Both the active rectangle and its release fade use the central `selection.bandBorder` / `selection.bandFill` tokens. System and a missing Experience provider keep the native style's rectangle. The touch hold indicator and the separate Selection Mode setting keep their existing behavior.

File-item panels in Dark use `item.hover` (`#343434`) / `item.hoverBorder` (`#333333`) and `item.selected` (`#505050`) / `item.selectedBorder` (`#505050`). The fills follow the supplied Windows reference captures; the selected edge now matches its fill at the user's request, removing the contrasting outline. `KItemListWidget::drawItemStyleOption()` fills the existing selection rectangle with a square one-logical-pixel edge; selected items retain their uniform background while hovered. Focused and unfocused items use the same Dark panel colors. Hover-only panels retain their existing opacity handling and cache. System and a missing provider delegate to the original native primitive. This file-view override leaves the shared palette's Highlight role and other controls unchanged.

Multicolor artwork, application branding, file icons, thumbnails and the contents of images/documents are content rather than interface palette roles. Preview's image-background and spreadsheet-background preferences continue to control that content. Embedded terminal output keeps its Konsole profile, just as document content keeps its formatting. The optional Winix-style Explorer caption uses `titlebar.background`, `titlebar.text`, `titlebar.inactiveText`, `titlebar.disabled`, `titlebar.hover`, `titlebar.pressed`, `titlebar.closeHover` and `titlebar.closePressed`. Dark matches the Ribbon top strip with Windows-shaped controls; System uses palette fallbacks. Native window-manager decorations and external applications remain controlled by their owners.

In Dark, the inline name editor retains the selected item's background, uses a square one-logical-pixel white frame, and highlights the selected name in blue with white letters. `rename.border`, `rename.selection` and `rename.selectedText` own these colors. Only this editor receives the text-selection override; System and a missing provider restore native drawing. Palette notifications refresh an already-open editor when switching modes.

Tree branch hover in Dark uses the existing `ribbon.accent` role, matching the Ribbon tab underline. The native highlight color's alpha is retained, and the native branch renderer continues to apply its own opacity, contrast blending and antialiasing. Resting branches, System mode and a missing provider keep their original colors. No additional token or preference is needed.

## Verification

In Dark, the Experience scrollbar proxy draws neutral thumbs for the host's Places, file-view and Preview targets. `scrollbar.thumb`, `scrollbar.hover` and `scrollbar.disabled` own the colors; hover/drag thickness is a drawing-only 2-logical-pixel increase. System still delegates to the existing Breeze drawing. The palette snapshot's global blue decoration/hover colors are unchanged because other controls still use them. `experience-scrollbar-test` covers the state, direction, scale and native-fallback contract; see [the Experience instructions](../explorer-experience/README.md#dark-scrollbar-feedback).

`experience-color-test` checks all 66 captured displayed RGBA palette values and the Dark tokens, ignoring desktop changes in Dark, complete native palette roles in System, live desktop changes (including semantic-only changes), named-only native schemes, existing/new windows, draft/Cancel/Apply/Defaults behavior, read-only save failures, a second process and LTR/RTL settings captures. Run it in private XDG directories, set `QT_QPA_PLATFORM=offscreen`, and supply `WINIX_COLOR_SHOTS`. Never point the test at the real desktop configuration.

The host/addon render checks and before/after references are retained in `work/qa-central-colors-20261121/`. Recheck the native menu selection/text pair, file selection, checkboxes, empty Preview, Details, This PC, text fields and Copy in Dark and with both light and custom System palettes after changing the renderer or SDK.

## Captured product tokens

| Role | Dark value |
|---|---|
| `ribbon.tabs` | `#202020` |
| `ribbon.surface` | `#262626` |
| `ribbon.field` | `#1b1b1b` |
| `ribbon.text` | `#f3f3f3` |
| `ribbon.muted` | `#c4c4c4` |
| `ribbon.disabled` | `#858585` |
| `ribbon.line` | `#383838` |
| `ribbon.navigationLine` | `#80383838` |
| `ribbon.fieldline` | `#515151` |
| `ribbon.hover` | `#373737` |
| `ribbon.selected` | `#444444` |
| `ribbon.accent` | `#19a7ff` |
| `menu.background` | `#2c2c2c` |
| `menu.border` | `#4b4b4b` |
| `menu.hover` | `#414141` |
| `menu.text` | `#ffffff` |
| `menu.disabled` | `#969696` |
| `menu.separator` | `#404040` |
| `choice.separator` | `#404040` |
| `storage.track` | `#a8a8a8` |
| `storage.used` | `#26a0da` |
| `storage.low` | `#da2626` |
| `checkbox.checked` | `#0099ff` |
| `checkbox.tick` | `#002440` |
| `selection.bandBorder` | `#0078d7` |
| `selection.bandFill` | `#400078d7` |
| `item.hover` | `#343434` |
| `item.hoverBorder` | `#333333` |
| `item.selected` | `#505050` |
| `item.selectedBorder` | `#505050` |
| `rename.border` | `#ffffff` |
| `rename.selection` | `#0078d7` |
| `rename.selectedText` | `#ffffff` |
| `breadcrumb.hover` | `#17ffffff` |
| `sidebar.actionHover` | `#38808080` |
| `scrollbar.thumb` | `#303030` |
| `scrollbar.hover` | `#4a4a4a` |
| `scrollbar.disabled` | `#282828` |
| `winixcopy.body` | `#2b2b2b` |
| `winixcopy.text` | `#ffffff` |
| `winixcopy.errorText` | `#f28b82` |
| `winixcopy.border` | `#4d4d4d` |
| `winixcopy.progress` | `#0e66f0` |
| `winixcopy.success` | `#249d50` |
| `winixcopy.progressEnd` | `#1e87f8` |
| `winixcopy.error` | `#e74856` |
| `winixcopy.paused` | `#f9df00` |
| `winixcopy.closeHover` | `#c42b1c` |
| `winixcopy.buttonHover` | `#414141` |
| `winixcopy.disabled` | `#616161` |
| `winixcopy.caption` | `#1c2127` |
| `winixcopy.historyCircle` | `#eeeeee` |
| `winixcopy.historyOutline` | `#9c9c9c` |
| `winixcopy.historyInk` | `#606060` |
| `winixcopy.ringTrack` | `#3b444c` |
| `winixcopy.track` | `#404040` |
| `winixcopy.graph` | `#2c2c2c` |
| `winixcopy.completedTint` | `#3c71a9` |
| `winixcopy.grid` | `#363636` |
| `winixcopy.curve` | `#3c71a9` |
| `winixcopy.fillTop` | `#224e78` |
| `winixcopy.fillMiddle` | `#284260` |
| `winixcopy.fillBottom` | `#232f3e` |
| `winixcopy.edge` | `#7c7c7c` |
| `winixcopy.separator` | `#484848` |
| `winixcopy.log` | `#141414` |
| `winixcopy.logHeader` | `#b8b8b8` |
