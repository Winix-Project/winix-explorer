# KDE thumbnail worker

These files come from the `thumbnail/` directory in KDE kio-extras 25.04.3. The Debian source archive `kio-extras_25.04.3.orig.tar.xz` has SHA-256 `f0b630639e4766ce85b9f8444b5b877fc3b40e09ec2fceb0d961eff4914d3fc8`. The worker sources use LGPL-2.0-or-later and the image filters use BSD-2-Clause. [Upstream source](https://github.com/KDE/kio-extras/tree/v25.04.3/thumbnail) · [License texts](LICENSES/)

The change in `ThumbnailProtocol::thumbForDirectory()` selects the bundled Win11 folder SVG as the base pixmap. The worker still delegates content rendering to KDE thumbnail providers. When updating the vendored files, carry forward the base pixmap change and test directory previews, regular file previews, and hover sequences with the target KIO release.
