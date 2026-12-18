// SPDX-License-Identifier: GPL-2.0-or-later
#include "edge.h"

namespace KWin
{

class KWIN_EXPORT EdgeFactory : public PluginFactory
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID PluginFactory_iid FILE "metadata.json")
    Q_INTERFACES(KWin::PluginFactory)

public:
    std::unique_ptr<Plugin> create() const override
    {
        return std::make_unique<Edge>();
    }
};

} // namespace KWin

#include "main.moc"
