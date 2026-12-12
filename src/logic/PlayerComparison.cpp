#include "logic/PlayerComparison.h"

#include <algorithm>

PlayerComparisonResult comparePlayersById(const std::vector<Player>& players,
                                          long long firstId,
                                          long long secondId) {
    if (!Player::isValidId(firstId) || !Player::isValidId(secondId)) {
        return QStringLiteral("Укажите два допустимых положительных ID игроков.");
    }
    if (firstId == secondId) {
        return QStringLiteral("Выберите двух разных игроков.");
    }

    const auto find = [&players](long long id) {
        return std::find_if(players.cbegin(), players.cend(), [id](const Player& player) {
            return player.id == id;
        });
    };
    const auto first = find(firstId);
    if (first == players.cend()) {
        return QStringLiteral("Игрок с ID %1 не найден.").arg(firstId);
    }
    const auto second = find(secondId);
    if (second == players.cend()) {
        return QStringLiteral("Игрок с ID %1 не найден.").arg(secondId);
    }

    return PlayerComparison{
        *first,
        *second,
        first->rating - second->rating,
        first->marketValueM - second->marketValueM,
        static_cast<int>(first->goals) - static_cast<int>(second->goals),
        static_cast<int>(first->assists) - static_cast<int>(second->assists),
        static_cast<int>(first->goalContributions()) - static_cast<int>(second->goalContributions()),
        first->xG - second->xG,
        first->xA - second->xA
    };
}
