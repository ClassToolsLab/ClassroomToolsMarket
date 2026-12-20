/**
 * @file fastghtile.cpp
 * @brief qfastgh 磁贴入口与调用辅助实现。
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
#include "fastghtile.h"

#include "WECore/def/wedef.h"
#include "WECore/metadata/WEvent.h"
#include "WECore/plugin/wplugindata.h"
#include "WECore/service/wserviceregistry.h"
#include "WECore/system/wurlscheme.h"
#include "WECore/widget/wwidgetmanager.h"

#include <QLabel>
#include <QPushButton>
#include <QShowEvent>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>

namespace {

qfastgh::QFastGhInterface *fastGhInterface() {
    if (!PData || !PClass)
        return nullptr;
    auto *registry = PClass->serviceRegistry();
    if (!registry)
        return nullptr;
    const QList<we::ServiceInfo> services =
        registry->discover(QStringLiteral(QFASTGHINTERFACE_IID));
    for (const we::ServiceInfo &info : services) {
        if (auto *iface = qobject_cast<qfastgh::QFastGhInterface *>(info.provider))
            return iface;
    }
    return nullptr;
}

} // namespace

FastGhTilePage::FastGhTilePage(QWidget *parent) : QWidget(parent) {
    m_root = new QVBoxLayout(this);
    m_root->setContentsMargins(0, 0, 0, 0);
    m_root->setSpacing(0);

    m_status = new QLabel(QStringLiteral("正在装载 qfastgh…"), this);
    m_status->setAlignment(Qt::AlignCenter);
    m_status->setWordWrap(true);
    m_status->setStyleSheet(QStringLiteral("color:palette(mid);"));
    m_root->addWidget(m_status, 1);
}

void FastGhTilePage::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    ensureEmbedded();
}

void FastGhTilePage::ensureEmbedded() {
    if (m_embedded)
        return;
    auto *iface = fastGhInterface();
    if (!iface) {
        if (m_status)
            m_status->setText(
                QStringLiteral("未找到 qfastgh 插件接口，请确认插件已加载。"));
        return;
    }
    QWidget *page = iface->page();
    if (!page) {
        if (m_status)
            m_status->setText(QStringLiteral("qfastgh 页面创建失败。"));
        return;
    }
    if (m_status) {
        m_root->removeWidget(m_status);
        m_status->deleteLater();
        m_status = nullptr;
    }
    m_root->addWidget(page, 1);
    m_embedded = true;
}

bool FastGhTilePage::openWindow() {
    if (auto *iface = fastGhInterface()) {
        iface->openWindow();
        return true;
    }
    return false;
}

bool FastGhTilePage::openRepository(const QString &fullName) {
    if (auto *iface = fastGhInterface()) {
        iface->openRepository(fullName);
        return true;
    }
    return false;
}

bool FastGhTilePage::showInShell() {
    if (!PData || !PClass)
        return false;
    auto *urlScheme = PClass->urlScheme();
    auto *widgetManager = PClass->widgetManager();
    if (!urlScheme || !widgetManager)
        return false;
    const QString scheme = urlScheme->preferredScheme();
    if (scheme.isEmpty())
        return false;

    // 复用外壳已有的 URL 路由：suite?key=fastgh 会打开/前置 qfastgh 页面标签。
    QUrl url(scheme + QStringLiteral("://suite"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("key"), QStringLiteral("fastgh"));
    url.setQuery(query);

    we::WEvent event(QString::fromLatin1(we::Consts::Topics::Url));
    event.msg.map.insert(QString::fromLatin1(we::Consts::Data::Url),
                         QVariant::fromValue(url));
    event.msg.map.insert(QString::fromLatin1(we::Consts::Data::Plugin),
                         QString());
    widgetManager->publish(event);
    return true;
}

bool FastGhTilePage::downloadUrl(const QString &url, const QString &savePath,
                                 const QString &name,
                                 qfastgh::DownloadCallback callback) {
    if (auto *iface = fastGhInterface()) {
        iface->downloadUrl(url, savePath, name, std::move(callback));
        return true;
    }
    return false;
}
