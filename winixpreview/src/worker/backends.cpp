// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"

namespace WinixPreview {
QList<BackendDescriptor> backendRegistry()
{
    return {pdfBackend(),
#if WINIXPREVIEW_WITH_DOCBOSS
        docbossBackend(),
#endif
#if WINIXPREVIEW_WITH_POWERPOINT
        powerpointBackend(),
#endif
#if WINIXPREVIEW_WITH_CALAMINE
        spreadsheetBackend(),
#endif
        markdownBackend(), epsBackend(), imageBackend(), fontBackend(), ebookBackend(),
        comicBackend(), archiveBackend(),
#if WINIXPREVIEW_WITH_MAGICK
        magickBackend(),
#endif
        mediaBackend(), textBackend(), hexBackend()};
}
}
