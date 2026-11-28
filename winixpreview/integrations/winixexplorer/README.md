# Winix Explorer integration

This optional plugin supplies the Quick Preview panel and its settings page. Build the shared Winix Preview library first, then this module using the [local build instructions](../../../docs/building.md). Reconstruct the host from the consolidated host patch and canonical additions as described in [source reconstruction](../../../docs/reassemble.md). Rebuild the host, Winix Preview Widgets, and this plugin together, install them, and restart Winix Explorer.

**Configure Winix Explorer… → Winix → Winix Preview** opens the preview settings tab alongside This PC, Experience (when installed), and Winix Copy. The preview toolbar's **Settings** button selects Winix and this tab in the parent window's settings dialog. Existing drafts remain intact when the button is clicked again. Apply/OK save the same Winix Preview preferences and update live previews; Cancel discards pending edits. Defaults only changes the draft. A failed save keeps the dialog open on Winix Preview with an error message.

The host uses the optional `org.winix.PreviewSettings/1.0` extension without linking to Winix Preview. The existing `org.winix.PreviewPanel/1.0` interface remains compatible. An older plugin on the new host retains its standalone settings dialog; the updated plugin on an older host does the same. Removing the optional module removes its panel and settings tab after restarting. The standalone Winix Preview viewer also keeps its own dialog, sharing the reusable `WinixPreview::SettingsWidget`.

Run the settings integration checks against a host configured with `BUILD_TESTING=ON` and Unix Makefiles:

```sh
cmake --build work/build-host --target thispcnavigationtest
dbus-run-session -- python3 winixpreview/integrations/winixexplorer/tests/run-settings-integration.py \
  work/build-host work/install-winixpreview-plugin/plugins work/qa-preview-settings \
  work/install-ribbon/plugins
```

The runner links to the host's existing test libraries and uses isolated temporary profiles. It checks an absent plugin, the fifth page and icon, left-to-right/right-to-left layout, direct preview routing and dialog reuse, Apply/OK/Cancel/Defaults, fresh-process persistence, and recovery from a failed settings save. Supplying the final Ribbon argument adds the same checks with Ribbon loaded. Screenshots and logs go to the requested artifact directory. The shared library's widget tests cover standalone settings, changes across live previews, and drafts surviving settings changes from another window.

## Switch between Preview and Details

When both panes are available and at least one item is selected, an icon-only button with two opposing arrows appears at the physical top right. In both panes its 26×26 logical-pixel hit area is anchored eight logical pixels from the content's top and right edges, independently of toolbar/heading margins, height, scroll position and text direction. The header reserves space so its controls cannot overlap the switch. It switches to the other pane in the same dock position and at the same width (subject to native minimum sizes), preserves the selected files, and updates the existing panel actions used by menus and Ribbon. The tooltip and accessible name identify the destination. Clearing the selection hides both controls; hovering an item does not count as selection. Selected folders, multiple selections, a failed preview or collapsed file information retain the switch.

The host owns the two actions, their visibility based on the active file view's selection, and docking behavior. It shares the panes' base minimum size and preserves both width and height when switching, so replacing a small dock does not move the corner. The optional `PreviewPaneSwitch/1.0` adapter interface forwards the action to `PreviewWidget::setPaneSwitchAction()`. Both pane widgets observe action changes and resize to keep the corner position fixed; Preview treats the host action's visibility independently of its previewable URL, so selected folders and multiple items still have a switch. The original panel/settings interfaces remain compatible: an older plugin or host has no switch control. Standalone Preview has no switch button. Without Experience, the native Information panel also supports the control. No preference, shortcut, renderer or file operation is added.

Rebuild/install the Preview Widgets library and header, the Preview integration plugin, and the host executable together, then fully reopen Winix Explorer. The host change is retained in the consolidated patch; the extension header, vector icon engine and integration test are readable canonical additions.

After building the host `paneswitchtest` target, run from the project root:

```sh
python3 winixpreview/integrations/winixexplorer/tests/run-pane-switch.py \
  work/build-host work/install-winixpreview-plugin/plugins work/qa-pane-switch \
  --preview-prefix work/install-winixpreview \
  --experience-plugins work/install-explorer-experience/plugins \
  --ribbon-plugins work/install-ribbon/plugins
```

Add `--platform wayland` for the native desktop session or `--scale 1.25` for fractional-scale checks. Omit Experience/Ribbon arguments to test the native panel. To test removal or a legacy plugin, pass its plugin directory with `--expect-switch 0 --optional-only`. The runner uses disposable XDG configuration/data/cache/state and a separate D-Bus session; screenshots and the Qt test report go to the requested output directory.
