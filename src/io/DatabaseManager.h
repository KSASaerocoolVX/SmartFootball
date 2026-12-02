#pragma once

#include "model/LeagueRepository.h"

#include <QString>

/**
 * @brief Чтение и запись базы данных лиги в формате XML.
 */
class DatabaseManager {
public:
    static QString resolveDefaultDatabasePath();
    static bool loadFromFile(const QString& filePath, LeagueRepository& outRepo, QString* errorMsg = nullptr);
    static bool saveToFile(const QString& filePath, const LeagueRepository& repo, QString* errorMsg = nullptr);
};
