/**
 * @file marketstore.cpp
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
#include "marketstore.h"

#include "WECore/config/WConfig.h"
#include "WECore/config/WConfigItemInfo.h"
#include "WECore/config/WConfigTemplate.h"
#include "WECore/config/WCoreSettings.h"
#include "WECore/def/wedef.h"
#include "WECore/plugin/wplugin.h"
#include "WECore/plugin/wplugindata.h"
#include "WECore/style/wstyle.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace {

const QString kSettingsFile = QStringLiteral("settings.json");
const QString kCacheFile = QStringLiteral("market_index.json");
const QString kLocalIndexFile = QStringLiteral("local_market.json");

const QString kOwnerKey = QStringLiteral("owner");
const QString kRepoKey = QStringLiteral("repo");
const QString kBranchKey = QStringLiteral("branch");
const QString kUseLocalFileKey = QStringLiteral("useLocalFile");

const QString kDefaultOwner = QStringLiteral("ClassToolsLab");
const QString kDefaultRepo = QStringLiteral("CTMarket-Index");
const QString kDefaultBranch = QStringLiteral("CTMarket-Index");

} // namespace

MarketStore::MarketStore(const QString &dataDir, const QString &configDir)
    : m_dataDir(dataDir),
      m_configDir(configDir.isEmpty() ? dataDir : configDir) {
    if (!m_dataDir.exists())
        QDir().mkpath(m_dataDir.absolutePath());
    if (!m_configDir.exists())
        QDir().mkpath(m_configDir.absolutePath());

    buildTemplate();

    // 设置保存在插件配置目录的 settings.json，由 WConfig 统一读写。
    m_config = new we::config::WConfig;
    m_config->initialize(m_configDir.filePath(kSettingsFile), m_template);

    // 首次运行尚无 settings.json：按模板默认值落盘一次，避免每次启动都读失败。
    if (!QFileInfo::exists(m_configDir.filePath(kSettingsFile)))
        m_config->save();
}

MarketStore::~MarketStore() {
    delete m_config;
    delete m_template;
}

void MarketStore::buildTemplate() {
    using namespace we::config;

    m_template = new WConfigTemplate;
    m_template->addBool(
        QString(), kUseLocalFileKey,
        WConfigItemInfo()
            .defaultValue(false)
            .displayName(QStringLiteral("使用本地索引文件"))
            .description(QStringLiteral(
                "勾选后使用插件数据目录中的 local_market.json，不发起网络请求；可在工具栏导入、导出或编辑该文件")));
    m_template->addString(
        QString(), kOwnerKey,
        WConfigItemInfo().defaultValue(kDefaultOwner)
            .displayName(QStringLiteral("Owner")));
    m_template->addString(
        QString(), kRepoKey,
        WConfigItemInfo().defaultValue(kDefaultRepo)
            .displayName(QStringLiteral("仓库")));
    m_template->addString(
        QString(), kBranchKey,
        WConfigItemInfo().defaultValue(kDefaultBranch)
            .displayName(QStringLiteral("数据分支")));

    // 「关于」页：容器型 display 项，具体内容由设置控件填装。
    m_template->addCustom(QStringLiteral("About"), QStringLiteral("Content"),
                          QStringLiteral("display"));
    m_template->setViewerMeta(QStringLiteral("About"), QStringLiteral("关于"),
                              QStringLiteral("版本、作者与项目主页"));

    // 作为 Active main widget（独立应用）时，像 WStyle 那样把 WECore 基础设置
    // 与样式模板一并构建进本插件的设置模板；在 ClassSuite 中只显示本插件设置。
    if (PPlugin &&
        (PPlugin->isActiveMainWidget() ||
         PPlugin->initArg() == QStringLiteral("start"))) {
        WCoreSettings::buildTemplate(*m_template);
        we::style::WStyle::buildTemplate(
            *m_template, QString::fromLatin1(we::Consts::Config::Style));
    }
}

QString MarketStore::owner() const {
    const QString value = m_config
                              ? m_config->getValue(kOwnerKey).toString().trimmed()
                              : QString();
    return value.isEmpty() ? kDefaultOwner : value;
}

QString MarketStore::repo() const {
    const QString value = m_config
                              ? m_config->getValue(kRepoKey).toString().trimmed()
                              : QString();
    return value.isEmpty() ? kDefaultRepo : value;
}

QString MarketStore::branch() const {
    const QString value =
        m_config ? m_config->getValue(kBranchKey).toString().trimmed() : QString();
    return value.isEmpty() ? kDefaultBranch : value;
}

bool MarketStore::usesLocalFile() const {
    return m_config ? m_config->getValue(kUseLocalFileKey).toBool() : false;
}

void MarketStore::setUseLocalFile(bool useLocal) {
    if (!m_config)
        return;
    m_config->setValue(kUseLocalFileKey, useLocal);
    m_config->save();
}

QString MarketStore::localIndexPath() const {
    return m_dataDir.filePath(kLocalIndexFile);
}

QByteArray MarketStore::localIndex() const {
    QFile file(localIndexPath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QByteArray();
    return file.readAll();
}

bool MarketStore::saveLocalIndex(const QByteArray &data) const {
    QSaveFile file(localIndexPath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(data);
    return file.commit();
}

QString MarketStore::sourceUrl() const {
    // 「访问」指向 API 实际读取的索引 JSON 地址（GitHub raw），便于直接查看/调试。
    const QList<QUrl> urls = indexUrls();
    return urls.isEmpty() ? QString() : urls.first().toString();
}

void MarketStore::setSource(const QString &owner, const QString &repo,
                            const QString &branch) {
    const QString cleanOwner = owner.trimmed();
    const QString cleanRepo = repo.trimmed();
    const QString cleanBranch = branch.trimmed();
    if (cleanOwner.isEmpty() || cleanRepo.isEmpty() || cleanBranch.isEmpty())
        return;
    if (!m_config)
        return;
    m_config->setValue(kOwnerKey, cleanOwner);
    m_config->setValue(kRepoKey, cleanRepo);
    m_config->setValue(kBranchKey, cleanBranch);
    m_config->save();
}

void MarketStore::clearCache() const {
    QFile::remove(m_dataDir.filePath(kCacheFile));
}

QString MarketStore::sourceLabel() const {
    if (usesLocalFile())
        return QStringLiteral("本地索引 %1").arg(localIndexPath());
    return QStringLiteral("%1/%2@%3").arg(owner(), repo(), branch());
}

QByteArray MarketStore::cachedIndex() const {
    QFile file(m_dataDir.filePath(kCacheFile));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QByteArray();
    return file.readAll();
}

QDateTime MarketStore::cacheTime() const {
    const QFileInfo info(m_dataDir.filePath(kCacheFile));
    return info.exists() ? info.lastModified() : QDateTime();
}

void MarketStore::saveIndex(const QByteArray &data) const {
    if (data.isEmpty())
        return;
    QSaveFile file(m_dataDir.filePath(kCacheFile));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    file.write(data);
    file.commit();
}

QList<QUrl> MarketStore::indexUrls() const {
    const QString path =
        QStringLiteral("/%1/%2/%3/index.json").arg(owner(), repo(), branch());
    return {
        QUrl(QStringLiteral("https://raw.githubusercontent.com") + path),
        QUrl(QStringLiteral("https://cdn.jsdelivr.net/gh/%1/%2@%3/index.json")
                 .arg(owner(), repo(), branch())),
    };
}

MarketIndex MarketStore::parseIndex(const QByteArray &data, QString *error) {
    MarketIndex index;
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (doc.isNull() || !doc.isObject()) {
        if (error)
            *error = QStringLiteral("索引不是合法的 JSON：%1")
                         .arg(parseError.errorString());
        return index;
    }

    const QJsonObject root = doc.object();
    const QJsonArray tools = root.value(QStringLiteral("tools")).toArray();
    if (!root.contains(QStringLiteral("tools"))) {
        if (error)
            *error = QStringLiteral("索引缺少 tools 数组");
        return index;
    }

    index.generatedAt = root.value(QStringLiteral("generated_at")).toString();
    index.topic = root.value(QStringLiteral("topic")).toString();

    index.tools.reserve(tools.size());
    for (const QJsonValue &value : tools) {
        const QJsonObject item = value.toObject();
        MarketTool tool;
        tool.fullName = item.value(QStringLiteral("full_name")).toString();
        if (tool.fullName.isEmpty())
            continue;
        tool.owner = item.value(QStringLiteral("owner")).toString();
        tool.name = item.value(QStringLiteral("name")).toString();
        tool.description = item.value(QStringLiteral("description")).toString();
        tool.htmlUrl = item.value(QStringLiteral("html_url")).toString();
        tool.homepage = item.value(QStringLiteral("homepage")).toString();
        tool.language = item.value(QStringLiteral("language")).toString();
        tool.updatedAt = item.value(QStringLiteral("updated_at")).toString();
        tool.stars = item.value(QStringLiteral("stars")).toInt();
        tool.forks = item.value(QStringLiteral("forks")).toInt();
        tool.openIssues = item.value(QStringLiteral("open_issues")).toInt();
        tool.watchers = item.value(QStringLiteral("watchers")).toInt();
        tool.license = item.value(QStringLiteral("license")).toString();
        tool.createdAt = item.value(QStringLiteral("created_at")).toString();
        tool.pushedAt = item.value(QStringLiteral("pushed_at")).toString();
        tool.defaultBranch = item.value(QStringLiteral("default_branch")).toString();
        tool.avatarUrl = item.value(QStringLiteral("avatar_url")).toString();
        tool.archived = item.value(QStringLiteral("archived")).toBool();
        tool.size = static_cast<qint64>(item.value(QStringLiteral("size")).toDouble());
        const QJsonArray topics = item.value(QStringLiteral("topics")).toArray();
        for (const QJsonValue &topic : topics)
            tool.topics.append(topic.toString());
        index.tools.append(tool);
    }

    if (error)
        error->clear();
    return index;
}
