#include "app/IconFactory.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPolygonF>

#include <cmath>
#include <functional>

namespace {

QPixmap renderIcon(const std::function<void(QPainter&)>& draw) {
    // Draw at 2x and let QIcon downscale; keeps the toolbar crisp on HiDPI.
    QPixmap pixmap(48, 48);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.scale(2.0, 2.0);
    draw(painter);
    painter.end();
    return pixmap;
}

void drawArrow(QPainter& painter, const QPointF& from, const QPointF& to, const QColor& color) {
    painter.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawLine(from, to);

    QPointF direction = to - from;
    const double length = std::hypot(direction.x(), direction.y());
    if (length < 1e-6) {
        return;
    }
    direction /= length;
    const QPointF perpendicular(-direction.y(), direction.x());

    constexpr double headLength = 3.2;
    constexpr double headHalfWidth = 1.7;
    QPolygonF head;
    head << to << (to - direction * headLength + perpendicular * headHalfWidth)
         << (to - direction * headLength - perpendicular * headHalfWidth);

    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawPolygon(head);
    painter.setBrush(Qt::NoBrush);
}

void drawCube(QPainter& painter, const QColor& color, double leftFill = 0.0, double rightFill = 0.0,
              double topFill = 0.0) {
    const QPolygonF top(QVector<QPointF>{QPointF(12.0, 3.0), QPointF(19.0, 6.5),
                                         QPointF(12.0, 10.0), QPointF(5.0, 6.5)});
    const QPolygonF left(QVector<QPointF>{QPointF(5.0, 6.5), QPointF(12.0, 10.0),
                                          QPointF(12.0, 19.0), QPointF(5.0, 15.5)});
    const QPolygonF right(QVector<QPointF>{QPointF(12.0, 10.0), QPointF(19.0, 6.5),
                                           QPointF(19.0, 15.5), QPointF(12.0, 19.0)});

    auto fill = [&](const QPolygonF& polygon, double alpha) {
        if (alpha <= 0.0) {
            return;
        }
        QColor fillColor = color;
        fillColor.setAlphaF(alpha);
        painter.setPen(Qt::NoPen);
        painter.setBrush(fillColor);
        painter.drawPolygon(polygon);
    };

    fill(top, topFill);
    fill(left, leftFill);
    fill(right, rightFill);

    painter.setPen(QPen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawPolygon(top);
    painter.drawPolygon(left);
    painter.drawPolygon(right);
}

} // namespace

QIcon IconFactory::view(proto::ViewPreset preset, const QColor& color) {
    const QPixmap pixmap = renderIcon([&](QPainter& painter) {
        switch (preset) {
        case proto::ViewPreset::Front:
            drawCube(painter, color, 0.30, 0.0, 0.0);
            drawArrow(painter, QPointF(2.0, 22.0), QPointF(7.0, 17.0), color);
            break;
        case proto::ViewPreset::Back:
            drawCube(painter, color, 0.0, 0.30, 0.0);
            drawArrow(painter, QPointF(17.0, 7.0), QPointF(22.0, 2.0), color);
            break;
        case proto::ViewPreset::Left:
            drawCube(painter, color, 0.22, 0.0, 0.0);
            drawArrow(painter, QPointF(21.0, 20.0), QPointF(16.0, 20.0), color);
            break;
        case proto::ViewPreset::Right:
            drawCube(painter, color, 0.0, 0.22, 0.0);
            drawArrow(painter, QPointF(16.0, 20.0), QPointF(21.0, 20.0), color);
            break;
        case proto::ViewPreset::Top:
            drawCube(painter, color, 0.0, 0.0, 0.40);
            drawArrow(painter, QPointF(12.0, 1.0), QPointF(12.0, 6.0), color);
            break;
        case proto::ViewPreset::Bottom:
            drawCube(painter, color, 0.0, 0.0, 0.18);
            drawArrow(painter, QPointF(12.0, 23.0), QPointF(12.0, 18.0), color);
            break;
        case proto::ViewPreset::Isometric:
            drawCube(painter, color, 0.16, 0.26, 0.36);
            break;
        }
    });
    return QIcon(pixmap);
}

QIcon IconFactory::fit(const QColor& color) {
    const QPixmap pixmap = renderIcon([&](QPainter& painter) {
        painter.setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(QRectF(9.0, 9.0, 6.0, 6.0));
        drawArrow(painter, QPointF(8.0, 12.0), QPointF(3.0, 12.0), color);
        drawArrow(painter, QPointF(16.0, 12.0), QPointF(21.0, 12.0), color);
        drawArrow(painter, QPointF(12.0, 8.0), QPointF(12.0, 3.0), color);
        drawArrow(painter, QPointF(12.0, 16.0), QPointF(12.0, 21.0), color);
    });
    return QIcon(pixmap);
}

QIcon IconFactory::grid(const QColor& color) {
    const QPixmap pixmap = renderIcon([&](QPainter& painter) {
        painter.setPen(QPen(color, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        for (int i = 0; i < 4; ++i) {
            const double value = 4.0 + i * (16.0 / 3.0);
            painter.drawLine(QPointF(value, 4.0), QPointF(value, 20.0));
            painter.drawLine(QPointF(4.0, value), QPointF(20.0, value));
        }
    });
    return QIcon(pixmap);
}

QIcon IconFactory::axes(const QColor& color) {
    const QPixmap pixmap = renderIcon([&](QPainter& painter) {
        drawArrow(painter, QPointF(6.0, 18.0), QPointF(20.0, 18.0), QColor(220, 65, 65));
        drawArrow(painter, QPointF(6.0, 18.0), QPointF(6.0, 4.0), QColor(55, 165, 85));
        drawArrow(painter, QPointF(6.0, 18.0), QPointF(14.0, 9.0), QColor(60, 105, 220));
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(QPointF(6.0, 18.0), 1.2, 1.2);
    });
    return QIcon(pixmap);
}

QIcon IconFactory::mesh(const QColor& color) {
    const QPixmap pixmap = renderIcon([&](QPainter& painter) {
        drawCube(painter, color, 0.12, 0.20, 0.28);
    });
    return QIcon(pixmap);
}

QIcon IconFactory::document(const QColor& color) {
    const QPixmap pixmap = renderIcon([&](QPainter& painter) {
        painter.setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);

        QPainterPath page;
        page.moveTo(5.0, 3.0);
        page.lineTo(14.0, 3.0);
        page.lineTo(19.0, 8.0);
        page.lineTo(19.0, 21.0);
        page.lineTo(5.0, 21.0);
        page.closeSubpath();
        painter.drawPath(page);

        painter.drawLine(QPointF(14.0, 3.0), QPointF(14.0, 8.0));
        painter.drawLine(QPointF(14.0, 8.0), QPointF(19.0, 8.0));
        painter.drawLine(QPointF(8.0, 12.0), QPointF(16.0, 12.0));
        painter.drawLine(QPointF(8.0, 15.5), QPointF(16.0, 15.5));
    });
    return QIcon(pixmap);
}

QIcon IconFactory::robot(const QColor& color) {
    const QPixmap pixmap = renderIcon([&](QPainter& painter) {
        painter.setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawLine(QPointF(6.0, 18.0), QPointF(11.0, 11.0));
        painter.drawLine(QPointF(11.0, 11.0), QPointF(18.0, 15.0));

        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(QPointF(6.0, 18.0), 2.2, 2.2);
        painter.drawEllipse(QPointF(11.0, 11.0), 2.2, 2.2);
        painter.drawEllipse(QPointF(18.0, 15.0), 2.2, 2.2);
    });
    return QIcon(pixmap);
}
