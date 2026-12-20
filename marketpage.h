/**
 * @file marketpage.h
 * @brief 「工具市场」页面：展示 CTMarket 索引，仅在手动刷新时联网。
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
#ifndef MARKETPAGE_H
#define MARKETPAGE_H

#include <QWidget>

#include "marketstore.h"

class QLabel;
class QLineEdit;
class QListWidget;
class QNetworkAccessManager;
class QNetworkReply;
class QPushButton;

class MarketPage : public QWidget {
    Q_OBJECT
public:
    /// @p configDir 用于存放仓库源设置（settings.json），为空时退回 @p dataDir。
    MarketPage(const QString &dataDir, const QString &configDir,
               QWidget *parent = nullptr);
    ~MarketPage() override;

protected:
    // 首次显示只加载本地数据，不产生任何网络请求。
    void showEvent(QShowEvent *event) override;
    // 跟随深浅主题刷新配色。
    void changeEvent(QEvent *event) override;

private:
    void ensureLoaded();
    // 按当前模式重新加载：本地模式读本地索引，网络模式只渲染缓存，不自动联网。
    void reloadFromSource();
    // 本地文件模式：直接读取插件数据目录中的 local_market.json。
    void loadLocalIndex();
    // 网络模式：渲染上次缓存的索引，不发起请求。
    void renderCachedIndex();
    void updateSubtitle();
    void startFetch();
    void cancelFetch();
    void requestCandidate();
    void finishFetch(QNetworkReply *reply);
    // 打开仓库设置（WConfigWidget），保存后按新模式重新加载。
    void editSource();
    // 打开当前索引仓库页面。
    void openSource();
    // 本地索引 JSON 管理：导入、导出、编辑。
    void importLocalJson();
    void exportLocalJson();
    void editLocalJson();
    void renderIndex();
    void clearRows();
    void applyFilter();
    void applyThemeStyle();
    void setStatus(const QString &text, bool error = false);

    MarketStore *m_store = nullptr;
    QNetworkAccessManager *m_network = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_subtitle = nullptr;
    QLabel *m_status = nullptr;
    QLineEdit *m_search = nullptr;
    QPushButton *m_visit = nullptr;
    QPushButton *m_source = nullptr;
    QPushButton *m_refresh = nullptr;
    QPushButton *m_import = nullptr;
    QPushButton *m_export = nullptr;
    QPushButton *m_edit = nullptr;
    QListWidget *m_list = nullptr;
    QNetworkReply *m_reply = nullptr;
    MarketIndex m_index;
    QList<QUrl> m_candidates;
    int m_candidateIndex = 0;
    bool m_loaded = false;
    bool m_fetching = false;
    bool m_applyingStyle = false;
};

#endif // MARKETPAGE_H
