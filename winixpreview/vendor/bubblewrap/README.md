# Private Bubblewrap source

The unmodified **0.13.1** upstream source archive is shipped here so the sandbox
build does not depend on a distribution's Bubblewrap package or a network fetch.
[Source provenance](source.json) records its release URL, version and SHA-256.
The same digest is enforced by [the CMake build](../../cmake/Bubblewrap.cmake)
and the repository's public-source checker. The archive includes the complete
upstream source, notices and tests; its original artwork is upstream source
material, not application artwork.

Meson and Ninja build the private `winixpreview-bwrap` executable. Only that
executable is installed alongside the worker; upstream system executables,
completion scripts and sysctl files are not installed. SELinux support remains
enabled. The build preserves upstream kernel fallbacks and does not enable
setuid or the `--not-a-security-boundary` option.

Upstream declares LGPL-2.1-or-later; preserve [LICENSE](LICENSE),
[COPYING](COPYING), [COPYING.LIB](COPYING.LIB) and [source-file notices](NOTICE). Binary
packages carry these license texts and provenance under
`share/doc/winixpreview/bubblewrap/`; matching application source distributions
include this complete archive and the build recipe.

Updates require reviewing the upstream release and security advisories, replacing
the archive and both enforced digests, updating the version regression and
rerunning the sandbox and package lifecycle checks. Winix maintainers own the
security-update schedule for this private copy.
