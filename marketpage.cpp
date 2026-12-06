/**
 * @file marketpage.cpp
 *
 * @author ClassToolsLab
 *
 * Copyright 2025-2026 ClassToolsLab
 *
 * This file is part of ClassSuite.
 *
 * ClassSuite is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * ClassSuite is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with ClassSuite. If not, see <https://www.gnu.org/licenses/>.
 */
#include "marketpage.h"

#include "fastghtile.h"

#include "WECore/config/WConfigWidget.h"
#include "WECore/config/WCoreSettings.h"
#include "WECore/def/wedef.h"
#include "WECore/plugin/wplugin.h"
#include "WECore/plugin/wplugindata.h"

#include <QApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPalette>
#include <QPointer>
#include <QPushButton>
#include <QShowEvent>
#include <QStyle>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>

namespace {

// GitHub 的 ISO-8601 时间（UTC）→ 本地可读时间。
QString displayTime(const QString &iso) {
    const QDateTime time = QDateTime::fromString(iso, Qt::ISODate);
    if (!time.isValid())
        return iso;
    return time.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}

QString buildSearchText(const MarketTool &tool) {
    QStringList parts;
    parts << tool.fullName << tool.description << tool.language << tool.license;
    parts << tool.defaultBranch << tool.homepage;
    parts << tool.topics.join(QLatin1Char(' '));
    return parts.join(QLatin1Char(' ')).toLower();
}

// 「关于」页内容：由设置模板中的容器型 display 项承载。
QWidget *buildAboutPanel(QWidget *parent) {
    auto *panel = new QWidget(parent);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    QString name = QStringLiteral("课堂工具市场");
    QString desc = QStringLiteral("课堂工具索引与安装");
    QString version;
    QString author;
    QString homepage;
    if (PPlugin) {
        if (!PPlugin->name().isEmpty())
            name = PPlugin->name();
        if (!PPlugin->desc().isEmpty())
            desc = PPlugin->desc();
        version = PPlugin->version();
        author = PPlugin->author();
        homepage = PPlugin->getMetaData(
                       QString::fromLatin1(we::Consts::Plugin::Homepage))
                       .toString();
    }

    auto *title = new QLabel(name, panel);
    QFont titleFont = title->font();
    titleFont.setPointSize(titleFont.pointSize() + 4);
    titleFont.setBold(true);
    title->setFont(titleFont);

    auto *descLabel = new QLabel(desc, panel);
    descLabel->setWordWrap(true);
    descLabel->setVisible(!desc.isEmpty());

    QString meta = QStringLiteral("版本：%1")
                       .arg(version.isEmpty() ? QStringLiteral("-") : version);
    if (!author.isEmpty())
        meta += QStringLiteral("<br/>作者：%1").arg(author);
    if (!homepage.isEmpty())
        meta += QStringLiteral("<br/>主页：<a href=\"%1\">%1</a>").arg(homepage);
    auto *metaLabel = new QLabel(meta, panel);
    metaLabel->setWordWrap(true);
    metaLabel->setOpenExternalLinks(true);
    metaLabel->setTextInteractionFlags(Qt::TextBrowserInteraction);

    auto *license = new QLabel(
        QStringLiteral("本程序使用 GNU Lesser General Public License v3.0 发布。"),
        panel);
    license->setWordWrap(true);
    QFont licenseFont = license->font();
    licenseFont.setPointSize(licenseFont.pointSize() - 1);
    license->setFont(licenseFont);

    layout->addWidget(title);
    layout->addWidget(descLabel);
    layout->addWidget(metaLabel);
    layout->addWidget(license);
    layout->addStretch();
    return panel;
}

} // namespace

MarketPage::MarketPage(const QString &dataDir, const QString &configDir,
                       QWidget *parent)
    : QWidget(parent), m_store(new MarketStore(dataDir, configDir)) {
    setObjectName(QStringLiteral("marketPage"));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(32, 28, 32, 28);
    root->setSpacing(10);

    m_title = new QLabel(QStringLiteral("课堂工具市场"), this);
    m_title->setObjectName(QStringLiteral("marketTitle"));
    root->addWidget(m_title);

    m_subtitle = new QLabel(this);
    m_subtitle->setObjectName(QStringLiteral("marketSubtitle"));
    m_subtitle->setTextInteractionFlags(Qt::TextSelectableByMouse);
    root->addWidget(m_subtitle);
    updateSubtitle();

    auto *toolbar = new QHBoxLayout;
    toolbar->setSpacing(10);
    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("marketSearch"));
    m_search->setPlaceholderText(QStringLiteral("搜索名称、描述、语言或标签…"));
    m_search->setClearButtonEnabled(true);
    toolbar->addWidget(m_search, 1);

    m_source = new QPushButton(QStringLiteral("仓库源"), this);
    m_source->setObjectName(QStringLiteral("marketRefresh"));
    m_source->setToolTip(QStringLiteral("切换索引仓库（owner / 仓库 / 数据分支）"));
    m_source->setCursor(Qt::PointingHandCursor);
    toolbar->addWidget(m_source, 0);

    m_refresh = new QPushButton(QStringLiteral("刷新"), this);
    m_refresh->setObjectName(QStringLiteral("marketRefresh"));
    m_refresh->setToolTip(QStringLiteral("忽略缓存，重新拉取市场索引"));
    m_refresh->setCursor(Qt::PointingHandCursor);
    toolbar->addWidget(m_refresh, 0);
    root->addLayout(toolbar);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("marketStatus"));
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    root->addWidget(m_status);

    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("marketList"));
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setSelectionMode(QAbstractItemView::NoSelection);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setSpacing(4);
    root->addWidget(m_list, 1);

    connect(m_search, &QLineEdit::textChanged, this,
            [this](const QString &) { applyFilter(); });
    connect(m_refresh, &QPushButton::clicked, this, [this]() {
        m_loaded = true;
        startFetch();
    });
    connect(m_source, &QPushButton::clicked, this,
            [this]() { editSource(); });
    connect(m_list, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *item) {
                if (item)
                    QDesktopServices::openUrl(
                        QUrl(item->data(Qt::UserRole).toString()));
            });

    applyThemeStyle();
    setStatus(QStringLiteral("首次进入本页时才拉取索引，平时不产生网络请求。"));
}

MarketPage::~MarketPage() { delete m_store; }

void MarketPage::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    ensureLoaded();
}

void MarketPage::changeEvent(QEvent *event) {
    if (event->type() == QEvent::ApplicationPaletteChange ||
        event->type() == QEvent::PaletteChange)
        applyThemeStyle();
    QWidget::changeEvent(event);
}

void MarketPage::ensureLoaded() {
    if (m_loaded)
        return;
    m_loaded = true;

    // 本地文件模式优先：离线开发/本地测试不访问网络。
    if (m_store->usesLocalFile()) {
        loadLocalIndex();
        return;
    }

    // 有缓存先渲染，保证秒开；缓存过期后再静默刷新。
    const QByteArray cached = m_store->cachedIndex();
    if (!cached.isEmpty()) {
        QString error;
        const MarketIndex index = MarketStore::parseIndex(cached, &error);
        if (error.isEmpty() && !index.tools.isEmpty()) {
            m_index = index;
            renderIndex();
        }
    }

    if (!m_index.tools.isEmpty() && m_store->cacheFresh()) {
        setStatus(QStringLiteral("使用缓存 · %1 个工具 · 生成于 %2")
                      .arg(m_index.tools.size())
                      .arg(displayTime(m_index.generatedAt)));
        return;
    }
    startFetch();
}

void MarketPage::cancelFetch() {
    m_fetching = false;
    if (!m_reply)
        return;
    QNetworkReply *reply = m_reply;
    m_reply = nullptr;
    reply->disconnect(this);
    reply->abort();
    reply->deleteLater();
}

void MarketPage::updateSubtitle() {
    if (m_store->usesLocalFile()) {
        m_subtitle->setText(
            m_index.topic.isEmpty()
                ? QStringLiteral("本地文件 · %1").arg(m_store->localFile())
                : QStringLiteral("本地文件 · topic: %1 · %2")
                      .arg(m_index.topic, m_store->localFile()));
        return;
    }
    m_subtitle->setText(QStringLiteral("来自 GitHub topic: class-toolkit · %1")
                            .arg(m_store->sourceLabel()));
}

void MarketPage::loadLocalIndex() {
    const QString path = m_store->localFile();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setStatus(QStringLiteral("无法读取本地索引：%1").arg(path), true);
        return;
    }

    QString error;
    const MarketIndex index = MarketStore::parseIndex(file.readAll(), &error);
    if (!error.isEmpty() || index.tools.isEmpty()) {
        setStatus(QStringLiteral("本地索引无效：%1")
                      .arg(error.isEmpty() ? QStringLiteral("没有工具") : error),
                  true);
        return;
    }

    m_index = index;
    renderIndex();
    updateSubtitle();
    setStatus(QStringLiteral("本地文件 · %1 个工具 · %2")
                  .arg(index.tools.size())
                  .arg(path));
}

void MarketPage::startFetch() {
    // 切换源或重复刷新时，先取消仍在进行的旧请求，避免旧源结果覆盖新源。
    cancelFetch();
    if (m_store->usesLocalFile()) {
        loadLocalIndex();
        return;
    }
    m_candidates = m_store->indexUrls();
    if (m_candidates.isEmpty())
        return;
    m_candidateIndex = 0;
    m_fetching = true;
    m_fallbackTried = false;
    if (!m_network)
        m_network = new QNetworkAccessManager(this);
    setStatus(QStringLiteral("正在获取市场索引…"));
    requestCandidate();
}

void MarketPage::requestCandidate() {
    if (m_candidateIndex < 0 || m_candidateIndex >= m_candidates.size())
        return;

    QNetworkRequest request(m_candidates.at(m_candidateIndex));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(15000);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("ClassroomToolsMarket/1.0"));

    QNetworkReply *reply = m_network->get(request);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this,
            [this, reply]() { finishFetch(reply); });
}

void MarketPage::finishFetch(QNetworkReply *reply) {
    // 已被取消或替换的旧请求直接丢弃。
    if (reply != m_reply) {
        reply->deleteLater();
        return;
    }
    m_reply = nullptr;
    reply->deleteLater();
    const QByteArray data = reply->readAll();

    QString reason;
    if (reply->error() != QNetworkReply::NoError)
        reason = reply->errorString();

    if (reason.isEmpty() && !data.isEmpty()) {
        QString parseError;
        const MarketIndex index = MarketStore::parseIndex(data, &parseError);
        if (parseError.isEmpty() && !index.tools.isEmpty()) {
            m_store->saveIndex(data);
            m_index = index;
            m_fetching = false;
            renderIndex();
            setStatus(QStringLiteral("已更新 · %1 个工具 · 生成于 %2")
                          .arg(index.tools.size())
                          .arg(displayTime(index.generatedAt)));
            return;
        }
        reason = parseError.isEmpty() ? QStringLiteral("索引中没有工具")
                                      : parseError;
    } else if (reason.isEmpty()) {
        reason = QStringLiteral("响应为空");
    }

    // 主地址失败时回退到备用 CDN，全部失败再交给 qfastgh 下载接口。
    if (m_candidateIndex + 1 < m_candidates.size()) {
        ++m_candidateIndex;
        requestCandidate();
        return;
    }

    m_fetching = false;
    if (!m_fallbackTried) {
        m_fallbackTried = true;
        tryFastGhFallback(reason);
        return;
    }
    setStatus(QStringLiteral("获取失败：%1").arg(reason), true);
}

void MarketPage::tryFastGhFallback(const QString &reason) {
    const QString url = m_candidates.isEmpty()
                            ? QString()
                            : m_candidates.last().toString();
    if (url.isEmpty()) {
        setStatus(QStringLiteral("获取失败：%1").arg(reason), true);
        return;
    }

    const QString path =
        QDir(QDir::tempPath())
            .filePath(QStringLiteral("ctmarket_%1.json")
                          .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
    QPointer<MarketPage> self(this);
    setStatus(QStringLiteral("常规地址失败，正在通过 qfastgh 下载索引…"));

    const bool started = FastGhTilePage::downloadUrl(
        url, path, QStringLiteral("index.json"),
        [self, path](bool ok, const QString &, const QString &error) {
            QFile file(path);
            QByteArray data;
            if (file.open(QIODevice::ReadOnly))
                data = file.readAll();
            file.close();
            QFile::remove(path);
            if (!self)
                return;
            if (ok && !data.isEmpty())
                self->applyDownloadedIndex(data);
            else
                self->setStatus(
                    QStringLiteral("qfastgh 下载索引失败：%1")
                        .arg(error.isEmpty() ? QStringLiteral("未知错误") : error),
                    true);
        });

    if (!started)
        setStatus(QStringLiteral("获取失败：%1（未找到 qfastgh 插件）").arg(reason),
                  true);
}

void MarketPage::applyDownloadedIndex(const QByteArray &data) {
    QString error;
    const MarketIndex index = MarketStore::parseIndex(data, &error);
    if (!error.isEmpty() || index.tools.isEmpty()) {
        setStatus(QStringLiteral("qfastgh 已下载索引，但内容无效：%1")
                      .arg(error.isEmpty() ? QStringLiteral("没有工具") : error),
                  true);
        return;
    }
    m_store->saveIndex(data);
    m_index = index;
    renderIndex();
    setStatus(QStringLiteral("已通过 qfastgh 获取 · %1 个工具 · 生成于 %2")
                  .arg(index.tools.size())
                  .arg(displayTime(index.generatedAt)));
}

void MarketPage::editSource() {
    // 仓库源设置交给 WECore 的 WConfigWidget 渲染，保存后立即写回 settings.json。
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("仓库设置"));

    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *widget = new we::config::WConfigWidget(m_store->config(), &dialog);
    widget->setWindowFlags(Qt::Widget);
    widget->setItemAdjuster(
        QStringLiteral("About"), QStringLiteral("Content"),
        [](we::config::WConfigItemWidget *item) {
            QWidget *host = item ? item->editorWidget() : nullptr;
            if (!host || !host->layout() || host->layout()->count() > 0)
                return;
            host->layout()->addWidget(buildAboutPanel(host));
        });
    layout->addWidget(widget);
    dialog.resize(620, 480);

    // 内嵌的 WConfigWidget 自己保存/取消，把结果转交给外层对话框。
    connect(widget, &QDialog::accepted, &dialog, &QDialog::accept);
    connect(widget, &QDialog::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted)
        return;

    // 独立运行时基础设置与样式也存在本插件模板中，保存后同步回宿主。
    if (PPlugin && PPlugin->isActiveMainWidget())
        we::config::WCoreSettings::syncToHost(m_store->config());

    m_store->clearCache();
    m_index = MarketIndex();
    clearRows();
    updateSubtitle();
    m_loaded = true;
    startFetch();
}

void MarketPage::renderIndex() {
    clearRows();
    for (const MarketTool &tool : m_index.tools) {
        auto *item = new QListWidgetItem(m_list);
        item->setData(Qt::UserRole, tool.htmlUrl);
        item->setData(Qt::UserRole + 1, buildSearchText(tool));

        auto *card = new QWidget(m_list);
        card->setObjectName(QStringLiteral("marketCard"));
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(16, 12, 16, 12);
        cardLayout->setSpacing(4);

        auto *head = new QHBoxLayout;
        head->setSpacing(8);
        auto *name = new QLabel(tool.fullName, card);
        name->setObjectName(QStringLiteral("marketName"));
        name->setTextInteractionFlags(Qt::TextSelectableByMouse);
        head->addWidget(name, 1);
        auto *stars = new QLabel(QStringLiteral("★ %1").arg(tool.stars), card);
        stars->setObjectName(QStringLiteral("marketStars"));
        head->addWidget(stars, 0, Qt::AlignTop);
        cardLayout->addLayout(head);

        auto *desc = new QLabel(
            tool.description.isEmpty() ? QStringLiteral("（暂无描述）")
                                       : tool.description,
            card);
        desc->setObjectName(QStringLiteral("marketDesc"));
        desc->setWordWrap(true);
        cardLayout->addWidget(desc);

        if (!tool.topics.isEmpty()) {
            QStringList tags;
            tags.reserve(tool.topics.size());
            for (const QString &topic : tool.topics)
                tags << QStringLiteral("#%1").arg(topic);
            auto *tagsLabel = new QLabel(tags.join(QStringLiteral("   ")), card);
            tagsLabel->setObjectName(QStringLiteral("marketTags"));
            tagsLabel->setWordWrap(true);
            tagsLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
            cardLayout->addWidget(tagsLabel);
        }

        auto *footer = new QHBoxLayout;
        footer->setSpacing(8);
        QStringList meta;
        if (!tool.language.isEmpty())
            meta << tool.language;
        meta << QStringLiteral("★ %1").arg(tool.stars);
        meta << QStringLiteral("Fork %1").arg(tool.forks);
        if (!tool.license.isEmpty())
            meta << tool.license;
        if (!tool.defaultBranch.isEmpty())
            meta << QStringLiteral("分支 %1").arg(tool.defaultBranch);
        meta << QStringLiteral("Issues %1").arg(tool.openIssues);
        if (tool.size > 0)
            meta << QStringLiteral("%1 KB").arg(tool.size);
        if (tool.archived)
            meta << QStringLiteral("已归档");
        if (!tool.pushedAt.isEmpty())
            meta << QStringLiteral("更新于 %1").arg(displayTime(tool.pushedAt));
        else if (!tool.updatedAt.isEmpty())
            meta << QStringLiteral("更新于 %1").arg(displayTime(tool.updatedAt));
        auto *metaLabel =
            new QLabel(meta.join(QStringLiteral(" · ")), card);
        metaLabel->setObjectName(QStringLiteral("marketMeta"));
        metaLabel->setWordWrap(true);
        footer->addWidget(metaLabel, 1);

        if (!tool.homepage.isEmpty()) {
            auto *home = new QPushButton(QStringLiteral("项目主页"), card);
            home->setObjectName(QStringLiteral("marketOpenButton"));
            home->setCursor(Qt::PointingHandCursor);
            home->setToolTip(tool.homepage);
            connect(home, &QPushButton::clicked, this,
                    [url = tool.homepage]() { QDesktopServices::openUrl(QUrl(url)); });
            footer->addWidget(home, 0);
        }

        auto *browser = new QPushButton(QStringLiteral("浏览器打开"), card);
        browser->setObjectName(QStringLiteral("marketOpenButton"));
        browser->setCursor(Qt::PointingHandCursor);
        connect(browser, &QPushButton::clicked, this,
                [url = tool.htmlUrl]() { QDesktopServices::openUrl(QUrl(url)); });
        footer->addWidget(browser, 0);

        auto *fastgh = new QPushButton(QStringLiteral("在 fastgh 打开"), card);
        fastgh->setObjectName(QStringLiteral("marketOpenButton"));
        fastgh->setCursor(Qt::PointingHandCursor);
        connect(fastgh, &QPushButton::clicked, this, [this, fullName = tool.fullName]() {
            if (!FastGhTilePage::openRepository(fullName)) {
                setStatus(QStringLiteral("未找到 qfastgh 插件接口，无法打开仓库。"),
                          true);
                return;
            }
            // 仓库已在内嵌页面中打开；再请求外壳把该页面切到前台。
            if (!FastGhTilePage::showInShell())
                setStatus(QStringLiteral("仓库已载入，但外壳未响应页面切换请求。"));
        });
        footer->addWidget(fastgh, 0);
        cardLayout->addLayout(footer);

        item->setSizeHint(card->sizeHint());
        m_list->setItemWidget(item, card);
    }
    applyFilter();
}

void MarketPage::clearRows() {
    while (m_list->count() > 0) {
        QListWidgetItem *item = m_list->item(0);
        QWidget *widget = m_list->itemWidget(item);
        delete m_list->takeItem(0);
        delete widget;
    }
}

void MarketPage::applyFilter() {
    const QString needle = m_search ? m_search->text().trimmed().toLower()
                                    : QString();
    for (int i = 0; i < m_list->count(); ++i) {
        QListWidgetItem *item = m_list->item(i);
        const QString haystack = item->data(Qt::UserRole + 1).toString();
        item->setHidden(!needle.isEmpty() && !haystack.contains(needle));
    }
}

void MarketPage::applyThemeStyle() {
    if (m_applyingStyle)
        return;
    m_applyingStyle = true;

    const bool dark =
        qApp->palette().color(QPalette::Window).lightness() < 128;
    const QString window = dark ? QStringLiteral("#1C2028")
                                : QStringLiteral("#F3F3F3");
    const QString text = dark ? QStringLiteral("#E4E8F0")
                              : QStringLiteral("#1A1A1A");
    const QString muted = dark ? QStringLiteral("#98A2B3")
                               : QStringLiteral("#5A5A5A");
    const QString card = dark ? QStringLiteral("#242A34")
                              : QStringLiteral("#FFFFFF");
    const QString border = dark ? QStringLiteral("#323A48")
                                : QStringLiteral("#E0E0E0");
    const QString accent = dark ? QStringLiteral("#5AA9FF")
                                : QStringLiteral("#0078D4");
    const QString hover = dark ? QStringLiteral("#2C333F")
                               : QStringLiteral("#F7FBFF");

    const QString sheet = QStringLiteral(R"(
        QWidget#marketPage { background: %1; }
        QLabel#marketTitle { color: %2; font-size: 24px; font-weight: 600; }
        QLabel#marketSubtitle { color: %3; font-size: 12px; }
        QLabel#marketStatus { color: %3; font-size: 12px; }
        QLineEdit#marketSearch {
            background: %4; border: 1px solid %5; border-radius: 6px;
            padding: 6px 10px; color: %2;
        }
        QPushButton#marketRefresh {
            background: %4; border: 1px solid %5; border-radius: 6px;
            padding: 6px 14px; color: %2;
        }
        QPushButton#marketRefresh:hover { border: 1px solid %6; color: %6; }
        QListWidget#marketList { background: transparent; border: none; outline: none; }
        QListWidget#marketList::item { background: transparent; }
        QWidget#marketCard {
            background: %4; border: 1px solid %5; border-radius: 10px;
        }
        QLabel#marketName { color: %2; font-size: 15px; font-weight: 600; }
        QLabel#marketStars { color: %3; font-size: 12px; }
        QLabel#marketDesc { color: %3; font-size: 12px; }
        QLabel#marketMeta { color: %3; font-size: 11px; }
        QLabel#marketTags { color: %6; font-size: 11px; }
        QPushButton#marketOpenButton {
            background: transparent; border: 1px solid %5; border-radius: 6px;
            padding: 4px 12px; color: %6;
        }
        QPushButton#marketOpenButton:hover { background: %7; }
    )")
                              .arg(window, text, muted, card, border, accent, hover);

    // 如果样式表与当前的一致，跳过设置，避免引发进一步的 palette 事件
    if (sheet != styleSheet())
        setStyleSheet(sheet);

    m_applyingStyle = false;
}

void MarketPage::setStatus(const QString &text, bool error) {
    if (!m_status)
        return;
    m_status->setText(text);
    m_status->setStyleSheet(error ? QStringLiteral("color:#D14B4B;")
                                  : QString());
}
