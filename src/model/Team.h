#pragma once

#include <QString>

// Клуб лиги
struct Team {
    unsigned int id = 0;
    unsigned int badgeCode = 0;
    QString name;
    QString shortName;
    unsigned int leaguePosition = 0;

    static bool isValidId(long long rawId);

    bool isValid() const;
    bool setIdChecked(long long rawId);
    void normalize();
    QString displayName() const;
};
