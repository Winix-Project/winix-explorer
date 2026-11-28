# Recycle Bin naming

Winix Explorer uses **Recycle Bin** for the former British English bin label,
including Places, tab/window captions, breadcrumbs, settings, commands, status
text, tooltips, help and native KIO confirmation dialogs. Other languages keep
their translated names. The address remains `trash:/`, with the native KIO
storage, restore, confirmation and permission behavior.

The host's British English catalog retains its original message IDs and replaces
the translated wording. Context Menu's command profiles, Arabic catalog keys,
review tables and tests use the corresponding Recycle Bin commands. The two
bundled SVG resources are `places/RecycleBin-empty.svg` and
`places/RecycleBin-full.svg`; their stable `user-trash` aliases remain available.

## KDE translation isolation

`src/trash/recyclebintranslations.cpp::initializeTranslations()` runs in the
Explorer executable before QApplication and the first framework translation
lookup. It reads the installed British English `kio6`, `kconfigwidgets6` and
`kio-extras_kcms` catalogs and writes private, process-lifetime copies through
QTemporaryDir. It changes only translated values, retaining keys, contexts,
plural variants, metadata and unrelated messages. The GNU MO reader accepts
either byte order and rejects invalid tables and string bounds.

KI18n's `addDomainLocaleDir()` registers these copies in this process. The copies
are never installed under a shared locale directory or added to XDG_DATA_DIRS;
other applications and launched child processes keep their original catalogs.
No global bookmark name, locale preference or system translation is rewritten.
File names and other user arguments are substituted after translation and remain
literal. Missing or invalid framework catalogs retain native fallback behavior.

When a launcher supplies `LC_ALL=C` or `C.UTF-8` together with an explicit
`LANGUAGE`, gettext otherwise disables those catalogs even though KI18n selects
the requested language. After Qt initializes its locale, Explorer activates an
available locale for the process's `LC_MESSAGES` category from that language
list. Numeric/date categories and environment variables remain unchanged, so
children retain their original locale settings. This startup adjustment is
enabled only by Explorer's explicit initialization call. If none of the requested
message locales is installed, native fallback remains in effect; install/generate
the desired UTF-8 locale for a translated desktop. Stored system bookmarks can
keep their native `Trash` title: Places, breadcrumbs, captions and history use
the translated display name without editing the shared bookmarks file.

The registration deliberately belongs to the Explorer executable, rather than
the optional plugin or the reusable part: loading an addon in Plasma or another
KDE application must not register these overrides in that application's process.
The Context Menu integration harness explicitly initializes the same policy in
its isolated test process.

## Settings ownership

Explorer compiles a private, maintained copy of the KDE Recycle Bin settings
form from Debian KIO Extras 25.04.3. It retains the native controls, `ktrashrc`
keys, authorization check and `kio-extras_kcms` catalog. The page owns the
KCModule object as well as its widget, and the asynchronous location-discovery
job has an explicit receiver context and owner. Closing Settings immediately
cancels/disconnects that work. An early Defaults request is staged until the form
is ready; Apply before initialization does not rewrite settings. Failed discovery
shows an error. No system control module is replaced. [Source and provenance](../changes/additions/src/settings/trash/README.md).

## Desktop

Winix Desktop carries its own command profiles and labels, independently of
Explorer. It presents Recycle Bin commands locally. Its bin-background command
uses a named proxy bound to the original native Empty action, preserving enabled
state and callbacks without rewriting Plasma's original action or catalogs.
Plasma-owned dialogs and external KDE applications retain their native wording.

## Verification

Build `winixexplorer` and `recyclebintranslationtest` in the host build, compile
the edited British English catalog with `msgfmt --check`, then run the test with
`LANG=en_GB.UTF-8 LC_ALL=en_GB.UTF-8 LANGUAGE=en_GB`. XDG_DATA_DIRS must include a
share directory containing the rebuilt `locale/en_GB/LC_MESSAGES/winixexplorer.mo`.
The suite isolates all writable XDG directories and checks both MO byte orders,
malformed input, native framework translations, plural text, literal file names,
real host captions/breadcrumb/settings and a cancelled native move confirmation.
It checks the real Places model, its original-label role, the unchanged stored
system-bookmark title and unrelated user bookmark labels. CTest runs the same
suite as `recyclebintranslationcposixtest` under `C.UTF-8` with `LANGUAGE=en_GB:en`,
including unchanged environment variables and numeric/date locale categories.
It also checks that Arabic stays localized. Run with `QT_QPA_PLATFORM=offscreen`
or the native `wayland` platform; `WINIX_RECYCLE_BIN_SHOTS` selects a capture
directory. A separate process without initialization remains the KDE control.

Historical QA directory names are retained in the rollback archive; current Markdown links point to their verified locations. The normalizer and regression fixtures necessarily retain the
old spelling as input; they do not expose it as a command label.
