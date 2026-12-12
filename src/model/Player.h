#pragma once

#include <QString>

// Модель игрока со статистикой и оценкой
struct Player {
    unsigned int id = 0;
    unsigned int photoCode = 0;
    QString name;
    unsigned int teamId = 0;
    QString position;  // GK, DEF, MID, FWD
    double rating = 0.0;
    double marketValueM = 0.0;  // Цена >= 0
    unsigned short goals = 0;
    unsigned short assists = 0;
    bool isFavorite = false;
    double xG = 0.0;
    double xA = 0.0;

    // Расширенные поля 3-й недели (значения по умолчанию сохраняют совместимость {})
    QString fullName;
    double ictIndex = 0.0;
    double form = 0.0;
    int minutes = 0;
    int cleanSheets = 0;
    int yellowCards = 0;
    int redCards = 0;
    QString scoutNote;

    static bool isValidId(long long rawId);
    static bool isValidPosition(const QString& pos);
    static bool isValidRating(double value);
    static bool isValidMarketValue(double valueM);
    static bool isValidExpectedStat(double value);
    static bool isValidNonNegative(double value);

    bool isValid() const;
    bool setIdChecked(long long rawId);
    bool setRatingChecked(double newRating);
    bool setMarketValueChecked(double valueM);
    bool setGoalsChecked(long long rawGoals);
    bool setAssistsChecked(long long rawAssists);
    bool setXGChecked(double value);
    bool setXAChecked(double value);
    bool setXgChecked(double value);
    bool setXaChecked(double value);
    bool setMinutesChecked(int value);
    void setScoutNoteChecked(const QString& note);
    void resetGoalkeeperGoals();

    QString displayFullName() const;
    QString formattedMarketValue() const;
    unsigned int goalContributions() const;
    int overallIndexStub() const;

    // 5 шкал (0..100) для профиля и радара
    int attackScore() const;
    int creativityScore() const;
    int influenceScore() const;
    int formScore() const;
    int availabilityScore() const;
};
