/**
 * @file marketpage.h
 * @brief 「工具市场」页面：惰性拉取 CTMarket 索引并展示工具列表。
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
    // 首次显示才访问网络，插件加载时不产生任何请求。
    void showEvent(QShowEvent *event) override;
    // 跟随深浅主题刷新配色。
    void changeEvent(QEvent *event) override;

private:
    void ensureLoaded();
    // 本地文件模式：直接读取文件，不产生网络请求。
    void loadLocalIndex();
    void updateSubtitle();
    void startFetch();
    void cancelFetch();
    void requestCandidate();
    void finishFetch(QNetworkReply *reply);
    // 常规地址全部失败时，尝试通过 qfastgh 接口下载索引。
    void tryFastGhFallback(const QString &reason);
    void applyDownloadedIndex(const QByteArray &data);
    // 打开仓库设置（WConfigWidget），保存后清缓存并重新拉取。
    void editSource();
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
    QPushButton *m_source = nullptr;
    QPushButton *m_refresh = nullptr;
    QListWidget *m_list = nullptr;
    QNetworkReply *m_reply = nullptr;
    MarketIndex m_index;
    QList<QUrl> m_candidates;
    int m_candidateIndex = 0;
    bool m_loaded = false;
    bool m_fetching = false;
    bool m_fallbackTried = false;
    bool m_applyingStyle = false;
};

#endif // MARKETPAGE_H
