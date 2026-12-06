/**
 * @file marketstore.h
 * @brief ClassroomToolsMarket 的配置与索引缓存。
 *
 * 市场索引由独立仓库的 GitHub Action 生成并发布到 CTMarket-Index 分支，
 * 本类只负责：读取用户配置（指向哪个仓库/分支）、拼接下载地址、缓存最近一次
 * 成功的索引、解析 index.json。网络请求由 MarketPage 负责。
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
#ifndef MARKETSTORE_H
#define MARKETSTORE_H

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace we::config {
class WConfig;
class WConfigTemplate;
} // namespace we::config

/// 索引中的一条工具记录。字段与 build_market.py 的输出保持一致。
struct MarketTool {
    QString fullName;   ///< owner/repo
    QString owner;
    QString name;
    QString description;
    QString htmlUrl;
    QString homepage;
    QString language;
    QStringList topics;
    QString updatedAt;
    int stars = 0;
    int forks = 0;
    int openIssues = 0;
    int watchers = 0;
    QString license;         ///< SPDX 或许可证名称
    QString createdAt;
    QString pushedAt;
    QString defaultBranch;
    QString avatarUrl;
    bool archived = false;
    qint64 size = 0;         ///< 仓库体积（KB，GitHub 口径）
};

struct MarketIndex {
    QList<MarketTool> tools;
    QString generatedAt;
    QString topic;
};

class MarketStore {
public:
    /// @p dataDir 用于索引缓存与本地文件相对路径；@p configDir 用于保存
    /// settings.json（为空时退回 @p dataDir）。
    MarketStore(const QString &dataDir, const QString &configDir);
    ~MarketStore();

    /// 设置界面（WConfigWidget）与宿主同步所需的配置对象。
    we::config::WConfig *config() const { return m_config; }

    // getter 每次都读取 WConfig 当前值，设置保存后立即生效，无需重建页面。
    QString owner() const;
    QString repo() const;
    QString branch() const;
    /// 本地索引文件（配置项 localFile）。非空时优先于远程仓库，
    /// 便于离线开发与本地测试。
    QString localFile() const;
    bool usesLocalFile() const { return !localFile().isEmpty(); }
    QString sourceLabel() const;

    /// 切换索引仓库源并写回 settings.json；空字段会被忽略。
    void setSource(const QString &owner, const QString &repo,
                   const QString &branch);
    /// 设置本地索引文件并写回 settings.json；传空字符串恢复远程模式。
    void setLocalFile(const QString &path);
    /// 删除本地索引缓存（切换源后调用，避免展示旧源数据）。
    void clearCache() const;

    /// 缓存是否新鲜（未超过配置的有效期）。
    bool cacheFresh() const;

    QByteArray cachedIndex() const;
    QDateTime cacheTime() const;
    void saveIndex(const QByteArray &data) const;

    /// 候选下载地址：GitHub raw 优先，jsDelivr 作为回退（国内网络更易访问）。
    QList<QUrl> indexUrls() const;

    /// 解析 index.json；失败时通过 @p error 返回可读原因。
    static MarketIndex parseIndex(const QByteArray &data, QString *error);

private:
    void buildTemplate();
    /// settings.json 不存在而旧 market.json 存在时，把旧配置迁移进 WConfig。
    void migrateLegacySettings();
    /// 相对路径按数据目录转为绝对路径，读写两边保持一致。
    QString normalizeLocalFile(const QString &path) const;

    QDir m_dataDir;
    QDir m_configDir;
    we::config::WConfigTemplate *m_template = nullptr;
    we::config::WConfig *m_config = nullptr;
};

#endif // MARKETSTORE_H
