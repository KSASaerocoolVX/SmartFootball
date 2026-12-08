#include "ui/FmAnalyticsWidget.h"

#include "ui/FmStyle.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;

// Значения одной шкалы: valA — основной игрок, valB — игрок для сравнения.
struct AttrMetric {
    QString label;
    int valA = 0;
    int valB = 0;
};

// Вершина радара: index — номер оси (0 смотрит вверх), ratio — доля радиуса.
QPointF radarVertex(const QPointF& center, double radius, int index, double ratio) {
    const double angle = -kPi / 2.0 + (2.0 * kPi * index) / 5.0;
    const double r = radius * ratio;
    return QPointF(center.x() + r * std::cos(angle), center.y() + r * std::sin(angle));
}

void drawAttributeBars(QPainter& p, const QRect& area, const std::vector<AttrMetric>& metrics, bool hasCompare) {
    if (area.height() < 60 || metrics.empty()) {
        return;
    }

    const QFont labelFont = FmStyle::font(11, true);
    const int n = static_cast<int>(metrics.size());
    const int rowStep = area.height() / n;
    const int labelH = QFontMetrics(labelFont).height();

    for (int i = 0; i < n; ++i) {
        const int y = area.top() + i * rowStep;
        const int x = area.left();
        const int w = area.width();

        p.setFont(labelFont);
        p.setPen(QColor("#cbd5e1"));
        p.drawText(QRect(x, y, w - 58, labelH), Qt::AlignLeft | Qt::AlignVCenter, metrics[i].label);

        if (hasCompare) {
            p.setPen(QColor("#e2e8f0"));
            p.drawText(QRect(x, y, w, labelH), Qt::AlignRight | Qt::AlignVCenter,
                       QString("%1 vs %2").arg(metrics[i].valA).arg(metrics[i].valB));

            const int barY1 = y + labelH + 3;
            const int barY2 = barY1 + 7;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#14121f"));
            p.drawRoundedRect(QRect(x, barY1, w, 5), 2, 2);
            p.drawRoundedRect(QRect(x, barY2, w, 5), 2, 2);

            p.setBrush(QColor("#38bdf8"));
            p.drawRoundedRect(QRect(x, barY1, std::max(2, w * std::clamp(metrics[i].valA, 0, 100) / 100), 5), 2, 2);
            p.setBrush(QColor("#f59e0b"));
            p.drawRoundedRect(QRect(x, barY2, std::max(2, w * std::clamp(metrics[i].valB, 0, 100) / 100), 5), 2, 2);
        } else {
            p.setPen(QColor("#a78bfa"));
            p.drawText(QRect(x, y, w, labelH), Qt::AlignRight | Qt::AlignVCenter, QString::number(metrics[i].valA));

            const int barY = y + labelH + 4;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#14121f"));
            p.drawRoundedRect(QRect(x, barY, w, 6), 3, 3);
            p.setBrush(FmStyle::attributeBarColor(metrics[i].valA));
            p.drawRoundedRect(QRect(x, barY, std::max(2, w * std::clamp(metrics[i].valA, 0, 100) / 100), 6), 3, 3);
        }
    }
}

// Мини-поле: атака направлена вверх, точка показывает зону позиции игрока.
void drawMiniPitch(QPainter& p, const QRect& pitchBox, const QString& position) {
    if (pitchBox.width() < 80 || pitchBox.height() < 90) {
        return;
    }

    QPainterPath clipPath;
    clipPath.addRoundedRect(pitchBox, 6, 6);
    p.save();
    p.setClipPath(clipPath);

    // Полосы подстриженного газона.
    const int stripes = 6;
    const double stripeH = static_cast<double>(pitchBox.height()) / stripes;
    for (int i = 0; i < stripes; ++i) {
        const QRectF r(pitchBox.left(), pitchBox.top() + i * stripeH, pitchBox.width(), stripeH + 1.0);
        p.fillRect(r, (i % 2 == 0) ? QColor("#14532d") : QColor("#166534"));
    }

    // Разметка: бровки, центральная линия и круг, штрафные.
    const QRectF mark = QRectF(pitchBox).adjusted(10, 8, -10, -8);
    p.setPen(QPen(QColor(255, 255, 255, 135), 1.4));
    p.setBrush(Qt::NoBrush);
    p.drawRect(mark);

    const double midY = mark.center().y();
    p.drawLine(QPointF(mark.left(), midY), QPointF(mark.right(), midY));
    p.drawEllipse(QPointF(mark.center().x(), midY), mark.width() * 0.18, mark.width() * 0.18);

    const double boxW = mark.width() * 0.56;
    const double boxH = mark.height() * 0.18;
    p.drawRect(QRectF(mark.center().x() - boxW / 2.0, mark.top(), boxW, boxH));
    p.drawRect(QRectF(mark.center().x() - boxW / 2.0, mark.bottom() - boxH, boxW, boxH));

    // Точка роли: вратарь у своих ворот, нападающий у чужих.
    double normY = 0.22;
    if (position == "GK") {
        normY = 0.88;
    } else if (position == "DEF") {
        normY = 0.70;
    } else if (position == "MID") {
        normY = 0.48;
    }

    const QPointF dotPos(mark.center().x(), mark.top() + mark.height() * normY);
    const QColor posCol = FmStyle::positionColor(position);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(posCol.red(), posCol.green(), posCol.blue(), 80));
    p.drawEllipse(dotPos, 16, 16);

    p.setBrush(posCol);
    p.setPen(QPen(QColor("#ffffff"), 1.6));
    p.drawEllipse(dotPos, 10, 10);

    p.setFont(FmStyle::font(9, true));
    p.setPen(QColor("#090d16"));
    p.drawText(QRectF(dotPos.x() - 14, dotPos.y() - 8, 28, 16), Qt::AlignCenter, position);

    p.restore();
    p.setPen(QPen(QColor("#312c4a"), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(pitchBox, 6, 6);
}

}  // namespace

FmAnalyticsWidget::FmAnalyticsWidget(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void FmAnalyticsWidget::setPlayers(const Player* primary, const Player* compare) {
    m_hasPlayer = primary != nullptr;
    m_player = primary ? *primary : Player{};

    // Сравнивать игрока с самим собой нет смысла.
    m_hasCompare = primary && compare && compare->id != primary->id;
    m_comparePlayer = m_hasCompare ? *compare : Player{};
    update();
}

void FmAnalyticsWidget::setShowPitch(bool show) {
    m_showPitch = show;
    update();
}

QSize FmAnalyticsWidget::minimumSizeHint() const {
    return QSize(360, 250);
}

QSize FmAnalyticsWidget::sizeHint() const {
    return QSize(460, 320);
}

void FmAnalyticsWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRect card = rect().adjusted(1, 1, -1, -1);
    p.setBrush(QColor("#1f1c2e"));
    p.setPen(QPen(QColor("#312c4a"), 1));
    p.drawRoundedRect(card, 8, 8);

    if (!m_hasPlayer) {
        p.setFont(FmStyle::font(13, true));
        p.setPen(QColor("#94a3b8"));
        p.drawText(card.adjusted(16, 16, -16, -16), Qt::AlignCenter | Qt::TextWordWrap,
                   "Выберите игрока, чтобы увидеть радар атрибутов и роль на поле");
        return;
    }

    // Заголовок и легенда.
    const int pad = 14;
    const QFont titleFont = FmStyle::font(12, true);
    const int headerH = QFontMetrics(titleFont).height() + 8;
    const QRect headerRect(card.left() + pad, card.top() + 10, card.width() - pad * 2, headerH);
    p.setFont(titleFont);
    p.setPen(QColor("#cbd5e1"));
    p.drawText(headerRect, Qt::AlignLeft | Qt::AlignVCenter,
               m_hasCompare ? "СРАВНЕНИЕ АТРИБУТОВ" : "РАДАР АТРИБУТОВ И РОЛЬ");

    const QFont legendFont = FmStyle::font(11, true);
    p.setFont(legendFont);
    if (m_hasCompare) {
        const QString legB = QString("● %1").arg(m_comparePlayer.name);
        const QString legA = QString("● %1").arg(m_player.name);
        const int wB = QFontMetrics(legendFont).horizontalAdvance(legB);
        p.setPen(QColor("#f59e0b"));
        p.drawText(headerRect, Qt::AlignRight | Qt::AlignVCenter, legB);
        p.setPen(QColor("#38bdf8"));
        p.drawText(headerRect.adjusted(0, 0, -(wB + 12), 0), Qt::AlignRight | Qt::AlignVCenter, legA);
    } else {
        p.setPen(QColor("#94a3b8"));
        p.drawText(headerRect, Qt::AlignRight | Qt::AlignVCenter, "ИНДЕКС 0–100");
    }

    const QRect contentRect(card.left() + pad, headerRect.bottom() + 6,
                            card.width() - pad * 2, card.bottom() - headerRect.bottom() - pad - 6);
    if (contentRect.height() < 120 || contentRect.width() < 220) {
        return;
    }

    // Слева радар, справа мини-поле с полосами (или только полосы при сравнении).
    const int leftW = static_cast<int>(contentRect.width() * 0.54);
    const QRect radarArea(contentRect.left(), contentRect.top(), leftW - 8, contentRect.height());
    const QRect rightArea(radarArea.right() + 14, contentRect.top(),
                          contentRect.right() - radarArea.right() - 14, contentRect.height());

    std::vector<AttrMetric> metrics;
    const auto rowsA = FmStyle::attributeRows(m_player);
    const auto rowsB = FmStyle::attributeRows(m_comparePlayer);
    for (size_t i = 0; i < rowsA.size(); ++i) {
        metrics.push_back({rowsA[i].label, rowsA[i].value, m_hasCompare ? rowsB[i].value : 0});
    }

    const QFont labelFont = FmStyle::font(11, true);
    const QFontMetrics labelFm(labelFont);
    int maxLblW = 0;
    for (const auto& m : metrics) {
        maxLblW = std::max(maxLblW, labelFm.horizontalAdvance(m.label));
    }
    const int availW = radarArea.width() - maxLblW * 2 - 20;
    const int availH = radarArea.height() - labelFm.height() * 2 - 22;
    const double radius = std::max(36.0, std::min(availW, availH) / 2.0);
    const QPointF center(radarArea.center().x(), radarArea.center().y() + 4);

    // Сетка: 4 пятиугольника (25/50/75/100) и лучи.
    for (int ring = 1; ring <= 4; ++ring) {
        QPolygonF poly;
        for (int i = 0; i < 5; ++i) {
            poly << radarVertex(center, radius, i, ring * 0.25);
        }
        p.setBrush(ring == 4 ? QColor("#171426") : QColor(Qt::transparent));
        p.setPen(QPen(QColor(ring == 4 ? "#433c66" : "#2d2846"), 1.0));
        p.drawPolygon(poly);
    }
    p.setPen(QPen(QColor("#2c2745"), 1.0));
    for (int i = 0; i < 5; ++i) {
        p.drawLine(center, radarVertex(center, radius, i, 1.0));
    }

    // Многоугольник игрока (secondary — второй игрок при сравнении).
    const auto drawPlayerPoly = [&](bool secondary, const QColor& stroke, const QColor& fill) {
        QPolygonF poly;
        for (int i = 0; i < 5; ++i) {
            const int v = secondary ? metrics[i].valB : metrics[i].valA;
            poly << radarVertex(center, radius, i, std::clamp(v, 5, 100) / 100.0);
        }
        p.setBrush(fill);
        p.setPen(QPen(stroke, 2.0));
        p.drawPolygon(poly);

        p.setBrush(stroke);
        p.setPen(Qt::NoPen);
        for (const QPointF& pt : poly) {
            p.drawEllipse(pt, 3.0, 3.0);
        }
    };

    if (m_hasCompare) {
        drawPlayerPoly(false, QColor("#38bdf8"), QColor(56, 189, 248, 75));
        drawPlayerPoly(true, QColor("#f59e0b"), QColor(245, 158, 11, 70));
    } else {
        drawPlayerPoly(false, QColor("#a78bfa"), QColor(139, 92, 246, 95));
    }

    // Подписи осей вокруг внешнего пятиугольника.
    p.setFont(labelFont);
    p.setPen(QColor("#cbd5e1"));
    const std::array<int, 5> alignFlags = {
        Qt::AlignHCenter | Qt::AlignBottom,
        Qt::AlignLeft | Qt::AlignVCenter,
        Qt::AlignLeft | Qt::AlignTop,
        Qt::AlignRight | Qt::AlignTop,
        Qt::AlignRight | Qt::AlignVCenter
    };
    const std::array<QPointF, 5> labelOffsets = {
        QPointF(-maxLblW / 2.0, -labelFm.height() - 5),
        QPointF(6, -labelFm.height() / 2.0),
        QPointF(4, 3),
        QPointF(-maxLblW - 4, 3),
        QPointF(-maxLblW - 6, -labelFm.height() / 2.0)
    };
    for (int i = 0; i < 5; ++i) {
        const QPointF pt = radarVertex(center, radius, i, 1.0) + labelOffsets[i];
        p.drawText(QRectF(pt.x(), pt.y(), maxLblW + 4, labelFm.height() + 4), alignFlags[i], metrics[i].label);
    }

    // Справа: мини-поле и полосы или двойные полосы сравнения.
    if (m_showPitch && !m_hasCompare) {
        const int pitchH = std::min(155, std::max(95, static_cast<int>(rightArea.height() * 0.46)));
        const QRect pitchRect(rightArea.left(), rightArea.top(), rightArea.width(), pitchH);
        drawMiniPitch(p, pitchRect, m_player.position);

        const QRect barsRect(rightArea.left(), pitchRect.bottom() + 10,
                             rightArea.width(), rightArea.bottom() - pitchRect.bottom() - 10);
        drawAttributeBars(p, barsRect, metrics, false);
    } else {
        drawAttributeBars(p, rightArea, metrics, m_hasCompare);
    }
}
