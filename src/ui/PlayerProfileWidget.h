#pragma once

#include "model/Player.h"

#include <QPixmap>
#include <QRect>
#include <QWidget>

/**
 * @brief Карточка быстрого осмотра игрока в стиле Football Manager.
 *
 * Рисуется через QPainter: портрет, позиция, клуб, звёзды, рейтинг и стоимость,
 * статистика сезона, шкалы атрибутов и заметка скаута.
 * Звёздочка в правом верхнем углу добавляет игрока в шорт-лист.
 */
class PlayerProfileWidget : public QWidget {
    Q_OBJECT

public:
    explicit PlayerProfileWidget(QWidget* parent = nullptr);

    // player == nullptr — игрок не выбран.
    void setPlayer(const Player* player, const QString& clubName);
    void setPortrait(const QPixmap& portrait);
    void setClubBadge(const QPixmap& badge);

    QSize minimumSizeHint() const override;
    QSize sizeHint() const override;

signals:
    void favoriteToggled(unsigned int playerId);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    bool m_hasPlayer = false;
    Player m_player;
    QString m_clubName;

    QPixmap m_portrait;
    QPixmap m_clubBadge;

    QRect m_starRect;  // кнопка-звёздочка «в шорт-лист»
    bool m_starHovered = false;
};
