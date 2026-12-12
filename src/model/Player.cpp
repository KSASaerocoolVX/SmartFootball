#include "model/Player.h"

#include "model/Team.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

int clampPercent(double raw) {
    return std::clamp(static_cast<int>(std::round(raw)), 0, 100);
}

}  // namespace

bool Player::isValidId(long long rawId) {
    return Team::isValidId(rawId);
}

bool Player::isValidPosition(const QString& pos) {
    const QString upper = pos.trimmed().toUpper();
    return upper == "GK" || upper == "DEF" || upper == "MID" || upper == "FWD";
}

bool Player::isValidRating(double value) {
    return std::isfinite(value) && value >= 0.0 && value <= 10.0;
}

bool Player::isValidMarketValue(double valueM) {
    return isValidNonNegative(valueM);
}

bool Player::isValidNonNegative(double value) {
    return std::isfinite(value) && value >= 0.0;
}

bool Player::isValidExpectedStat(double value) {
    return isValidNonNegative(value);
}

bool Player::isValid() const {
    const bool gkGoalsOk = (position.trimmed().toUpper() != "GK") || (goals == 0);
    return isValidId(id) &&
           photoCode < std::numeric_limits<unsigned int>::max() &&
           isValidId(teamId) &&
           !name.trimmed().isEmpty() &&
           isValidPosition(position) &&
           isValidRating(rating) &&
           isValidMarketValue(marketValueM) &&
           isValidExpectedStat(xG) &&
           isValidExpectedStat(xA) &&
           goals < std::numeric_limits<unsigned short>::max() &&
           assists < std::numeric_limits<unsigned short>::max() &&
           std::isfinite(ictIndex) &&
           std::isfinite(form) &&
           minutes >= 0 &&
           cleanSheets >= 0 &&
           yellowCards >= 0 &&
           redCards >= 0 &&
           gkGoalsOk;
}

bool Player::setIdChecked(long long rawId) {
    if (!isValidId(rawId)) {
        return false;
    }
    id = static_cast<unsigned int>(rawId);
    return true;
}

bool Player::setRatingChecked(double newRating) {
    if (!isValidRating(newRating)) {
        return false;
    }
    rating = newRating;
    return true;
}

bool Player::setMarketValueChecked(double valueM) {
    if (!isValidMarketValue(valueM)) {
        return false;
    }
    marketValueM = valueM;
    return true;
}

bool Player::setGoalsChecked(long long rawGoals) {
    if (rawGoals < 0 || rawGoals >= static_cast<long long>(std::numeric_limits<unsigned short>::max())) {
        return false;
    }
    if (position.trimmed().toUpper() == "GK" && rawGoals > 0) {
        return false;  // Честный отказ: у GK голы не принимаются без сброса
    }
    goals = static_cast<unsigned short>(rawGoals);
    return true;
}

bool Player::setAssistsChecked(long long rawAssists) {
    if (rawAssists < 0 || rawAssists >= static_cast<long long>(std::numeric_limits<unsigned short>::max())) {
        return false;
    }
    assists = static_cast<unsigned short>(rawAssists);
    return true;
}

bool Player::setXGChecked(double value) {
    if (!isValidExpectedStat(value)) {
        return false;
    }
    xG = value;
    return true;
}

bool Player::setXAChecked(double value) {
    if (!isValidExpectedStat(value)) {
        return false;
    }
    xA = value;
    return true;
}

bool Player::setXgChecked(double value) {
    return setXGChecked(value);
}

bool Player::setXaChecked(double value) {
    return setXAChecked(value);
}

bool Player::setMinutesChecked(int value) {
    if (value < 0) {
        return false;
    }
    minutes = value;
    return true;
}

void Player::setScoutNoteChecked(const QString& note) {
    scoutNote = note.trimmed().left(300);
}

void Player::resetGoalkeeperGoals() {
    if (position.trimmed().toUpper() == "GK") {
        goals = 0;
    }
}

QString Player::displayFullName() const {
    const QString trimmed = fullName.trimmed();
    return trimmed.isEmpty() ? name.trimmed() : trimmed;
}

QString Player::formattedMarketValue() const {
    return QString("€%1M").arg(marketValueM, 0, 'f', 1);
}

unsigned int Player::goalContributions() const {
    return static_cast<unsigned int>(goals) + static_cast<unsigned int>(assists);
}

int Player::attackScore() const {
    const QString pos = position.trimmed().toUpper();
    if (pos == "GK") {
        return clampPercent(28.0 + std::max(0.0, rating - 6.0) * 14.0);
    }
    const double raw = 32.0 + goals * 7.5 + xG * 8.5 + (pos == "FWD" ? 8.0 : 0.0);
    return clampPercent(raw);
}

int Player::creativityScore() const {
    const double raw = 28.0 + assists * 9.0 + xA * 12.0 + ictIndex * 0.25;
    return clampPercent(raw);
}

int Player::influenceScore() const {
    const QString pos = position.trimmed().toUpper();
    const double csBonus = (pos == "GK" || pos == "DEF") ? cleanSheets * 4.5 : 0.0;
    const double raw = 34.0 + ictIndex * 0.55 + std::max(0.0, rating - 6.0) * 15.0 + csBonus;
    return clampPercent(raw);
}

int Player::formScore() const {
    if (form <= 0.0) {
        return clampPercent((std::clamp(rating, 0.0, 10.0) / 10.0) * 100.0);
    }
    const double raw = 30.0 + form * 7.2 + std::max(0.0, rating - 6.5) * 10.0;
    return clampPercent(raw);
}

int Player::availabilityScore() const {
    if (minutes <= 0) {
        return 0;
    }
    return clampPercent((static_cast<double>(minutes) / 900.0) * 100.0);
}

int Player::overallIndexStub() const {
    if (minutes > 0 || xG > 0.0 || ictIndex > 0.0) {
        const double avg = (attackScore() + creativityScore() + influenceScore() +
                            formScore() + availabilityScore()) / 5.0;
        return clampPercent(avg);
    }
    const double clampedRating = std::clamp(rating, 0.0, 10.0);
    return static_cast<int>(std::round((clampedRating / 10.0) * 100.0));
}
