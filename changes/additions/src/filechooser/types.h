// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QDBusArgument>
#include <QDBusMetaType>
#include <QList>
#include <QString>

namespace WinixChooser
{
struct Pattern { uint type; QString value; };
using Patterns = QList<Pattern>;
struct Filter { QString name; Patterns patterns; };
using Filters = QList<Filter>;
struct ChoiceValue { QString id; QString label; };
using ChoiceValues = QList<ChoiceValue>;
struct Choice { QString id; QString label; ChoiceValues values; QString selected; };
using Choices = QList<Choice>;
using SelectedChoices = QList<ChoiceValue>;

inline QDBusArgument &operator<<(QDBusArgument &a, const Pattern &v) { a.beginStructure(); a << v.type << v.value; a.endStructure(); return a; }
inline const QDBusArgument &operator>>(const QDBusArgument &a, Pattern &v) { a.beginStructure(); a >> v.type >> v.value; a.endStructure(); return a; }
inline QDBusArgument &operator<<(QDBusArgument &a, const Filter &v) { a.beginStructure(); a << v.name << v.patterns; a.endStructure(); return a; }
inline const QDBusArgument &operator>>(const QDBusArgument &a, Filter &v) { a.beginStructure(); a >> v.name >> v.patterns; a.endStructure(); return a; }
inline QDBusArgument &operator<<(QDBusArgument &a, const ChoiceValue &v) { a.beginStructure(); a << v.id << v.label; a.endStructure(); return a; }
inline const QDBusArgument &operator>>(const QDBusArgument &a, ChoiceValue &v) { a.beginStructure(); a >> v.id >> v.label; a.endStructure(); return a; }
inline QDBusArgument &operator<<(QDBusArgument &a, const Choice &v) { a.beginStructure(); a << v.id << v.label << v.values << v.selected; a.endStructure(); return a; }
inline const QDBusArgument &operator>>(const QDBusArgument &a, Choice &v) { a.beginStructure(); a >> v.id >> v.label >> v.values >> v.selected; a.endStructure(); return a; }
void registerTypes();
}
Q_DECLARE_METATYPE(WinixChooser::Pattern)
Q_DECLARE_METATYPE(WinixChooser::Patterns)
Q_DECLARE_METATYPE(WinixChooser::Filter)
Q_DECLARE_METATYPE(WinixChooser::Filters)
Q_DECLARE_METATYPE(WinixChooser::ChoiceValue)
Q_DECLARE_METATYPE(WinixChooser::ChoiceValues)
Q_DECLARE_METATYPE(WinixChooser::Choice)
Q_DECLARE_METATYPE(WinixChooser::Choices)
