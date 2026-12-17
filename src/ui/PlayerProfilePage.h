#pragma once

#include "model/Player.h"

#include <QPixmap>
#include <QWidget>
#include <array>

class FmAnalyticsWidget;
class QDoubleSpinBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;

/**
 * @brief Страница «Player Profile»: полный профиль выбранного игрока.
 *
 * Шапка (портрет, позиция, клуб, звёзды, рейтинг и стоимость), радар атрибутов
 * с мини-полем, 9 плиток статистики сезона и редактор скаутской оценки.
 * Страница только показывает данные; изменения уходят в MainWindow сигналами.
 */
class PlayerProfilePage : public QWidget {
    Q_OBJECT

public:
    explicit PlayerProfilePage(QWidget* parent = nullptr);

    // player == nullptr — игрок не выбран.
    void setPlayer(const Player* player, const QString& clubName);
    void setPortrait(const QPixmap& portrait);

signals:
    void favoriteToggled(unsigned int playerId);
    void compareRequested(unsigned int playerId);
    void valuationSaved(unsigned int playerId, double rating, double marketValueM, const QString& note);

private:
    unsigned int m_playerId = 0;
    QString m_currentPosition;

    QLabel* m_portraitLabel = nullptr;
    QLabel* m_positionLabel = nullptr;
    QLabel* m_clubLabel = nullptr;
    QLabel* m_nameLabel = nullptr;
    QLabel* m_starsLabel = nullptr;
    QLabel* m_ratingLabel = nullptr;
    QLabel* m_valueLabel = nullptr;
    QPushButton* m_favoriteButton = nullptr;
    QPushButton* m_compareButton = nullptr;

    FmAnalyticsWidget* m_analytics = nullptr;
    std::array<QLabel*, 9> m_statValues{};

    QDoubleSpinBox* m_ratingSpin = nullptr;
    QDoubleSpinBox* m_valueSpin = nullptr;
    QPlainTextEdit* m_noteEdit = nullptr;
    QPushButton* m_saveButton = nullptr;
};
