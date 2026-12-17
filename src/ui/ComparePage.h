#pragma once

#include "logic/ScoutController.h"
#include "model/Team.h"

#include <QPixmap>
#include <QWidget>
#include <map>
#include <vector>

class FmAnalyticsWidget;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QShowEvent;
class QTableWidget;

/**
 * @brief Страница «Compare»: сравнение двух игроков в стиле FootScout.
 *
 * Сверху выбор игроков A и B, слева карточки «A против B» и радар атрибутов,
 * справа таблица показателей с подсветкой преимущества.
 * Разницы основных показателей считает ScoutController::comparePlayers.
 */
class ComparePage : public QWidget {
    Q_OBJECT

public:
    ComparePage(const std::vector<Team>& teams,
                const std::vector<Player>& players,
                QWidget* parent = nullptr);

    // Обновляет список игроков и клубов; выбранная пара остаётся, если игроки есть в базе.
    void setData(const std::vector<Team>& teams, const std::vector<Player>& players);

    // Делает игрока «Игроком A»; если B совпадает с ним, B выбирается автоматически.
    void comparePlayer(unsigned int playerId);

    // Показывает портрет, если он принадлежит одному из сравниваемых игроков.
    void setPortrait(unsigned int photoCode, const QPixmap& portrait);

signals:
    // Странице нужен портрет игрока (окно передаёт запрос загрузчику).
    void portraitRequested(unsigned int photoCode);

protected:
    void showEvent(QShowEvent* event) override;

private slots:
    void refreshComparison();
    void swapPlayers();

private:
    QHBoxLayout* createPlayerHeader(QLabel*& portrait, QLabel*& name, QLabel*& meta,
                                    const QString& portraitStyle, QWidget* parent);
    void selectPair(unsigned int firstId, unsigned int secondId);
    void showPlayerHeader(const Player& player, QLabel* portrait, QLabel* name, QLabel* meta);
    void clearPlayerHeaders();
    void requestPortraits();
    QString teamName(unsigned int teamId) const;
    void showError(const QString& message);

    ScoutController m_scout;
    std::map<unsigned int, QString> m_teamNames;
    unsigned int m_firstPhotoCode = 0;
    unsigned int m_secondPhotoCode = 0;

    QComboBox* m_firstBox = nullptr;
    QComboBox* m_secondBox = nullptr;
    QPushButton* m_swapButton = nullptr;
    QLabel* m_statusLabel = nullptr;

    QLabel* m_firstPortrait = nullptr;
    QLabel* m_firstName = nullptr;
    QLabel* m_firstMeta = nullptr;
    QLabel* m_secondPortrait = nullptr;
    QLabel* m_secondName = nullptr;
    QLabel* m_secondMeta = nullptr;

    FmAnalyticsWidget* m_analytics = nullptr;
    QTableWidget* m_table = nullptr;
};
