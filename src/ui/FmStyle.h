#pragma once

#include "model/Player.h"

#include <QColor>
#include <QFont>
#include <QPainterPath>
#include <QString>
#include <vector>

// Общие цвета, шрифты и подписи интерфейса в стиле Football Manager.
namespace FmStyle {

QColor positionColor(const QString& position);  // GK жёлтый, DEF голубой, MID зелёный, FWD красный
QColor ratingColor(double rating);              // от зелёного (сильный) до красного
QColor attributeBarColor(int value);            // цвет полосы шкалы 0..100

QFont font(int pixelSize, bool bold = false);

double starsFromRating(double rating);  // от 2.5 до 5 звёзд
QString starSummary(double rating);     // «★★★★★  5.0★  Игрок мирового класса»
QPainterPath starPath(const QPointF& center, double outerR, double innerR);

// Пять шкал 0..100, которые считает модель Player.
struct AttributeRow {
    QString label;
    int value = 0;
};
std::vector<AttributeRow> attributeRows(const Player& player);

}  // namespace FmStyle
