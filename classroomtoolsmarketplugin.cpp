/**
 * @file classroomtoolsmarketplugin.cpp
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
#include "classroomtoolsmarketplugin.h"

#include "fastghtile.h"
#include "marketpage.h"

#include "WECore/def/wedef.h"
#include "WECore/metadata/WEvent.h"
#include "WECore/plugin/wplugin.h"
#include "WECore/plugin/wplugindata.h"
#include "WECore/plugin/wpluginmessage.h"
#include "WECore/service/wserviceregistry.h"
#include "WECore/service/wuipageservice.h"
#include "WECore/utils/wpath.h"
#include "WECore/we/webase.h"
#include "WECore/we/weclass.h"
#include "WECore/widget/wwidgetmanager.h"

#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QRectF>
#include <QUuid>
#include <QVariantMap>
#include <QtSvg/QSvgRenderer>

using namespace we;
using namespace we::Consts;

namespace {
// 无插件实例 UUID 时的回退服务标识。
constexpr auto kSuitePageId = "e8b2c4a7-6f13-4d59-9a2b-0c7d5e1f3a86";
// CTMarket 代 qfastgh 注册的磁贴服务标识（固定 UUID）。
constexpr auto kFastGhTileId = "b3f0a6d2-4c81-4e77-9d3a-1f6b8c2e5a94";
} // namespace

ClassroomToolsMarketPlugin::ClassroomToolsMarketPlugin() = default;

ClassroomToolsMarketPlugin::~ClassroomToolsMarketPlugin() = default;

bool ClassroomToolsMarketPlugin::init(WMessage &msg) {
    if (m_inited)
        return false;
    m_inited = true;

    auto *weBase = qvariant_cast<WEBase *>(msg.map.value(Data::WEBase));
    auto *self = qvariant_cast<WPlugin *>(msg.map.value(Data::Plugin));
    PluginData::setData(weBase);
    PluginData::setPlugin(self);
    PluginData::setWidget(msg.object);

    // 索引缓存放在框架分配的插件数据目录；仓库源设置改存插件配置目录的
    // settings.json（由 WConfig 读写），配置目录为空时退回数据目录。
    if (self)
        m_dataDir = self->dataDir().absolutePath();
    if (m_dataDir.isEmpty()) {
        const QString root = we::WPath(weBase).ensureDataFolder(
            self ? self->localUuid() : QUuid());
        if (!root.isEmpty())
            m_dataDir = QDir(root).filePath(we::Consts::Package::DirData);
    }
    QDir().mkpath(m_dataDir);

    QString configDir;
    if (self) {
        const QDir dir = self->configDir();
        if (!dir.path().isEmpty())
            configDir = dir.absolutePath();
    }
    if (configDir.isEmpty())
        configDir = m_dataDir;

    WWidgetManager *widgetManager =
        weBase ? weBase->getWEClass()->widgetManager() : nullptr;
    WServiceRegistry *serviceRegistry =
        weBase ? weBase->getWEClass()->serviceRegistry() : nullptr;
    if (!widgetManager || !serviceRegistry)
        return true;

    const QString serviceName =
        QString::fromLatin1(uipages::kServiceNamePrefix) +
        (self ? self->localUuid().toString()
              : QString::fromLatin1(kSuitePageId));
    const QString topic = QString::fromLatin1(uipages::kTopicPrefix) + serviceName;
    const QString readmePath =
        self ? QFileInfo(self->path()).dir().filePath("README.md") : QString();

    // 外壳广播收集主题后才创建页面：此前插件不持有任何界面或网络对象。
    widgetManager->subscribe(
        QString::fromLatin1(uipages::kTopicCollect), this,
        SubscribeFunc([this, serviceRegistry, serviceName, topic,
                       readmePath, configDir](const WEvent &) {
            if (m_page)
                return;
            m_page = new MarketPage(m_dataDir, configDir);

            QVariantMap metadata;
            metadata.insert(QString::fromLatin1(uipages::kMetaTitle),
                            QStringLiteral("工具市场"));
            // 用 QSvgRenderer 自行渲染多档图标，不依赖部署 SVG 图标引擎。
            QIcon appIcon;
            QSvgRenderer renderer(QStringLiteral(":/market/icons/app.svg"));
            for (const int size : {24, 48, 96, 256}) {
                QPixmap pixmap(size, size);
                pixmap.fill(Qt::transparent);
                QPainter painter(&pixmap);
                renderer.render(&painter, QRectF(0, 0, size, size));
                appIcon.addPixmap(pixmap);
            }
            metadata.insert(QString::fromLatin1(uipages::kMetaIcon), appIcon);
            metadata.insert(QString::fromLatin1(uipages::kMetaDesc),
                            QStringLiteral("聚合 GitHub topic class-toolkit 的课堂工具"));
            metadata.insert(QString::fromLatin1(uipages::kMetaReadme),
                            readmePath);
            // 侧栏贡献：外壳把它挂进主界面堆栈，而不是生成启动器磁贴。
            metadata.insert(QString::fromLatin1(uipages::kMetaSidebar), true);
            metadata.insert(QString::fromLatin1(uipages::kMetaSidebarIcon),
                            QStringLiteral(":/market/icons/store.svg"));

            serviceRegistry->registerService(
                serviceName, topic, m_page, QStringLiteral("1.0"),
                QString::fromLatin1(uipages::kIfaceId), metadata);

            // 代 qfastgh 注册磁贴入口：qfastgh 自身不贡献页面，仅暴露调用接口。
            if (!m_fastGhTile) {
                m_fastGhTile = new FastGhTilePage;
                QVariantMap tileMeta;
                tileMeta.insert(QString::fromLatin1(uipages::kMetaTitle),
                                QStringLiteral("GitHub 加速"));
                QIcon fastGhIcon;
                QSvgRenderer fastGhRenderer(QStringLiteral(":/market/icons/fastgh.svg"));
                for (const int size : {24, 48, 96, 256}) {
                    QPixmap pixmap(size, size);
                    pixmap.fill(Qt::transparent);
                    QPainter painter(&pixmap);
                    fastGhRenderer.render(&painter, QRectF(0, 0, size, size));
                    fastGhIcon.addPixmap(pixmap);
                }
                tileMeta.insert(QString::fromLatin1(uipages::kMetaIcon), fastGhIcon);
                tileMeta.insert(QString::fromLatin1(uipages::kMetaDesc),
                                QStringLiteral("通过 qfastgh 浏览仓库、管理镜像并下载"));
                // 向 shell 声明友好 URL 标识，避免只能用 page?key=<uuid> 打开。
                tileMeta.insert(QString::fromLatin1(uipages::kMetaKey),
                                QStringLiteral("fastgh"));
                serviceRegistry->registerService(
                    QString::fromLatin1(uipages::kServiceNamePrefix) +
                        QString::fromLatin1(kFastGhTileId),
                    topic + QStringLiteral(".fastgh"), m_fastGhTile,
                    QStringLiteral("1.0"),
                    QString::fromLatin1(uipages::kIfaceId), tileMeta);
            }
        }));

    return true;
}

void ClassroomToolsMarketPlugin::recMsg(WMessage &msg) { Q_UNUSED(msg); }

bool ClassroomToolsMarketPlugin::deinit(WMessage &msg) {
    Q_UNUSED(msg);
    // 页面服务随 provider 销毁自动注销；页面归本插件所有。
    if (m_page) {
        delete m_page;
        m_page = nullptr;
    }
    if (m_fastGhTile) {
        delete m_fastGhTile;
        m_fastGhTile = nullptr;
    }
    return true;
}
