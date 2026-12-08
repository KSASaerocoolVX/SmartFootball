#include "ui/PlayerProfileWidget.h"

#include "ui/FmStyle.h"

#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <vector>

namespace {

void drawFmStarRating(QPainter& p, int x, int y, double stars) {
    const double outerR = 6.2;
    const double innerR = 2.7;
    const double step = 14.0;

    p.setPen(Qt::NoPen);
    for (int i = 0; i < 5; ++i) {
        const QPointF c(x + outerR + i * step, y + outerR);
        const QPainterPath star = FmStyle::starPath(c, outerR, innerR);

        p.setBrush(QColor("#334155"));
        p.drawPath(star);

        if (stars >= i + 1.0) {
            p.setBrush(QColor("#fbbf24"));
            p.drawPath(star);
        } else if (stars >= i + 0.5) {
            // Половина звезды: закрашиваем только левую часть.
            p.save();
            p.setClipRect(QRectF(c.x() - outerR, c.y() - outerR, outerR, outerR * 2.0));
            p.setBrush(QColor("#fbbf24"));
            p.drawPath(star);
            p.restore();
        }
    }
}

}  // namespace

PlayerProfileWidget::PlayerProfileWidget(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void PlayerProfileWidget::setPlayer(const Player* player, const QString& clubName) {
    m_hasPlayer = player != nullptr;
    m_player = player ? *player : Player{};
    m_clubName = clubName;
    update();
}

void PlayerProfileWidget::setPortrait(const QPixmap& portrait) {
    m_portrait = portrait;
    update();
}

void PlayerProfileWidget::setClubBadge(const QPixmap& badge) {
    m_clubBadge = badge;
    update();
}

QSize PlayerProfileWidget::minimumSizeHint() const {
    return QSize(320, 440);
}

QSize PlayerProfileWidget::sizeHint() const {
    return QSize(345, 520);
}

void PlayerProfileWidget::mouseMoveEvent(QMouseEvent* event) {
    const bool hover = m_hasPlayer && m_starRect.contains(event->pos());
    if (hover != m_starHovered) {
        m_starHovered = hover;
        setCursor(hover ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
}

void PlayerProfileWidget::leaveEvent(QEvent*) {
    if (m_starHovered) {
        m_starHovered = false;
        setCursor(Qt::ArrowCursor);
        update();
    }
}

void PlayerProfileWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_hasPlayer && m_starRect.contains(event->pos())) {
        emit favoriteToggled(m_player.id);
    }
}

void PlayerProfileWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QRect card = rect().adjusted(1, 1, -1, -1);
    p.setBrush(QColor("#1f1c2e"));
    p.setPen(QPen(QColor("#312c4a"), 1));
    p.drawRoundedRect(card, 8, 8);

    if (!m_hasPlayer) {
        p.setFont(FmStyle::font(13, true));
        p.setPen(QColor("#94a3b8"));
        p.drawText(card.adjusted(16, 16, -16, -16), Qt::AlignCenter | Qt::TextWordWrap,
                   "Выберите игрока в таблице,\nчтобы открыть быстрый отчёт");
        return;
    }

    const int pad = 12;

    // 1. Портрет (слева сверху). Пока картинки нет — силуэт с позицией.
    const QRect photoRect(card.left() + pad, card.top() + pad, 82, 102);
    p.setBrush(QColor("#14121f"));
    p.setPen(QPen(QColor("#312c4a"), 1));
    p.drawRoundedRect(photoRect, 6, 6);

    if (!m_portrait.isNull()) {
        QPainterPath clip;
        clip.addRoundedRect(photoRect.adjusted(1, 1, -1, -1), 5, 5);
        p.save();
        p.setClipPath(clip);
        const QPixmap scaled = m_portrait.scaled(photoRect.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        const int px = photoRect.left() + (photoRect.width() - scaled.width()) / 2;
        const int py = photoRect.bottom() - scaled.height();
        p.drawPixmap(px, py, scaled);
        p.restore();
    } else {
        p.setBrush(QColor("#26223a"));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPoint(photoRect.center().x(), photoRect.top() + 34), 16, 16);
        p.drawRoundedRect(QRect(photoRect.center().x() - 23, photoRect.top() + 55, 46, 36), 8, 8);
        p.setFont(FmStyle::font(11, true));
        p.setPen(QColor("#94a3b8"));
        p.drawText(photoRect.adjusted(0, 52, 0, 0), Qt::AlignCenter, m_player.position);
    }

    // 2. Шапка справа от портрета: эмблема, позиция, клуб, имя, звёздочка шорт-листа.
    const int infoLeft = photoRect.right() + 12;
    const int infoW = card.right() - pad - infoLeft;

    m_starRect = QRect(card.right() - pad - 28, card.top() + pad, 28, 26);
    p.setBrush(m_starHovered ? QColor("#342859") : QColor("#151322"));
    p.setPen(QPen(m_player.isFavorite ? QColor("#fbbf24") : QColor("#3b3559"), 1));
    p.drawRoundedRect(m_starRect, 5, 5);

    QFont starBtnFont("Segoe UI Symbol");
    starBtnFont.setPixelSize(14);
    starBtnFont.setBold(true);
    p.setFont(starBtnFont);
    p.setPen(m_player.isFavorite ? QColor("#fbbf24") : QColor("#94a3b8"));
    p.drawText(m_starRect, Qt::AlignCenter, m_player.isFavorite ? "★" : "☆");

    int cursorX = infoLeft;
    if (!m_clubBadge.isNull()) {
        const QPixmap badgeScaled = m_clubBadge.scaled(20, 20, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        p.drawPixmap(cursorX, card.top() + pad + 2, badgeScaled);
        cursorX += 24;
    }

    const QRect posPill(cursorX, card.top() + pad + 3, 34, 18);
    p.setBrush(FmStyle::positionColor(m_player.position));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(posPill, 3, 3);
    p.setFont(FmStyle::font(10, true));
    p.setPen(QColor("#090d16"));
    p.drawText(posPill, Qt::AlignCenter, m_player.position);

    const QFont clubFont = FmStyle::font(11, true);
    const QRect clubRect(posPill.right() + 6, card.top() + pad + 2,
                         std::max(10, m_starRect.left() - posPill.right() - 10), 20);
    p.setFont(clubFont);
    p.setPen(QColor("#94a3b8"));
    p.drawText(clubRect, Qt::AlignVCenter | Qt::AlignLeft,
               QFontMetrics(clubFont).elidedText(m_clubName, Qt::ElideRight, clubRect.width()));

    const QFont nameFont = FmStyle::font(15, true);
    const QRect nameRect(infoLeft, card.top() + pad + 27, infoW, QFontMetrics(nameFont).lineSpacing() * 2 + 2);
    p.setFont(nameFont);
    p.setPen(QColor("#f8fafc"));
    p.drawText(nameRect, Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop, m_player.displayFullName());

    // Звёзды FM и номер игрока.
    const int starRowY = photoRect.bottom() - 14;
    drawFmStarRating(p, infoLeft, starRowY, FmStyle::starsFromRating(m_player.rating));

    p.setFont(FmStyle::font(11));
    p.setPen(QColor("#64748b"));
    p.drawText(QRect(infoLeft + 74, starRowY - 1, std::max(10, infoW - 74), 16),
               Qt::AlignRight | Qt::AlignVCenter, QString("#%1").arg(m_player.id));

    // 3. Плашки «рейтинг» и «стоимость».
    const int pillsY = photoRect.bottom() + 10;
    const int pillW = (card.width() - pad * 2 - 8) / 2;
    const QRect ratingPill(card.left() + pad, pillsY, pillW, 48);
    const QRect valuePill(ratingPill.right() + 8, pillsY, card.width() - pad * 2 - pillW - 8, 48);

    const QFont pillLblFont = FmStyle::font(10, true);
    const QFont pillValFont = FmStyle::font(18, true);

    const QColor ratingCol = FmStyle::ratingColor(m_player.rating);
    p.setBrush(QColor("#151322"));
    p.setPen(QPen(ratingCol, 1.5));
    p.drawRoundedRect(ratingPill, 6, 6);
    p.setFont(pillLblFont);
    p.setPen(QColor("#94a3b8"));
    p.drawText(ratingPill.adjusted(6, 5, -6, 0), Qt::AlignTop | Qt::AlignHCenter, "РЕЙТИНГ");
    p.setFont(pillValFont);
    p.setPen(ratingCol);
    p.drawText(ratingPill.adjusted(4, 18, -4, -3), Qt::AlignCenter, QString::number(m_player.rating, 'f', 2));

    p.setBrush(QColor("#1e1912"));
    p.setPen(QPen(QColor("#f59e0b"), 1.5));
    p.drawRoundedRect(valuePill, 6, 6);
    p.setFont(pillLblFont);
    p.setPen(QColor("#fcd34d"));
    p.drawText(valuePill.adjusted(6, 5, -6, 0), Qt::AlignTop | Qt::AlignHCenter, "СТОИМОСТЬ");
    p.setFont(pillValFont);
    p.setPen(QColor("#fbbf24"));
    p.drawText(valuePill.adjusted(4, 18, -4, -3), Qt::AlignCenter, m_player.formattedMarketValue());

    // 4. Сетка 2x3 со статистикой сезона.
    const QFont statLblFont = FmStyle::font(10, true);
    const QFont statValFont = FmStyle::font(13, true);
    const int statLblH = QFontMetrics(statLblFont).height();
    const int statValH = QFontMetrics(statValFont).height();
    const int cellRowH = statLblH + statValH + 10;
    const QRect statsBox(card.left() + pad, ratingPill.bottom() + 10, card.width() - pad * 2, cellRowH * 2);

    p.setBrush(QColor("#161425"));
    p.setPen(QPen(QColor("#2c2745"), 1));
    p.drawRoundedRect(statsBox, 6, 6);

    const double colW = statsBox.width() / 3.0;
    p.setPen(QPen(QColor("#26213c"), 1));
    p.drawLine(QPointF(statsBox.left() + colW, statsBox.top() + 4),
               QPointF(statsBox.left() + colW, statsBox.bottom() - 4));
    p.drawLine(QPointF(statsBox.left() + colW * 2.0, statsBox.top() + 4),
               QPointF(statsBox.left() + colW * 2.0, statsBox.bottom() - 4));
    p.drawLine(QPointF(statsBox.left() + 6, statsBox.top() + cellRowH),
               QPointF(statsBox.right() - 6, statsBox.top() + cellRowH));

    struct StatTile {
        QString label;
        QString value;
    };
    const std::vector<StatTile> tiles = {
        {"ГОЛЫ", QString::number(m_player.goals)},
        {"АССИСТЫ", QString::number(m_player.assists)},
        {"xG", QString::number(m_player.xG, 'f', 2)},
        {"xA", QString::number(m_player.xA, 'f', 2)},
        {"МИНУТЫ", QString::number(m_player.minutes)},
        {"ЖК / КК", QString("%1 / %2").arg(m_player.yellowCards).arg(m_player.redCards)}
    };

    for (int idx = 0; idx < static_cast<int>(tiles.size()); ++idx) {
        const QRect cell(statsBox.left() + static_cast<int>((idx % 3) * colW),
                         statsBox.top() + (idx / 3) * cellRowH,
                         static_cast<int>(colW),
                         cellRowH);
        p.setFont(statLblFont);
        p.setPen(QColor("#94a3b8"));
        p.drawText(QRect(cell.left() + 2, cell.top() + 4, cell.width() - 4, statLblH),
                   Qt::AlignCenter, tiles[idx].label);

        p.setFont(statValFont);
        p.setPen(QColor("#f1f5f9"));
        p.drawText(QRect(cell.left() + 2, cell.top() + 6 + statLblH, cell.width() - 4, statValH),
                   Qt::AlignCenter, tiles[idx].value);
    }

    // 5. Заметка скаута внизу (высота по шрифту, чтобы две строки не обрезались).
    const QFont noteFont = FmStyle::font(11);
    const int noteH = QFontMetrics(noteFont).lineSpacing() * 2 + 12;
    const QRect noteBox(card.left() + pad, card.bottom() - pad - noteH, card.width() - pad * 2, noteH);

    // 6. Шкалы атрибутов между статистикой и заметкой.
    const int attrY = statsBox.bottom() + 10;
    const int attrH = std::max(90, noteBox.top() - 8 - attrY);
    const QRect attrCard(card.left() + pad, attrY, card.width() - pad * 2, attrH);

    p.setBrush(QColor("#161425"));
    p.setPen(QPen(QColor("#2c2745"), 1));
    p.drawRoundedRect(attrCard, 6, 6);

    const QFont secFont = FmStyle::font(11, true);
    p.setFont(secFont);
    p.setPen(QColor("#a78bfa"));
    p.drawText(attrCard.adjusted(10, 6, -10, 0), Qt::AlignTop | Qt::AlignLeft, "ПРОФИЛЬ АТРИБУТОВ");
    p.setPen(QColor("#64748b"));
    p.drawText(attrCard.adjusted(10, 6, -10, 0), Qt::AlignTop | Qt::AlignRight, "0–100");

    const auto rows = FmStyle::attributeRows(m_player);
    const int barsTop = attrCard.top() + QFontMetrics(secFont).height() + 10;
    const int availBarsH = std::max(60, attrCard.bottom() - 8 - barsTop);
    const int rowStep = availBarsH / static_cast<int>(rows.size());

    const QFont barFont = FmStyle::font(11, true);
    const int barLblH = QFontMetrics(barFont).height();

    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        const int y = barsTop + i * rowStep;
        const int x = attrCard.left() + 10;
        const int w = attrCard.width() - 20;
        const int value = rows[i].value;

        p.setFont(barFont);
        p.setPen(QColor("#cbd5e1"));
        p.drawText(QRect(x, y, w - 50, barLblH), Qt::AlignLeft | Qt::AlignVCenter, rows[i].label);
        p.setPen(QColor("#a78bfa"));
        p.drawText(QRect(x, y, w, barLblH), Qt::AlignRight | Qt::AlignVCenter, QString::number(value));

        const int by = y + barLblH + 3;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#242038"));
        p.drawRoundedRect(QRect(x, by, w, 6), 3, 3);
        p.setBrush(FmStyle::attributeBarColor(value));
        p.drawRoundedRect(QRect(x, by, std::max(2, w * std::clamp(value, 0, 100) / 100), 6), 3, 3);
    }

    // Заметка скаута.
    p.setBrush(QColor("#161425"));
    p.setPen(QPen(QColor("#2c2745"), 1));
    p.drawRoundedRect(noteBox, 6, 6);
    p.setFont(noteFont);
    const QString note = m_player.scoutNote.trimmed();
    p.setPen(note.isEmpty() ? QColor("#64748b") : QColor("#fde68a"));
    p.drawText(noteBox.adjusted(8, 4, -8, -4), Qt::TextWordWrap | Qt::AlignVCenter,
               note.isEmpty() ? QString("Заметки скаута нет — её можно добавить в полном профиле")
                              : QString("Заметка скаута: %1").arg(note));
}
