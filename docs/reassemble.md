# Reconstruct the host

The host is based on Debian 13's Dolphin source package `4:25.04.3-1+deb13u1`. The [input manifest](../tools/source-inputs.json) records exact filenames, HTTPS origin and SHA-256 values. The active host patch is [winixexplorer-host.patch.xz](../changes/patches/winixexplorer-host.patch.xz); readable canonical additions are under [changes/additions](../changes/additions/). Do not apply historical topic patches on top.

```sh
python3 tools/reconstruct-host.py --download
```

This fetches missing verified inputs into `work/downloads`, extracts Debian's patched source, applies the consolidated patch and overlays canonical additions into `work/source`. It refuses an existing output and refuses mismatched cached inputs rather than silently replacing them. `--download` is explicit: without it, reconstruction uses existing inputs only. Extraction does not install packages, build code or change desktop state.

For another output or an offline cache:

```sh
python3 tools/reconstruct-host.py --inputs-dir /path/to/verified-inputs --output work/reconstructed-host
python3 tools/reconstruct-host.py --inputs-dir /path/to/verified-inputs --verify-only
```

The Debian `.dsc` signature is not independently verified by this tool; exact pinned input digests are its verification mechanism. Keep the manifest reviewable when updating upstream. `dpkg-source` and `git` must be installed. Debian Quilt bookkeeping under `.pc` is excluded from effective-source comparisons.

When changing a canonical addition, update its readable original and the generated mirror used for a local build. When changing another reconstructed host file, regenerate the consolidated patch with `tools/update-host-patch.py` and verify a fresh reconstruction before proposing the change. See [building](building.md) and [testing](testing.md).
