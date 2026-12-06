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
// 旧版手写配置，仅用于迁移。
const QString kLegacyConfigFile = QStringLiteral("market.json");
const QString kCacheFile = QStringLiteral("market_index.json");

const QString kOwnerKey = QStringLiteral("owner");
const QString kRepoKey = QStringLiteral("repo");
const QString kBranchKey = QStringLiteral("branch");
const QString kLocalFileKey = QStringLiteral("localFile");
const QString kCacheMinutesKey = QStringLiteral("cacheMinutes");

const QString kDefaultOwner = QStringLiteral("ClassToolsLab");
const QString kDefaultRepo = QStringLiteral("CTMarket-Index");
const QString kDefaultBranch = QStringLiteral("CTMarket-Index");
constexpr int kDefaultCacheMinutes = 360;

QString readString(const QJsonObject &obj, const QString &key,
                   const QString &fallback = QString()) {
    const QString value = obj.value(key).toString().trimmed();
    return value.isEmpty() ? fallback : value;
}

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

    migrateLegacySettings();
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
    // 复用 WECore 内置的浏览控件（file 为 WConfigPathEditor 的文件模式）。
    m_template->addCustom(
        QString(), kLocalFileKey,
        WConfigItemInfo()
            .defaultValue(QString())
            .defaultItem(QStringLiteral("file"))
            .displayName(QStringLiteral("本地索引文件"))
            .description(QStringLiteral("留空则使用远程仓库")));
    m_template->addInt(
        QString(), kCacheMinutesKey,
        WConfigItemInfo().defaultValue(kDefaultCacheMinutes)
            .displayName(QStringLiteral("缓存有效期（分钟）"))
            .description(QStringLiteral("索引缓存超过该时长后自动刷新")));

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

void MarketStore::migrateLegacySettings() {
    // settings.json 已存在（或从未写过 market.json）时无需迁移。
    if (QFile::exists(m_configDir.filePath(kSettingsFile)))
        return;
    QFile file(m_dataDir.filePath(kLegacyConfigFile));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    const QJsonObject obj = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    if (obj.isEmpty())
        return;

    m_config->setValue(kOwnerKey,
                       readString(obj, QStringLiteral("owner"), kDefaultOwner));
    m_config->setValue(kRepoKey,
                       readString(obj, QStringLiteral("repo"), kDefaultRepo));
    m_config->setValue(kBranchKey,
                       readString(obj, QStringLiteral("branch"), kDefaultBranch));
    m_config->setValue(kLocalFileKey,
                       normalizeLocalFile(readString(obj, QStringLiteral("file"))));
    const int minutes = obj.value(QStringLiteral("cacheMinutes")).toInt();
    m_config->setValue(kCacheMinutesKey,
                       minutes > 0 ? minutes : kDefaultCacheMinutes);
    m_config->save();
}

QString MarketStore::normalizeLocalFile(const QString &path) const {
    const QString clean = path.trimmed();
    if (clean.isEmpty())
        return QString();
    const QString absolute = QDir::isRelativePath(clean)
                                 ? m_dataDir.absoluteFilePath(clean)
                                 : clean;
    return QDir::cleanPath(absolute);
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

QString MarketStore::localFile() const {
    if (!m_config)
        return QString();
    return normalizeLocalFile(m_config->getValue(kLocalFileKey).toString());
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

void MarketStore::setLocalFile(const QString &path) {
    if (!m_config)
        return;
    m_config->setValue(kLocalFileKey, normalizeLocalFile(path));
    m_config->save();
}

void MarketStore::clearCache() const {
    QFile::remove(m_dataDir.filePath(kCacheFile));
}

QString MarketStore::sourceLabel() const {
    if (usesLocalFile())
        return QStringLiteral("本地文件 %1").arg(localFile());
    return QStringLiteral("%1/%2@%3").arg(owner(), repo(), branch());
}

bool MarketStore::cacheFresh() const {
    const QDateTime time = cacheTime();
    if (!time.isValid())
        return false;
    // 有效期每次从 WConfig 读取，设置保存后立即生效。
    const int minutes = m_config
                            ? m_config->getValue(kCacheMinutesKey).toInt()
                            : 0;
    return time.secsTo(QDateTime::currentDateTime()) <
           qint64(minutes > 0 ? minutes : kDefaultCacheMinutes) * 60;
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
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        file.write(data);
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
