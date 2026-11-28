# Private Recycle Bin settings module

Derived from Debian `kio-extras` source package `4:25.04.3-1`, `kcms/trash/kcmtrash.{cpp,h}`, originally by Tobias Koenig, GPL-2.0-or-later. The original source SHA-256 values are:

- `kcmtrash.cpp`: `966ea6fa886828b9822115c60948438966932297735f7dbe88ba0c6d0a13abc4`
- `kcmtrash.h`: `39309f9a33ea8362ba3678a5990bdfab362be091a4dab0cf7196b9728db87e25`

The retained copy is compiled into Winix Explorer's private host library, without installing or replacing a KDE control module. It retains the native controls, settings keys and `kio-extras_kcms` translation catalog. The separate KCModule object is owned by the page. Its discovery job is parented to the module and its completion connection has an explicit receiver context, so quick page destruction cancels/disconnects it. Save/Defaults guard incomplete initialization; an early Defaults request is applied to the form when discovery finishes. Empty/failed discovery displays an error instead of dereferencing missing controls.

The upstream factory registration is removed and the class is renamed to avoid native plugin symbol collisions. Source reconstruction overlays these readable additions. The host patch lists the sources and instantiates the private module. The suite's British English Recycle Bin catalog adaptation still applies. `recyclebintranslationtest` verifies fast settings destruction and native labels in the base/all-plugin cases.
