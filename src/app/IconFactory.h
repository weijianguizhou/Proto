#pragma once

#include "core/ViewPreset.h"

#include <QColor>
#include <QIcon>

class IconFactory {
public:
    static QIcon view(proto::ViewPreset preset, const QColor& color);
    static QIcon fit(const QColor& color);
    static QIcon grid(const QColor& color);
    static QIcon axes(const QColor& color);
    static QIcon mesh(const QColor& color);
    static QIcon document(const QColor& color);
    static QIcon robot(const QColor& color);
};
