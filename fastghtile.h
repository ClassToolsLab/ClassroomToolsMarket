/**
 * @file fastghtile.h
 * @brief CTMarket 为 qfastgh 创建的磁贴入口，以及跨插件调用辅助函数。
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
#ifndef FASTGHTILE_H
#define FASTGHTILE_H

#include "qfastghinterface.h"

#include <QWidget>

class QLabel;
class QVBoxLayout;

/// qfastgh 的磁贴页：直接内嵌 qfastgh 页面，不弹出独立窗口。
class FastGhTilePage : public QWidget {
    Q_OBJECT
public:
    explicit FastGhTilePage(QWidget *parent = nullptr);

    static bool openWindow();
    static bool openRepository(const QString &fullName);
    /// 请求外壳（ClassSuite）把 qfastgh 页面切到前台；没有外壳时返回 false。
    static bool showInShell();
    static bool downloadUrl(const QString &url, const QString &savePath,
                            const QString &name,
                            qfastgh::DownloadCallback callback = nullptr);

protected:
    void showEvent(QShowEvent *event) override;

private:
    void ensureEmbedded();

    QLabel *m_status = nullptr;
    QVBoxLayout *m_root = nullptr;
    bool m_embedded = false;
};

#endif // FASTGHTILE_H
