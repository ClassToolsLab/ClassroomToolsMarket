/**
 * @file classroomtoolsmarketplugin.h
 * @brief ClassroomToolsMarket 插件入口。
 *
 * 向 Suite 外壳注册「工具市场」页面，并通过页面服务的 sidebar 元数据把它
 * 贡献到主界面侧边栏。页面本身惰性拉取 CTMarket 索引，插件加载时不联网。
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
#ifndef CLASSROOMTOOLSMARKETPLUGIN_H
#define CLASSROOMTOOLSMARKETPLUGIN_H

#include "WECore/plugin/wplugininterface.h"

#include <QObject>
#include <QString>
#include <QtPlugin>

class MarketPage;
class FastGhTilePage;

class ClassroomToolsMarketPlugin : public QObject, public WPluginInterface {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID WPluginInterface_iid FILE "metadata.json")
    Q_INTERFACES(WPluginInterface)

public:
    ClassroomToolsMarketPlugin();
    ~ClassroomToolsMarketPlugin() override;

    bool init(we::WMessage &msg) override;
    void recMsg(we::WMessage &msg) override;
    bool deinit(we::WMessage &msg) override;

private:
    MarketPage *m_page = nullptr;
    FastGhTilePage *m_fastGhTile = nullptr;
    QString m_dataDir;
    bool m_inited = false;
};

#endif // CLASSROOMTOOLSMARKETPLUGIN_H
