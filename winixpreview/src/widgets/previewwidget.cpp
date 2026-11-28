// SPDX-License-Identifier: GPL-3.0-or-later
#include <winixpreview/previewwidget.h>
#include <winixpreview/session.h>
#include <winixpreview/settings.h>
#include "pageview.h"
#include "markdownview.h"
#include "playbackview.h"
#include "settingsdialog.h"
#include "spreadsheetview.h"
#include "textview.h"
#if WINIXPREVIEW_WITH_KIO
#include "remotepreview.h"
#endif
#include <QAction>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QLabel>
#include <QPointer>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>

namespace WinixPreview {
namespace {
// Keep these corner dimensions in sync with InformationPanelContent.
constexpr int PaneSwitchInset = 8;
constexpr int PaneSwitchExtent = 26;
constexpr int PaneSwitchReservedWidth = PaneSwitchInset * 2 + PaneSwitchExtent;

bool hasStaleVideoMode(const QJsonObject &metadata, const PreviewOptions &options)
{
    return metadata.value("hasVideo").toBool() && metadata.contains("videoPreviewMode")
        && metadata.value("videoPreviewMode") != options.toJson().value("videoPreviewMode");
}
}

class PreviewWidget::Private {
public:
    explicit Private(PreviewWidget *owner) : q(owner), session(owner)
    {
        setupUi();
        connectSignals();
        setPreviewEnabled(false);
    }

    void setupUi()
    {
        auto layout = new QVBoxLayout(q);
        layout->setContentsMargins(0, 0, 0, 0);
        header = new QWidget(q);
        header->setLayoutDirection(Qt::LeftToRight);
        header->hide();
        auto headerLayout = new QHBoxLayout(header);
        headerLayout->setContentsMargins(0, 0, 0, 0);
        headerLayout->setSpacing(0);
        toolbar = new QToolBar(header);
        toolbar->setLayoutDirection(q->layoutDirection());
        toolbar->hide();
        toolbar->setIconSize(QSize(18, 18));
        previous = toolbar->addAction(QStringLiteral("‹"));
        previous->setToolTip(q->tr("Previous text block"));
        previous->setObjectName(QStringLiteral("previousChunk"));
        next = toolbar->addAction(QStringLiteral("›"));
        next->setToolTip(q->tr("Next text block"));
        next->setObjectName(QStringLiteral("nextChunk"));
        smaller = toolbar->addAction(QStringLiteral("−"));
        smaller->setObjectName(QStringLiteral("zoomOut"));
        smaller->setToolTip(q->tr("Zoom out"));
        fit = toolbar->addAction(q->tr("Fit"));
        fit->setObjectName(QStringLiteral("resetZoom"));
        larger = toolbar->addAction(QStringLiteral("+"));
        larger->setObjectName(QStringLiteral("zoomIn"));
        larger->setToolTip(q->tr("Zoom in"));
        source = toolbar->addAction(q->tr("Source"));
        source->setObjectName(QStringLiteral("previewSource"));
        source->setCheckable(true);
        source->setVisible(false);
        position = new QLabel(q);
        position->setContentsMargins(8, 0, 4, 0);
        positionAction = toolbar->addWidget(position);
        settingsAction = toolbar->addAction(q->tr("Settings"));
        settingsAction->setObjectName(QStringLiteral("previewSettings"));
        settingsAction->setToolTip(q->tr("Winix Preview settings"));
#if WINIXPREVIEW_WITH_KIO
        downloadAction = toolbar->addAction(q->tr("Download for Preview"));
        downloadAction->setObjectName(QStringLiteral("downloadNetworkPreview"));
        downloadAction->setVisible(false);
#endif
        headerLayout->addWidget(toolbar, 1);
        headerLayout->addStretch(0);
        paneSwitch = new QToolButton(q);
        paneSwitch->setObjectName(QStringLiteral("paneSwitchButton"));
        paneSwitch->setToolButtonStyle(Qt::ToolButtonIconOnly);
        paneSwitch->setIconSize(QSize(18, 18));
        paneSwitch->setFixedSize(PaneSwitchExtent, PaneSwitchExtent);
        paneSwitch->setAutoRaise(true);
        paneSwitch->setFocusPolicy(Qt::StrongFocus);
        paneSwitch->hide();
        layout->addWidget(header);
        auto previewArea = new QWidget(q);
        auto previewLayout = new QGridLayout(previewArea);
        previewLayout->setContentsMargins(0, 0, 0, 0);
        stack = new QStackedWidget(previewArea);
        status = new QLabel(q->tr("Select a file to preview."), previewArea);
        status->setTextFormat(Qt::PlainText);
        status->setWordWrap(true);
        status->setAlignment(Qt::AlignCenter);
        status->setMargin(20);
        status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        status->setBackgroundRole(QPalette::Window);
        status->setAutoFillBackground(true);
        status->setObjectName(QStringLiteral("previewStatus"));
        pages = new PageView(stack);
        playback = new PlaybackView(session, stack);
        spreadsheet = new SpreadsheetView(session, stack);
        spreadsheet->setWhiteBackground(Settings::instance()->options().excelWhiteBackground);
        text = new TextView(stack);
        markdown = new MarkdownView(session, stack);
        stack->addWidget(pages);
        stack->addWidget(text);
        stack->addWidget(markdown);
        stack->addWidget(playback);
        stack->addWidget(spreadsheet);
        previewLayout->addWidget(stack, 0, 0);
        previewLayout->addWidget(status, 0, 0);
        status->raise();
        stack->hide();
        layout->addWidget(previewArea, 1);

        loadingDelay.setInterval(750);
        loadingDelay.setSingleShot(true);
        loadingDelay.setTimerType(Qt::PreciseTimer);
    }

    void connectSignals()
    {
        QObject::connect(&loadingDelay, &QTimer::timeout, q, [this] {
            status->setText(loadingMessage);
        });
#if WINIXPREVIEW_WITH_KIO
        QObject::connect(downloadAction, &QAction::triggered, q, [this] {
            downloadAction->setVisible(false);
            setCompactToolbar(false);
            remote.open(url, true);
        });
        QObject::connect(&remote, &RemotePreview::status, q, [this](const QString &message) {
            loadingMessage = message;
            if (!loadingDelay.isActive()) {
                status->setText(message);
            }
        });
        QObject::connect(&remote, &RemotePreview::failed, q, [this](const QString &message, bool offerDownload) {
            showRemoteFailure(message, offerDownload);
        });
#endif
        QObject::connect(&session, &Session::ready, q, [this](const QJsonObject &info) { onReady(info); });
        QObject::connect(&session, &Session::reply, q, [this](const QJsonObject &header, const QByteArray &payload) {
            onReply(header, payload);
        });
        QObject::connect(&session, &Session::failed, q, [this](const QString &message) {
#if WINIXPREVIEW_WITH_KIO
            showRemoteFailure(message, remote.canRetryWithDownload());
#else
            showFailure(message);
#endif
        });
        QObject::connect(playback, &PlaybackView::failed, q, [this](const QString &message) {
            cancelWithError(message);
        });
        QObject::connect(playback, &PlaybackView::contentAvailable, q, [this] { finishLoading(); });
        QObject::connect(spreadsheet, &SpreadsheetView::contentAvailable, q, [this] { finishLoading(); });
        QObject::connect(markdown, &MarkdownView::contentAvailable, q, [this] {
            if (stack->currentWidget() == markdown) { finishLoading(); }
        });
        QObject::connect(pages, &PageView::renderRequested, q, [this](int page, int width) {
            QJsonObject request{{"op", "render"}, {"page", page}, {"width", width}};
            if (isMarkdownPreview()) {
                request.insert("markdownPalette", markdownPalette());
            }
            session.request(request);
        });
        QObject::connect(pages, &PageView::positionChanged, q, [this](int page, int count) {
            if (stack->currentWidget() == pages) {
                showPosition(page, count);
            }
        });
        QObject::connect(text, &TextView::chunkRequested, q, [this](qint64 chunk) {
            session.request({{"op", "text"}, {"chunk", chunk}});
        });
        QObject::connect(text, &TextView::positionChanged, q, [this] {
            if (stack->currentWidget() == text) {
                updateTextControls();
            }
        });
        QObject::connect(previous, &QAction::triggered, q, [this] { text->moveChunk(-1); });
        QObject::connect(next, &QAction::triggered, q, [this] { text->moveChunk(1); });
        QObject::connect(smaller, &QAction::triggered, q, [this] { changeZoom(1 / PageView::ZoomStep); });
        QObject::connect(larger, &QAction::triggered, q, [this] { changeZoom(PageView::ZoomStep); });
        QObject::connect(fit, &QAction::triggered, q, [this] { changeZoom(1, true); });
        QObject::connect(source, &QAction::toggled, q, [this](bool enabled) {
            if (enabled) {
                showText();
            } else if (hasFormattedMarkdown()) {
                showMarkdown();
            } else if (metadata.value("kind") == "pages") {
                showPages();
            }
        });
        QObject::connect(settingsAction, &QAction::triggered, q, &PreviewWidget::showSettings);
        QObject::connect(Settings::instance(), &Settings::optionsChanged, q, [this] { onOptionsChanged(); });
    }

    void onReady(const QJsonObject &info)
    {
        const auto options = Settings::instance()->options();
        // Settings and host thumbnail hints can change while the worker opens the file.
        if (hasStaleVideoMode(info, options)
            || (info.value("backend") == "media-video" && info.contains("thumbnailPolicy")
                && info.value("thumbnailPolicy") != thumbnailPolicy.toJson())) {
            q->setUrl(url);
            return;
        }

        metadata = info;
        const bool hasSource = info.value("sourceAvailable").toBool();
        const auto backend = info.value("backend");
        text->setPreview(info.value(hasSource ? "sourceChunks" : "chunks").toInteger(1), url.fileName(),
            backend != "hex" && backend != "archive");
        {
            const QSignalBlocker blocker(source);
            source->setChecked(false);
        }
        source->setVisible(hasSource);

        const auto kind = info.value("kind");
        if (info.value("playbackAvailable").toBool()) {
            if (!info.value("playbackIndependentStreams").toBool()) {
                cancelWithError(q->tr("Update the Winix Preview worker to enable media playback."));
                return;
            }
            setCompactToolbar(true);
            showView(playback);
            playback->open(info, options.mediaAutoPlay);
        } else if (kind == "spreadsheet") {
            setCompactToolbar(true);
            showView(spreadsheet);
            if (!spreadsheet->open(info)) {
                cancelWithError(q->tr("Invalid spreadsheet metadata received from worker."));
                return;
            }
        } else if (hasFormattedMarkdown()) {
            showMarkdown();
        } else if (kind == "pages") {
            if (info.value("pageCount").toInt() <= 0) {
                cancelWithError(q->tr("No pages are available to preview."));
                return;
            }
            showPages();
        } else {
            showText();
        }
        Q_EMIT q->previewReady(info);
    }

    void onReply(const QJsonObject &header, const QByteArray &payload)
    {
        const auto op = header.value("op");
        if (op == "markdown-document") {
            if (!hasFormattedMarkdown() || header.value("format") != "markdown-model"
                || header.value("modelVersion").toInt() != Markdown::ModelVersion || !markdown->supply(payload)) {
                cancelWithError(q->tr("Invalid formatted Markdown received from worker."));
            }
        } else if (op == "render") {
            onRenderReply(header, payload);
        } else if (stack->currentWidget() == spreadsheet) {
            if (op != "spreadsheet-cells" || !spreadsheet->reply(header, payload)) {
                cancelWithError(q->tr("Invalid spreadsheet data received from worker."));
            }
        } else if (stack->currentWidget() == playback) {
            playback->reply(header, payload);
        } else if (op == "text" && !text->supply(header.value("chunk").toInteger(-1), payload)) {
            cancelWithError(q->tr("Invalid text received from worker."));
        }
    }

    void onRenderReply(const QJsonObject &header, const QByteArray &payload)
    {
        const int page = header.value("page").toInt(-1);
        const int requestWidth = header.value("requestWidth").toInt();
        if (isMarkdownPreview() && header.contains("markdownPalette")
            && header.value("markdownPalette").toObject() != markdownPalette()) {
            pages->supply(page, requestWidth, {});
            return;
        }
        const bool isPoster = stack->currentWidget() == playback;
        if (!isPoster && header.value("pageError").isString() && payload.isEmpty()) {
            pages->unavailable(page, requestWidth);
        } else {
            const int width = header.value("width").toInt();
            const int height = header.value("height").toInt();
            if (!validRenderSize(width, height) || header.value("format") != "rgba8888"
                || static_cast<qint64>(width) * height * 4 != payload.size()) {
                cancelWithError(q->tr("Invalid image received from worker."));
                return;
            }
            const QImage image(reinterpret_cast<const uchar *>(payload.constData()), width, height, QImage::Format_RGBA8888);
            if (isPoster) {
                playback->setPoster(image.copy());
                return;
            }
            pages->supply(page, requestWidth, image.copy());
        }
        if (stack->currentWidget() == pages && !status->isHidden() && pages->hasVisibleResult()) {
            finishLoading();
        }
    }

    void onOptionsChanged()
    {
        const auto settings = Settings::instance();
        const auto options = settings->options();
        updatePageBackground();
        spreadsheet->setWhiteBackground(options.excelWhiteBackground);
        if (previewSizeLimit != settings->previewSizeLimit()) {
            previewSizeLimit = settings->previewSizeLimit();
            if (!url.isEmpty()) {
                q->loadUrl(url);
            }
        } else if (hasStaleVideoMode(metadata, options)) {
            q->setUrl(url);
        }
    }

    void startPreview()
    {
        loadingMessage = q->tr("Loading preview…");
        loadingDelay.start();
#if WINIXPREVIEW_WITH_KIO
        if (RemotePreview::supports(url)) {
            remote.open(url);
            return;
        }
#endif
        session.open(url);
    }
    void cancel()
    {
        loadingDelay.stop();
#if WINIXPREVIEW_WITH_KIO
        remote.cancel();
        downloadAction->setVisible(false);
#endif
        session.cancel();
    }
#if WINIXPREVIEW_WITH_KIO
    void showRemoteFailure(const QString &message, bool offerDownload)
    {
        if (offerDownload) {
            setCompactToolbar(true);
        }
        downloadAction->setVisible(offerDownload);
        showFailure(message);
    }
#endif
    bool isPreviewAction(const QAction *action) const
    {
#if WINIXPREVIEW_WITH_KIO
        return action != settingsAction && action != downloadAction;
#else
        return action != settingsAction;
#endif
    }
    void cancelWithError(const QString &message)
    {
        session.cancel();
        showFailure(message);
    }

    void showFailure(const QString &message)
    {
        loadingDelay.stop();
        playback->clear();
        spreadsheet->clear();
        showStatus(message);
        setPreviewEnabled(false);
        text->clearPreview();
        markdown->clearPreview();
        Q_EMIT q->previewFailed(message);
    }
    void showStatus(const QString &message)
    {
        status->setText(message);
        status->show();
        stack->hide();
    }
    void showView(QWidget *view)
    {
        stack->setCurrentWidget(view);
        stack->show();
    }
    void finishLoading()
    {
        if (stack->isHidden()) {
            return;
        }
        loadingDelay.stop();
        status->hide();
    }
    void setCompactToolbar(bool active)
    {
        for (auto action : toolbar->actions()) {
            if (isPreviewAction(action)) { action->setVisible(!active); }
        }
        source->setVisible(!active && metadata.value("sourceAvailable").toBool());
    }
    void setPreviewEnabled(bool enabled)
    {
        for (auto action : toolbar->actions()) {
            if (isPreviewAction(action)) { action->setEnabled(enabled); }
        }
    }
    void changeZoom(double factor, bool reset = false)
    {
        if (stack->currentWidget() == text) {
            if (reset) {
                text->resetZoom();
            } else {
                text->changeZoom(factor);
            }
        } else if (stack->currentWidget() == markdown) {
            if (reset) { markdown->resetZoom(); }
            else { markdown->changeZoom(factor); }
        } else {
            pages->setZoom(reset ? 1 : pages->zoom() * factor);
        }
    }
    bool isImagePreview() const
    {
        const auto backend = metadata.value("backend").toString();
        return backend == QStringLiteral("image") || backend == QStringLiteral("imagemagick") || backend == QStringLiteral("eps");
    }
    bool isMarkdownPreview() const
    {
        return metadata.value("backend") == QStringLiteral("markdown");
    }
    bool hasFormattedMarkdown() const
    {
        return isMarkdownPreview() && metadata.value("formattedTextVersion").toInt() == Markdown::ModelVersion;
    }
    QJsonObject markdownPalette() const
    {
        const auto colors = pages->palette();
        return {{"background", colors.window().color().name()},
            {"text", colors.windowText().color().name()}, {"link", colors.link().color().name()}};
    }
    void updatePageBackground()
    {
        if (isMarkdownPreview()) {
            pages->setPageBackground(Qt::transparent);
        } else if (isImagePreview()) {
            const auto options = Settings::instance()->options();
            pages->setPageBackground(options.imageBackgroundEnabled ? options.imageBackgroundColor : QColor(Qt::transparent));
        } else {
            pages->setPageBackground(Qt::white);
        }
    }
    void showPages()
    {
        fit->setText(q->tr("Fit"));
        setPreviewEnabled(true);
        previous->setVisible(false);
        next->setVisible(false);
        showView(pages);
        const auto backend = metadata.value("backend").toString();
        pages->setPaletteSensitiveRendering(isMarkdownPreview());
        const bool powerpoint = backend == QStringLiteral("powerpoint");
        const bool supportsZoomGestures = isImagePreview() || backend == QStringLiteral("pdf")
            || backend == QStringLiteral("comic") || backend == QStringLiteral("docboss") || powerpoint;
        pages->setWheelZoomEnabled(supportsZoomGestures);
        pages->setPanEnabled(supportsZoomGestures);
        const int pageCount = metadata.value("pageCount").toInt();
        pages->setDocument(pageCount,
            metadata.value("pageHeight").toDouble() / qMax(1.0, metadata.value("pageWidth").toDouble()),
            metadata.value("nativePixels").toBool() ? metadata.value("pageWidth").toDouble() : 0,
            pageCount == 1 && isImagePreview(), powerpoint ? 4 : 0);
        updatePageBackground();
        showPosition(1, pageCount);
    }
    void showText()
    {
        fit->setText(q->tr("Reset"));
        setPreviewEnabled(true);
        showView(text);
        updateTextControls();
        text->requestFirstChunk();
    }
    void showMarkdown()
    {
        fit->setText(q->tr("Reset"));
        setPreviewEnabled(true);
        previous->setVisible(false);
        next->setVisible(false);
        positionAction->setVisible(false);
        showView(markdown);
        markdown->requestDocument();
    }

    void updateTextControls()
    {
        const qint64 chunks = text->chunkCount();
        const qint64 chunk = text->currentChunk();
        previous->setVisible(chunks > 1);
        next->setVisible(chunks > 1);
        previous->setEnabled(chunk > 0);
        next->setEnabled(chunk >= 0 && chunk + 1 < chunks);
        showPosition(qMax<qint64>(1, chunk + 1), chunks);
        if (chunk >= 0) {
            finishLoading();
        }
    }

    void positionPaneSwitch()
    {
        paneSwitch->move(q->width() - PaneSwitchInset - paneSwitch->width(), PaneSwitchInset);
        paneSwitch->raise();
    }

    void updatePaneSwitch()
    {
        const auto *action = paneSwitch->defaultAction();
        const bool visible = action && action->isVisible();
        paneSwitch->setVisible(visible);
        paneSwitch->setAccessibleName(action ? action->text() : QString());
        header->layout()->setContentsMargins(0, 0, visible ? PaneSwitchReservedWidth : 0, 0);
        header->setMinimumHeight(visible ? PaneSwitchInset + PaneSwitchExtent : 0);
        header->setVisible(visible || !url.isEmpty());
        positionPaneSwitch();
    }

    void showPosition(qint64 current, qint64 count)
    {
        positionAction->setVisible(true);
        position->setText(q->tr("%1 / %2").arg(current).arg(count));
    }

    PreviewWidget *q;
    Session session;
#if WINIXPREVIEW_WITH_KIO
    RemotePreview remote{session};
    QAction *downloadAction;
#endif
    QUrl url;
    QTimer loadingDelay;
    QString loadingMessage;
    QJsonObject metadata;
    VideoThumbnailPolicy thumbnailPolicy;
    qint64 previewSizeLimit = Settings::instance()->previewSizeLimit();
    QToolBar *toolbar;
    QWidget *header;
    QToolButton *paneSwitch;
    QMetaObject::Connection paneSwitchDestroyed;
    QMetaObject::Connection paneSwitchChanged;
    QAction *previous;
    QAction *next;
    QAction *source;
    QAction *smaller;
    QAction *larger;
    QAction *fit;
    QAction *settingsAction;
    QPointer<SettingsDialog> settingsDialog;
    std::function<void()> settingsHandler;
    QLabel *position;
    QAction *positionAction;
    QLabel *status;
    QStackedWidget *stack;
    PageView *pages;
    PlaybackView *playback;
    SpreadsheetView *spreadsheet;
    TextView *text;
    MarkdownView *markdown;
};
PreviewWidget::PreviewWidget(QWidget *parent) : QWidget(parent), d(std::make_unique<Private>(this))
{
    setMinimumSize(200, 180);
}
PreviewWidget::~PreviewWidget()
{
    QObject::disconnect(d->paneSwitchDestroyed);
    QObject::disconnect(d->paneSwitchChanged);
}
void PreviewWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    d->positionPaneSwitch();
}
void PreviewWidget::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::LayoutDirectionChange) {
        d->toolbar->setLayoutDirection(layoutDirection());
    }
}
void PreviewWidget::setWorkerExecutable(const QString &path)
{
    d->session.setWorkerExecutable(path);
}
void PreviewWidget::setVideoThumbnailPolicy(const VideoThumbnailPolicy &policy)
{
    if (d->thumbnailPolicy == policy) { return; }
    d->thumbnailPolicy = policy;
    d->session.setVideoThumbnailPolicy(policy);
    if (d->metadata.value("hasVideo").toBool()) { setUrl(d->url); }
}
void PreviewWidget::setUrl(const QUrl &url)
{
#if WINIXPREVIEW_WITH_KIO
    if (d->url == url && d->remote.acquiring()) {
        return;
    }
#endif
    loadUrl(url);
}
void PreviewWidget::loadUrl(const QUrl &url)
{
    const bool selectionChanged = d->url != url;
    const bool hasSelection = !url.isEmpty();
    d->cancel();
    d->showStatus(hasSelection ? QString() : tr("Select a file to preview."));
    d->playback->clear();
    d->spreadsheet->clear();
    d->url = url;
    d->metadata = {};
    d->pages->setDocument(0, 1.414);
    if (selectionChanged) {
        if (d->pages->zoom() != 1) {
            d->pages->setZoom(1);
        }
        d->text->resetZoom();
        d->markdown->resetZoom();
    }
    d->text->clearPreview();
    d->markdown->clearPreview();
    d->setCompactToolbar(false);
    d->setPreviewEnabled(false);
    d->toolbar->setVisible(hasSelection);
    d->updatePaneSwitch();
    if (isVisible() && hasSelection) {
        d->startPreview();
    }
}
void PreviewWidget::clear()
{
    setUrl({});
}
void PreviewWidget::setPaneSwitchAction(QAction *action)
{
    QObject::disconnect(d->paneSwitchDestroyed);
    QObject::disconnect(d->paneSwitchChanged);
    if (auto *previous = d->paneSwitch->defaultAction()) { d->paneSwitch->removeAction(previous); }
    d->paneSwitch->setDefaultAction(action);
    d->updatePaneSwitch();
    if (action) {
        d->paneSwitchDestroyed = connect(action, &QObject::destroyed, this, [this] { setPaneSwitchAction(nullptr); });
        d->paneSwitchChanged = connect(action, &QAction::changed, this, [this] { d->updatePaneSwitch(); });
    }
}
void PreviewWidget::setSettingsHandler(std::function<void()> handler)
{
    if (handler && d->settingsDialog) { d->settingsDialog->reject(); }
    d->settingsHandler = std::move(handler);
}

void PreviewWidget::showSettings()
{
    if (d->settingsHandler) {
        d->settingsHandler();
        return;
    }
    if (!d->settingsDialog) { d->settingsDialog = new SettingsDialog(this); }
    d->settingsDialog->show();
    d->settingsDialog->raise();
    d->settingsDialog->activateWindow();
}
void PreviewWidget::hideEvent(QHideEvent *event)
{
    d->cancel();
    d->playback->clear();
    d->spreadsheet->clear();
    QWidget::hideEvent(event);
}
void PreviewWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (!d->url.isEmpty()) {
        setUrl(d->url);
    }
}
}
