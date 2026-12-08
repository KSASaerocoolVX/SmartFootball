#include "ui/FmStyle.h"

#include <cmath>

namespace FmStyle {

QColor positionColor(const QString& position) {
    if (position == "GK") {
        return QColor("#f59e0b");
    }
    if (position == "DEF") {
        return QColor("#38bdf8");
    }
    if (position == "MID") {
        return QColor("#10b981");
    }
    return QColor("#f43f5e");
}

QColor ratingColor(double rating) {
    if (rating >= 7.50) {
        return QColor("#22c55e");
    }
    if (rating >= 7.00) {
        return QColor("#84cc16");
    }
    if (rating >= 6.60) {
        return QColor("#f59e0b");
    }
    return QColor("#ef4444");
}

QColor attributeBarColor(int value) {
    if (value >= 75) {
        return QColor("#22c55e");
    }
    if (value >= 55) {
        return QColor("#8b5cf6");
    }
    return QColor("#f59e0b");
}

QFont font(int pixelSize, bool bold) {
    QFont result("Segoe UI");
    result.setPixelSize(pixelSize);
    result.setBold(bold);
    return result;
}

double starsFromRating(double rating) {
    if (rating >= 8.00) {
        return 5.0;
    }
    if (rating >= 7.50) {
        return 4.5;
    }
    if (rating >= 7.10) {
        return 4.0;
    }
    if (rating >= 6.80) {
        return 3.5;
    }
    if (rating >= 6.40) {
        return 3.0;
    }
    return 2.5;
}

QString starSummary(double rating) {
    if (rating >= 8.00) {
        return "★★★★★  5.0★  Игрок мирового класса";
    }
    if (rating >= 7.50) {
        return "★★★★☆  4.5★  Звезда Премьер-лиги";
    }
    if (rating >= 7.10) {
        return "★★★★   4.0★  Твёрдый игрок основы";
    }
    if (rating >= 6.80) {
        return "★★★☆   3.5★  Надёжный игрок состава";
    }
    if (rating >= 6.40) {
        return "★★★    3.0★  Ротация / перспектива";
    }
    return "★★☆    2.5★  Запасной вариант";
}

QPainterPath starPath(const QPointF& center, double outerR, double innerR) {
    constexpr double kPi = 3.14159265358979323846;
    QPainterPath path;
    for (int i = 0; i < 10; ++i) {
        const double r = (i % 2 == 0) ? outerR : innerR;
        const double angle = -kPi / 2.0 + (i * kPi) / 5.0;
        const QPointF pt(center.x() + r * std::cos(angle), center.y() + r * std::sin(angle));
        if (i == 0) {
            path.moveTo(pt);
        } else {
            path.lineTo(pt);
        }
    }
    path.closeSubpath();
    return path;
}

std::vector<AttributeRow> attributeRows(const Player& player) {
    return {
        {"Атака", player.attackScore()},
        {"Созидание", player.creativityScore()},
        {"Влияние", player.influenceScore()},
        {"Форма", player.formScore()},
        {"Минуты", player.availabilityScore()},
    };
}

}  // namespace FmStyle
