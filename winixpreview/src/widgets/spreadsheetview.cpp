// SPDX-License-Identifier: GPL-3.0-or-later
#include "spreadsheetview.h"
#include "../spreadsheetprotocol.h"
#include <winixpreview/session.h>
#include <QAbstractTableModel>
#include <QCache>
#include <QColor>
#include <QEvent>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPalette>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTabBar>
#include <QTableView>
#include <QVBoxLayout>
#include <limits>
#include <memory>

namespace WinixPreview {
namespace {
using namespace Spreadsheet;
constexpr int CachedTiles = 64;

QString columnName(int column)
{
    QString name;
    do {
        name.prepend(QChar(static_cast<char16_t>(u'A' + column % 26)));
        column = column / 26 - 1;
    } while (column >= 0);
    return name;
}

struct SheetCell {
    QString text;
    int flags = 0;
    QRgb foreground = 0;
    QRgb background = 0;
    QRgb sourceForeground = 0;
    QRgb sourceBackground = 0;
};
using Tile = QList<SheetCell>;
}

class SpreadsheetView::Model final : public QAbstractTableModel {
public:
    explicit Model(QObject *parent, QFont font) : QAbstractTableModel(parent), m_font(std::move(font)) {}

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_rows; }
    int columnCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_columns; }

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (role != Qt::DisplayRole) { return {}; }
        return orientation == Qt::Horizontal ? columnName(section) : QString::number(section + 1);
    }

    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid()) { return {}; }
        const int row = index.row();
        const int column = index.column();
        const auto tile = m_tiles.object({row / TileRows, column / TileColumns});
        if (!tile) { return {}; }

        const auto &cell = tile->at((row % TileRows) * TileColumns + column % TileColumns);
        switch (role) {
        case Qt::DisplayRole:
            return cell.text;
        case Qt::FontRole: {
            if ((cell.flags & (Bold | Italic)) == 0) { return {}; }
            QFont font = m_font;
            font.setBold(cell.flags & Bold);
            font.setItalic(cell.flags & Italic);
            return font;
        }
        case Qt::ForegroundRole: {
            const auto color = m_whiteBackground ? cell.sourceForeground : cell.foreground;
            if (color) { return QColor::fromRgba(color); }
            return m_whiteBackground ? QVariant(QColor(Qt::black)) : QVariant();
        }
        case Qt::BackgroundRole: {
            const auto color = m_whiteBackground ? cell.sourceBackground : cell.background;
            return color ? QVariant(QColor::fromRgba(color)) : QVariant();
        }
        case Qt::TextAlignmentRole:
            if (cell.flags & AlignCenter) { return int(Qt::AlignCenter); }
            if (cell.flags & AlignLeft) { return int(Qt::AlignLeft | Qt::AlignAbsolute | Qt::AlignVCenter); }
            if (cell.flags & AlignRight || cell.text.isRightToLeft()) {
                return int(Qt::AlignRight | Qt::AlignAbsolute | Qt::AlignVCenter);
            }
            return int(Qt::AlignLeft | Qt::AlignAbsolute | Qt::AlignVCenter);
        default:
            return {};
        }
    }

    void setWhiteBackground(bool enabled) { m_whiteBackground = enabled; }

    void clear()
    {
        beginResetModel();
        m_rows = 0;
        m_columns = 0;
        m_tiles.clear();
        endResetModel();
    }

    bool hasTile(int row, int column) const { return m_tiles.contains({row / TileRows, column / TileColumns}); }

    void supply(int row, int column, int rows, int columns, std::unique_ptr<Tile> tile)
    {
        if (rows > m_rows) {
            beginInsertRows({}, m_rows, rows - 1);
            m_rows = rows;
            endInsertRows();
        }
        if (columns > m_columns) {
            beginInsertColumns({}, m_columns, columns - 1);
            m_columns = columns;
            endInsertColumns();
        }
        m_tiles.insert({row / TileRows, column / TileColumns}, tile.release());
        if (row < m_rows && column < m_columns) {
            Q_EMIT dataChanged(index(row, column),
                index(qMin(m_rows, row + TileRows) - 1, qMin(m_columns, column + TileColumns) - 1));
        }
    }

private:
    int m_rows = 0;
    int m_columns = 0;
    bool m_whiteBackground = false;
    QFont m_font;
    QCache<QPair<int, int>, Tile> m_tiles{CachedTiles};
};

SpreadsheetView::SpreadsheetView(Session &session, QWidget *parent)
    : QWidget(parent), m_session(session), m_table(new QTableView(this)), m_tabs(new QTabBar(this)),
      m_model(new Model(m_table, m_table->font()))
{
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_table, 1);
    layout->addWidget(m_tabs);
    m_table->setObjectName(QStringLiteral("previewSpreadsheet"));
    m_table->setAccessibleName(tr("Worksheet cells"));
    m_table->setModel(m_model);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setWordWrap(false);
    m_table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->setLayoutDirection(Qt::LeftToRight);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_table->horizontalHeader()->setDefaultSectionSize(128);
    m_table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_table->verticalHeader()->setDefaultSectionSize(m_table->fontMetrics().height() + 8);
    m_table->viewport()->installEventFilter(this);
    m_tabs->setObjectName(QStringLiteral("previewWorksheets"));
    m_tabs->setAccessibleName(tr("Worksheets"));
    m_tabs->setShape(QTabBar::RoundedSouth);
    m_tabs->setExpanding(false);
    m_tabs->setUsesScrollButtons(true);
    m_tabs->setElideMode(Qt::ElideNone);
    m_update.setSingleShot(true);
    connect(&m_update, &QTimer::timeout, this, &SpreadsheetView::requestVisible);
    connect(m_table->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { m_update.start(); });
    connect(m_table->horizontalScrollBar(), &QScrollBar::valueChanged, this, [this] { m_update.start(); });
    connect(m_tabs, &QTabBar::currentChanged, this, [this] {
        m_model->clear();
        m_table->scrollToTop();
        m_table->horizontalScrollBar()->setValue(0);
        m_update.start();
    });
}

void SpreadsheetView::setWhiteBackground(bool enabled)
{
    m_model->setWhiteBackground(enabled);
    QPalette palette;
    if (enabled) { palette.setColor(QPalette::Base, Qt::white); }
    m_table->viewport()->setPalette(palette);
    m_table->viewport()->update();
}

bool SpreadsheetView::open(const QJsonObject &metadata)
{
    const auto sheets = metadata.value("sheets").toArray();
    if (sheets.isEmpty() || sheets.size() > MaxSheets) { return false; }
    for (const auto &sheet : sheets) {
        const auto name = sheet.toString();
        if (name.isEmpty() || name.toUtf8().size() > 96) { return false; }
    }
    clear();
    const QSignalBlocker blocker(m_tabs);
    for (const auto &sheet : sheets) {
        m_tabs->addTab(sheet.toString().replace(QStringLiteral("&"), QStringLiteral("&&")));
    }
    m_tabs->setCurrentIndex(0);
    m_update.start();
    return true;
}

void SpreadsheetView::clear()
{
    m_pendingSheet = -1;
    m_model->clear();
    const QSignalBlocker blocker(m_tabs);
    while (m_tabs->count()) { m_tabs->removeTab(m_tabs->count() - 1); }
    m_update.stop();
}

bool SpreadsheetView::eventFilter(QObject *object, QEvent *event)
{
    if (object == m_table->viewport() && (event->type() == QEvent::Resize || event->type() == QEvent::Show)) {
        m_update.start();
    }
    return QWidget::eventFilter(object, event);
}

void SpreadsheetView::requestTile(int sheet, int row, int column)
{
    m_pendingSheet = sheet;
    m_pendingTile = QPoint(column, row);
    m_session.request({{"op", "spreadsheet-cells"}, {"sheet", sheet}, {"row", row}, {"column", column},
        {"sourceColors", true}});
}

void SpreadsheetView::requestVisible()
{
    const int sheet = m_tabs->currentIndex();
    if (!isVisible() || sheet < 0 || m_pendingSheet >= 0) { return; }
    const int rows = m_model->rowCount();
    const int columns = m_model->columnCount();
    if (!rows || !columns) {
        requestTile(sheet, 0, 0);
        return;
    }

    const auto viewport = m_table->viewport();
    const int top = qMax(0, m_table->rowAt(0));
    const int bottom = m_table->rowAt(viewport->height() - 1);
    const bool rtl = m_table->layoutDirection() == Qt::RightToLeft;
    const int leading = m_table->columnAt(rtl ? viewport->width() - 1 : 0);
    const int trailing = m_table->columnAt(rtl ? 0 : viewport->width() - 1);
    const int lastRow = bottom < 0 ? rows - 1 : bottom;
    const int lastColumn = trailing < 0 ? columns - 1 : trailing;
    int visibleTiles = 0;
    for (int row = top / TileRows * TileRows; row <= lastRow; row += TileRows) {
        for (int column = qMax(0, leading) / TileColumns * TileColumns; column <= lastColumn; column += TileColumns) {
            if (++visibleTiles > CachedTiles) { return; }
            if (!m_model->hasTile(row, column)) {
                requestTile(sheet, row, column);
                return;
            }
        }
    }
}

bool SpreadsheetView::reply(const QJsonObject &header, const QByteArray &payload)
{
    const int sheet = header.value("sheet").toInt(-1);
    const int row = header.value("row").toInt(-1);
    const int column = header.value("column").toInt(-1);
    const int rows = header.value("rows").toInt();
    const int columns = header.value("columns").toInt();
    const auto direction = header.value("rightToLeft");
    if (m_pendingSheet < 0 || sheet != m_pendingSheet || QPoint(column, row) != m_pendingTile
        || rows <= 0 || rows > MaxRows || columns <= 0 || columns > MaxColumns || !direction.isBool()
        || payload.size() > MaxTileBytes) {
        return false;
    }
    m_pendingSheet = -1;
    if (sheet != m_tabs->currentIndex()) {
        m_update.start();
        return true;
    }

    const auto document = QJsonDocument::fromJson(payload);
    if (!document.isArray()) { return false; }
    const auto cells = document.array();
    if (cells.size() > TileRows * TileColumns) { return false; }
    auto tile = std::make_unique<Tile>(TileRows * TileColumns);
    for (const auto &cell : cells) {
        const auto entry = cell.toArray();
        const bool hasSourceColors = entry.size() == 8;
        if ((!hasSourceColors && entry.size() != 6) || !entry.at(2).isString()) { return false; }
        const int r = entry.at(0).toInt(-1);
        const int c = entry.at(1).toInt(-1);
        const QString text = entry.at(2).toString();
        const int flags = entry.at(3).toInt(-1);
        const qint64 foreground = entry.at(4).toInteger(-1);
        const qint64 background = entry.at(5).toInteger(-1);
        const qint64 sourceForeground = hasSourceColors ? entry.at(6).toInteger(-1) : foreground;
        const qint64 sourceBackground = hasSourceColors ? entry.at(7).toInteger(-1) : background;
        if (r < 0 || r >= TileRows || row + r >= rows || c < 0 || c >= TileColumns || column + c >= columns
            || text.size() > MaxCellBytes || flags < 0 || (flags & ~AllFlags)
            || foreground < 0 || foreground > std::numeric_limits<QRgb>::max()
            || background < 0 || background > std::numeric_limits<QRgb>::max()
            || sourceForeground < 0 || sourceForeground > std::numeric_limits<QRgb>::max()
            || sourceBackground < 0 || sourceBackground > std::numeric_limits<QRgb>::max()) {
            return false;
        }
        (*tile)[r * TileColumns + c] = {text, flags, static_cast<QRgb>(foreground), static_cast<QRgb>(background),
            static_cast<QRgb>(sourceForeground), static_cast<QRgb>(sourceBackground)};
    }

    m_table->setLayoutDirection(direction.toBool() ? Qt::RightToLeft : Qt::LeftToRight);
    const bool firstTile = m_model->rowCount() == 0;
    m_model->supply(row, column, rows, columns, std::move(tile));
    m_update.start();
    if (firstTile) {
        Q_EMIT contentAvailable();
    }
    return true;
}
}
