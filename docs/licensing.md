# Licenses and attribution

Winix Explorer's combined application is distributed under **GNU GPL version 3 or later (GPL-3.0-or-later)**. JokanderX is its founder and developer. The root [LICENSE](../LICENSE) supplies the GPL version 3 text. Original KDE Dolphin authors and all third-party contributors retain their copyrights and notices.

This selects an existing later-version option in Dolphin's GPL-2.0-or-later code, consistent with the Free Software Foundation's [GPL compatibility explanation](https://www.gnu.org/licenses/gpl-faq.html#v2v3Compatibility). Files with alternative GPL-2.0-only OR GPL-3.0-only terms use the GPL version 3 option for this distribution. LGPL version 2 permits conversion to ordinary GPL version 2 or later under section 3, and LGPL/BSD/MIT terms and other specific notices remain recorded with the material. This is a distribution license for the combined application, not a replacement of every individual file's original license.

| Material | Existing terms and notices |
| --- | --- |
| Original Dolphin host and host files marked GPL-2.0-or-later | GPL version 2 or later; upstream notices remain in reconstructed source. [GPL text](../LICENSES/GPL-2.0-or-later.txt) |
| This PC, Ribbon, Context Menu and Experience files marked GPL-2.0-or-later | GPL version 2 or later, as recorded by their SPDX notices |
| Private Bubblewrap 0.13.1 | LGPL-2.1-or-later; complete unmodified [source and notices](../winixpreview/vendor/bubblewrap/README.md), pinned build recipe and installed license texts |
| Private FFmpeg 7.1.5 decode libraries in combined DEB/RPM packages | Corresponding source, LGPL notices and configure recipe accompany each binary; pinned inputs and build options are recorded in [the recipe](../tools/bundled-ffmpeg.json) |
| Winix Preview | GPL-3.0-or-later; [component license](../winixpreview/LICENSE) |
| Adapted KDE Places/thumbnail/checksum code | Individual LGPL/BSD notices and license files retained with the code |
| Shared icons and application branding | Per-asset GPL/LGPL/MIT terms in the [icon attribution](../changes/additions/assets/icons/ATTRIBUTION.txt), [license texts](../changes/additions/assets/icons/licenses/) and [branding provenance](../changes/additions/assets/branding/README.md) |
| Downloaded Office engines | Pinned source URLs/digests and installed upstream license texts in the Preview CMake recipes; DocBoss and Calamine notices are retained alongside their adapters |

The application icon is byte-identical to the pinned Win11 icon theme's `src/apps/scalable/file-manager.svg`, whose theme declares GPL version 3. The three formerly unverified mobile-device assets have been replaced with attributed artwork from that same pinned theme. Resource aliases remain stable.

Preserve all copyright, attribution and license files when redistributing source or binaries. Check the notices of every component actually included in a binary package; the presence of a root license is not permission to discard other terms. Windows, Microsoft, Apple and KDE product names remain their owners' marks and do not imply affiliation.
