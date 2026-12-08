#pragma once

#include "model/Player.h"

#include <QWidget>

/**
 * @brief Аналитика игрока в стиле Football Manager: пятиугольный радар атрибутов,
 * мини-поле с тактической ролью и полосы шкал.
 *
 * Если передать второго игрока, радар и полосы показывают сравнение «A против B».
 */
class FmAnalyticsWidget : public QWidget {
    Q_OBJECT

public:
    explicit FmAnalyticsWidget(QWidget* parent = nullptr);

    // primary == nullptr — игрок не выбран; compare — второй игрок для сравнения.
    void setPlayers(const Player* primary, const Player* compare = nullptr);
    void setShowPitch(bool show);

    QSize minimumSizeHint() const override;
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    bool m_hasPlayer = false;
    Player m_player;

    bool m_hasCompare = false;
    Player m_comparePlayer;

    bool m_showPitch = true;
};
