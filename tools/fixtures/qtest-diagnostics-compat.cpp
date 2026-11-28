// SPDX-FileCopyrightText: 2026 JokanderX
// SPDX-License-Identifier: GPL-3.0-or-later
#include <QtTest/qtestcase.h>

// Qt 6.8.3's QTRY macros call an internal formatting helper absent from newer
// QtTest releases. Link this into QA executables only. Assertions, retry limits
// and failure outcomes retain the original QTest implementation; the tested
// application and installed libraries receive no shim or environment override.
#if QT_VERSION == QT_VERSION_CHECK(6, 8, 3)
QT_BEGIN_NAMESPACE
namespace QTest::Internal
{
QString formatTryTimeoutDebugMessage(q_no_char8_t::QUtf8StringView expression, int timeout, int actual)
{
    return QStringLiteral("Condition %1 became true after %2 ms, exceeding its %3 ms timeout.")
        .arg(QString::fromUtf8(expression.data(), expression.size())).arg(actual).arg(timeout);
}
}
QT_END_NAMESPACE
#endif
