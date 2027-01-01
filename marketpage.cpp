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
#include "WECore/widget/whelp.h"

#include <QApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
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
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShowEvent>
#include <QStyle>
#include <QUrl>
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

    auto *titleRow = new QHBoxLayout;
    m_title = new QLabel(QStringLiteral("课堂工具市场"), this);
    m_title->setObjectName(QStringLiteral("marketTitle"));
    titleRow->addWidget(m_title);
    titleRow->addStretch(1);
    auto *helpButton = new QPushButton(QStringLiteral("帮助"), this);
    helpButton->setObjectName(QStringLiteral("marketRefresh"));
    helpButton->setToolTip(QStringLiteral("查看课堂工具市场使用说明"));
    helpButton->setCursor(Qt::PointingHandCursor);
    titleRow->addWidget(helpButton);
    root->addLayout(titleRow);
    connect(helpButton, &QPushButton::clicked, this, [this]() {
        QList<WHelp::Page> pages;
        WHelp::Page intro;
        intro.title = QStringLiteral("关于简介");
        intro.html = QStringLiteral(R"(
            <h2>关于课堂工具市场</h2>
            <p>课堂工具市场聚合 GitHub topic <code>class-toolkit</code> 下的课堂工具，统一展示名称、简介与来源，并可跳转到对应仓库。</p>
            <h3>适用场景</h3>
            <ul>
              <li>发现并浏览可用的课堂工具，快速了解其简介与源码仓库。</li>
              <li>在学校网络不稳定或离线时，使用本地索引继续浏览工具列表。</li>
            </ul>
            <h3>主要功能</h3>
            <ul>
              <li>按名称、描述、语言、标签等实时搜索筛选。</li>
              <li>切换索引仓库（owner / 仓库 / 数据分支），手动刷新最新索引。</li>
              <li>本地索引支持导入、导出与直接编辑 JSON。</li>
              <li>双击工具卡片在浏览器中打开对应 GitHub 仓库。</li>
            </ul>
        )");
        pages.append(intro);
        WHelp::Page quick;
        quick.title = QStringLiteral("快速入门");
        quick.html = QStringLiteral(R"(
            <h2>快速入门</h2>
            <p>第一次使用建议按下面的顺序操作：</p>
            <ol>
              <li><b>选择仓库源</b>：在工具栏第一行确认「仓库源」（owner / 仓库 / 数据分支）；如需离线使用，可在仓库源中启用本地文件。</li>
              <li><b>刷新索引</b>：点击「刷新」手动获取最新索引；程序不会自动拉取索引，也不设置超时，需要更新时请手动点击。</li>
              <li><b>搜索与浏览</b>：在搜索框输入关键词实时筛选列表；双击列表中的工具卡片即可在浏览器中打开其 GitHub 仓库页面。</li>
              <li><b>本地索引操作</b>：第二行「导入 JSON」可导入本地索引并切换到本地模式；「导出 JSON」可另存当前本地索引；「编辑 JSON」可直接修改本地索引内容；「访问」会在浏览器打开当前索引 JSON 的 API 访问网址。</li>
            </ol>
            <h3>提示</h3>
            <ul>
              <li>本地索引同样通过「刷新」重新读取，便于离线使用或本地测试。</li>
            </ul>
        )");
        pages.append(quick);
        WHelp::showDialog(this, QStringLiteral("课堂工具市场帮助"), pages);
    });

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
    m_refresh->setToolTip(QStringLiteral("手动获取市场索引（本地模式重新读取本地文件）"));
    m_refresh->setCursor(Qt::PointingHandCursor);
    toolbar->addWidget(m_refresh, 0);
    root->addLayout(toolbar);

    auto *jsonToolbar = new QHBoxLayout;
    jsonToolbar->setSpacing(10);
    m_visit = new QPushButton(QStringLiteral("访问"), this);
    m_visit->setObjectName(QStringLiteral("marketRefresh"));
    m_visit->setToolTip(QStringLiteral("在浏览器中打开当前索引 JSON 的 API 访问网址"));
    m_visit->setCursor(Qt::PointingHandCursor);
    jsonToolbar->addWidget(m_visit, 0);

    m_import = new QPushButton(QStringLiteral("导入 JSON"), this);
    m_import->setObjectName(QStringLiteral("marketRefresh"));
    m_import->setToolTip(
        QStringLiteral("导入 JSON 文件到本地索引并切换到本地模式"));
    m_import->setCursor(Qt::PointingHandCursor);
    jsonToolbar->addWidget(m_import, 0);

    m_export = new QPushButton(QStringLiteral("导出 JSON"), this);
    m_export->setObjectName(QStringLiteral("marketRefresh"));
    m_export->setToolTip(QStringLiteral("将本地索引文件另存为 JSON"));
    m_export->setCursor(Qt::PointingHandCursor);
    jsonToolbar->addWidget(m_export, 0);

    m_edit = new QPushButton(QStringLiteral("编辑 JSON"), this);
    m_edit->setObjectName(QStringLiteral("marketRefresh"));
    m_edit->setToolTip(QStringLiteral("直接编辑本地索引 JSON 内容"));
    m_edit->setCursor(Qt::PointingHandCursor);
    jsonToolbar->addWidget(m_edit, 0);
    jsonToolbar->addStretch();
    root->addLayout(jsonToolbar);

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
    connect(m_visit, &QPushButton::clicked, this,
            [this]() { openSource(); });
    connect(m_import, &QPushButton::clicked, this,
            [this]() { importLocalJson(); });
    connect(m_export, &QPushButton::clicked, this,
            [this]() { exportLocalJson(); });
    connect(m_edit, &QPushButton::clicked, this,
            [this]() { editLocalJson(); });
    connect(m_list, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *item) {
                if (item)
                    QDesktopServices::openUrl(
                        QUrl(item->data(Qt::UserRole).toString()));
            });

    applyThemeStyle();
    setStatus(QStringLiteral("索引不会自动拉取，点击“刷新”手动获取。"));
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
    // 首次显示只读取本地数据，绝不自动发起网络请求。
    reloadFromSource();
}

void MarketPage::reloadFromSource() {
    cancelFetch();
    m_index = MarketIndex();
    clearRows();
    updateSubtitle();
    if (m_store->usesLocalFile()) {
        loadLocalIndex();
        return;
    }
    renderCachedIndex();
}

void MarketPage::renderCachedIndex() {
    const QByteArray cached = m_store->cachedIndex();
    if (cached.isEmpty()) {
        setStatus(QStringLiteral(
            "尚无缓存索引，请点击“刷新”从网络获取，或在“仓库源”中切换为本地索引。"));
        return;
    }
    QString error;
    const MarketIndex index = MarketStore::parseIndex(cached, &error);
    if (!error.isEmpty() || index.tools.isEmpty()) {
        setStatus(QStringLiteral("缓存索引无效：%1，请点击“刷新”重新获取。")
                      .arg(error.isEmpty() ? QStringLiteral("没有工具") : error),
                  true);
        return;
    }
    m_index = index;
    renderIndex();
    setStatus(QStringLiteral("使用缓存 · %1 个工具 · 生成于 %2 · 点击“刷新”可更新")
                  .arg(m_index.tools.size())
                  .arg(displayTime(m_index.generatedAt)));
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
                ? QStringLiteral("本地索引 · %1").arg(m_store->localIndexPath())
                : QStringLiteral("本地索引 · topic: %1 · %2")
                      .arg(m_index.topic, m_store->localIndexPath()));
        return;
    }
    m_subtitle->setText(QStringLiteral("来自 GitHub topic: class-toolkit · %1")
                            .arg(m_store->sourceLabel()));
}

void MarketPage::loadLocalIndex() {
    const QString path = m_store->localIndexPath();
    const QByteArray data = m_store->localIndex();
    if (data.isEmpty() && !QFileInfo::exists(path)) {
        clearRows();
        m_index = MarketIndex();
        updateSubtitle();
        setStatus(QStringLiteral("尚未导入本地索引文件：%1，请点击“导入 JSON”或“编辑 JSON”。")
                      .arg(path),
                  true);
        return;
    }

    QString error;
    const MarketIndex index = MarketStore::parseIndex(data, &error);
    if (!error.isEmpty() || index.tools.isEmpty()) {
        clearRows();
        m_index = MarketIndex();
        updateSubtitle();
        setStatus(QStringLiteral("本地索引无效：%1")
                      .arg(error.isEmpty() ? QStringLiteral("没有工具") : error),
                  true);
        return;
    }

    m_index = index;
    renderIndex();
    updateSubtitle();
    setStatus(QStringLiteral("本地索引 · %1 个工具 · %2")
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

    // 主地址失败时回退到备用 CDN。
    if (m_candidateIndex + 1 < m_candidates.size()) {
        ++m_candidateIndex;
        requestCandidate();
        return;
    }

    m_fetching = false;
    setStatus(QStringLiteral("获取失败：%1").arg(reason), true);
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

    const QString oldOwner = m_store->owner();
    const QString oldRepo = m_store->repo();
    const QString oldBranch = m_store->branch();
    if (dialog.exec() != QDialog::Accepted)
        return;

    // 独立运行时基础设置与样式也存在本插件模板中，保存后同步回宿主。
    if (PPlugin && PPlugin->isActiveMainWidget())
        we::config::WCoreSettings::syncToHost(m_store->config());

    m_loaded = true;
    // 无论是否切换来源都不自动联网：本地模式立即读取本地索引，网络模式只
    // 渲染已有缓存，用户点击“刷新”按钮时才真正发起请求。
    reloadFromSource();
    const bool sourceChanged = m_store->owner() != oldOwner ||
                               m_store->repo() != oldRepo ||
                               m_store->branch() != oldBranch;
    if (sourceChanged && !m_store->usesLocalFile())
        setStatus(QStringLiteral("索引仓库已更新，点击“刷新”获取最新索引。"));
}

void MarketPage::openSource() {
    QDesktopServices::openUrl(QUrl(m_store->sourceUrl()));
}

void MarketPage::importLocalJson() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("导入市场索引 JSON"), QString(),
        QStringLiteral("JSON 文件 (*.json);;所有文件 (*)"));
    if (path.isEmpty())
        return;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setStatus(QStringLiteral("无法读取所选文件：%1").arg(path), true);
        return;
    }
    const QByteArray data = file.readAll();
    file.close();

    QString error;
    const MarketIndex index = MarketStore::parseIndex(data, &error);
    if (!error.isEmpty() || index.tools.isEmpty()) {
        setStatus(QStringLiteral("导入失败：%1")
                      .arg(error.isEmpty() ? QStringLiteral("没有工具") : error),
                  true);
        return;
    }
    if (!m_store->saveLocalIndex(data)) {
        setStatus(QStringLiteral("无法写入本地索引：%1")
                      .arg(m_store->localIndexPath()),
                  true);
        return;
    }

    m_store->setUseLocalFile(true);
    m_loaded = true;
    cancelFetch();
    m_index = index;
    renderIndex();
    updateSubtitle();
    setStatus(QStringLiteral("已导入本地索引 · %1 个工具 · %2")
                  .arg(index.tools.size())
                  .arg(m_store->localIndexPath()));
}

void MarketPage::exportLocalJson() {
    const QByteArray data = m_store->localIndex();
    if (data.isEmpty()) {
        setStatus(QStringLiteral("本地索引文件不存在或为空：%1")
                      .arg(m_store->localIndexPath()),
                  true);
        return;
    }
    QString target = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出市场索引 JSON"),
        QStringLiteral("local_market.json"),
        QStringLiteral("JSON 文件 (*.json);;所有文件 (*)"));
    if (target.isEmpty())
        return;
    if (QFileInfo(target).suffix().isEmpty())
        target += QStringLiteral(".json");

    QFile file(target);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setStatus(QStringLiteral("无法写入导出文件：%1").arg(target), true);
        return;
    }
    const bool ok = file.write(data) == data.size();
    file.close();
    if (!ok) {
        setStatus(QStringLiteral("导出失败：%1").arg(target), true);
        return;
    }
    setStatus(QStringLiteral("已导出本地索引到：%1").arg(target));
}

void MarketPage::editLocalJson() {
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("编辑本地索引 JSON"));
    auto *layout = new QVBoxLayout(&dialog);

    auto *editor = new QPlainTextEdit(&dialog);
    editor->setLineWrapMode(QPlainTextEdit::NoWrap);
    const QByteArray existing = m_store->localIndex();
    editor->setPlainText(
        existing.isEmpty() ? QStringLiteral("{\n  \"tools\": []\n}")
                           : QString::fromUtf8(existing));
    layout->addWidget(editor, 1);

    auto *errorLabel = new QLabel(&dialog);
    errorLabel->setStyleSheet(QStringLiteral("color:#D14B4B;"));
    errorLabel->setWordWrap(true);
    layout->addWidget(errorLabel);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    QByteArray pending;
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&]() {
        const QByteArray data = editor->toPlainText().toUtf8();
        QString error;
        const MarketIndex index = MarketStore::parseIndex(data, &error);
        if (!error.isEmpty() || index.tools.isEmpty()) {
            errorLabel->setText(
                QStringLiteral("JSON 无效：%1")
                    .arg(error.isEmpty() ? QStringLiteral("没有工具") : error));
            return;
        }
        pending = data;
        dialog.accept();
    });
    dialog.resize(640, 480);

    if (dialog.exec() != QDialog::Accepted)
        return;
    if (!m_store->saveLocalIndex(pending)) {
        setStatus(QStringLiteral("无法写入本地索引：%1")
                      .arg(m_store->localIndexPath()),
                  true);
        return;
    }
    if (m_store->usesLocalFile()) {
        loadLocalIndex();
    } else {
        setStatus(QStringLiteral("已保存本地索引：%1")
                      .arg(m_store->localIndexPath()));
    }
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
