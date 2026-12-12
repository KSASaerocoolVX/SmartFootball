#pragma once

#include "model/Player.h"

#include <variant>
#include <vector>

struct PlayerComparison {
    Player first;
    Player second;

    // Все разницы вычисляются как «первый игрок минус второй».
    double ratingDifference;
    double marketValueDifferenceM;
    int goalsDifference;
    int assistsDifference;
    int goalContributionsDifference;
    double xGDifference;
    double xADifference;
};

using PlayerComparisonResult = std::variant<PlayerComparison, QString>;

PlayerComparisonResult comparePlayersById(const std::vector<Player>& players,
                                          long long firstId,
                                          long long secondId);
