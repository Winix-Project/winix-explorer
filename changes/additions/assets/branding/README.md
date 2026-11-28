# Application artwork

`org.winix.Explorer.svg` is byte-identical to `src/apps/scalable/file-manager.svg` from the [Win11 icon theme at revision a5b460a407da143b32f19a503d7fcebb3edf2371](https://github.com/yeyushengfan258/Win11-icon-theme/blob/a5b460a407da143b32f19a503d7fcebb3edf2371/src/apps/scalable/file-manager.svg). The theme declares GPL version 3; its authors/attribution and [GPL text](../icons/licenses/GPL-3.0.txt) are retained. This finding supplies the provenance missing from the earlier local import.

The size-prefixed PNG files are exports of that application SVG, not screenshots or personal images. The host embeds the SVG and installs the exports under its application icon ID. The earlier local logo archive is excluded from public source because it is not part of the active build or the reviewed artwork set.

To regenerate a PNG, use `gdk-pixbuf-thumbnailer -s SIZE org.winix.Explorer.svg SIZE-apps-org.winix.Explorer.png` from this directory, using one of the existing sizes. Review metadata before publication.

`winix-logo-main.svg` is the suite mark supplied by the project owner for the Winix settings entry. It is embedded with the shared icon resources and displayed at the native settings-sidebar size. The dialog retains the SVG proportions and uses the current normal, selected and disabled text colors, including after a palette change. This mark is independent of the application icon above.
