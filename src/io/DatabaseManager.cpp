#include "io/DatabaseManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <cmath>
#include <limits>

namespace {

bool readLongAttr(const QXmlStreamAttributes& attrs, const char* name, long long& outValue, QString* errorMsg) {
    if (!attrs.hasAttribute(name)) {
        if (errorMsg) {
            *errorMsg = QString("Отсутствует обязательный атрибут '%1'.").arg(name);
        }
        return false;
    }
    bool ok = false;
    const long long parsed = attrs.value(name).toLongLong(&ok);
    if (!ok) {
        if (errorMsg) {
            *errorMsg = QString("Некорректное целое значение '%1': '%2'.")
                            .arg(name, attrs.value(name).toString());
        }
        return false;
    }
    outValue = parsed;
    return true;
}

bool readOptionalIntAttr(const QXmlStreamAttributes& attrs, const char* name, int& outValue, QString* errorMsg) {
    if (!attrs.hasAttribute(name)) {
        return true;
    }
    bool ok = false;
    const int parsed = attrs.value(name).toInt(&ok);
    if (!ok || parsed < 0) {
        if (errorMsg) {
            *errorMsg = QString("Некорректное целое значение '%1': '%2'.")
                            .arg(name, attrs.value(name).toString());
        }
        return false;
    }
    outValue = parsed;
    return true;
}

bool readUIntAttr(const QXmlStreamAttributes& attrs, const char* name, unsigned int& outValue, QString* errorMsg) {
    long long raw = 0;
    if (!readLongAttr(attrs, name, raw, errorMsg)) {
        return false;
    }
    if (raw < 0 || raw >= static_cast<long long>(std::numeric_limits<unsigned int>::max())) {
        if (errorMsg) {
            *errorMsg = QString("Значение '%1' вне диапазона: %2.").arg(name).arg(raw);
        }
        return false;
    }
    outValue = static_cast<unsigned int>(raw);
    return true;
}

bool readDoubleAttr(const QXmlStreamAttributes& attrs, const char* name, double& outValue, QString* errorMsg) {
    if (!attrs.hasAttribute(name)) {
        if (errorMsg) {
            *errorMsg = QString("Отсутствует обязательный атрибут '%1'.").arg(name);
        }
        return false;
    }
    bool ok = false;
    const double parsed = attrs.value(name).toDouble(&ok);
    if (!ok) {
        if (errorMsg) {
            *errorMsg = QString("Некорректное дробное значение '%1': '%2'.")
                            .arg(name, attrs.value(name).toString());
        }
        return false;
    }
    outValue = parsed;
    return true;
}

bool readOptionalDoubleAttr(const QXmlStreamAttributes& attrs,
                            const char* name,
                            double& outValue,
                            bool requireNonNegative,
                            QString* errorMsg) {
    if (!attrs.hasAttribute(name)) {
        outValue = 0.0;
        return true;
    }
    if (!readDoubleAttr(attrs, name, outValue, errorMsg)) {
        return false;
    }
    if (!std::isfinite(outValue) || (requireNonNegative && outValue < 0.0)) {
        if (errorMsg) {
            *errorMsg = QString("Некорректное число '%1': %2.").arg(name).arg(outValue);
        }
        return false;
    }
    return true;
}

bool readBoolAttr(const QXmlStreamAttributes& attrs, const char* name, bool& outValue, QString* errorMsg) {
    if (!attrs.hasAttribute(name)) {
        if (errorMsg) {
            *errorMsg = QString("Отсутствует обязательный атрибут '%1'.").arg(name);
        }
        return false;
    }
    const QString raw = attrs.value(name).toString().trimmed().toLower();
    if (raw == "true" || raw == "1") {
        outValue = true;
        return true;
    }
    if (raw == "false" || raw == "0") {
        outValue = false;
        return true;
    }
    if (errorMsg) {
        *errorMsg = QString("Некорректный флаг '%1': '%2'.").arg(name, raw);
    }
    return false;
}

}  // namespace

QString DatabaseManager::resolveDefaultDatabasePath() {
    const QStringList roots = {
        QCoreApplication::applicationDirPath(),
        QDir::currentPath()
    };
    for (const QString& root : roots) {
        QDir dir(root);
        for (int depth = 0; depth < 4; ++depth) {
            const QString candidate = dir.filePath("data/league.xml");
            if (QFile::exists(candidate)) {
                return QDir::cleanPath(candidate);
            }
            if (!dir.cdUp()) {
                break;
            }
        }
    }
    return QDir(QCoreApplication::applicationDirPath()).filePath("data/league.xml");
}

bool DatabaseManager::saveToFile(const QString& filePath, const LeagueRepository& repo, QString* errorMsg) {
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (errorMsg) {
            *errorMsg = QString("Не удалось открыть файл для записи: %1").arg(file.errorString());
        }
        return false;
    }

    QXmlStreamWriter writer(&file);
    writer.setAutoFormatting(true);
    writer.setAutoFormattingIndent(2);

    writer.writeStartDocument();
    writer.writeStartElement("SmartFootballDb");
    writer.writeAttribute("version", "1");
    writer.writeAttribute("league", repo.leagueName());

    writer.writeStartElement("Teams");
    for (const Team& t : repo.teams()) {
        writer.writeEmptyElement("Team");
        writer.writeAttribute("id", QString::number(t.id));
        writer.writeAttribute("badgeCode", QString::number(t.badgeCode));
        writer.writeAttribute("name", t.name);
        writer.writeAttribute("shortName", t.shortName);
        writer.writeAttribute("leaguePos", QString::number(t.leaguePosition));
    }
    writer.writeEndElement();

    constexpr int kPrec = std::numeric_limits<double>::max_digits10;
    writer.writeStartElement("Players");
    for (const Player& p : repo.players()) {
        writer.writeEmptyElement("Player");
        writer.writeAttribute("id", QString::number(p.id));
        writer.writeAttribute("photoCode", QString::number(p.photoCode));
        writer.writeAttribute("name", p.name);
        writer.writeAttribute("fullName", p.fullName);
        writer.writeAttribute("teamId", QString::number(p.teamId));
        writer.writeAttribute("position", p.position);
        writer.writeAttribute("rating", QString::number(p.rating, 'g', kPrec));
        writer.writeAttribute("marketValueM", QString::number(p.marketValueM, 'g', kPrec));
        writer.writeAttribute("goals", QString::number(p.goals));
        writer.writeAttribute("assists", QString::number(p.assists));
        writer.writeAttribute("xG", QString::number(p.xG, 'g', kPrec));
        writer.writeAttribute("xA", QString::number(p.xA, 'g', kPrec));
        writer.writeAttribute("ictIndex", QString::number(p.ictIndex, 'g', kPrec));
        writer.writeAttribute("form", QString::number(p.form, 'g', kPrec));
        writer.writeAttribute("minutes", QString::number(p.minutes));
        writer.writeAttribute("cleanSheets", QString::number(p.cleanSheets));
        writer.writeAttribute("yellowCards", QString::number(p.yellowCards));
        writer.writeAttribute("redCards", QString::number(p.redCards));
        writer.writeAttribute("favorite", p.isFavorite ? "true" : "false");
        writer.writeAttribute("note", p.scoutNote);
    }
    writer.writeEndElement();

    writer.writeEndElement();
    writer.writeEndDocument();

    if (writer.hasError() || !file.commit()) {
        if (errorMsg) {
            *errorMsg = QString("Ошибка записи файла: %1").arg(file.errorString());
        }
        return false;
    }
    return true;
}

bool DatabaseManager::loadFromFile(const QString& filePath, LeagueRepository& outRepo, QString* errorMsg) {
    QFile file(filePath);
    if (!file.exists()) {
        if (errorMsg) {
            *errorMsg = QString("Файл базы данных не найден: %1").arg(filePath);
        }
        return false;
    }
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorMsg) {
            *errorMsg = QString("Не удалось открыть файл: %1").arg(file.errorString());
        }
        return false;
    }

    QXmlStreamReader reader(&file);
    QString leagueName = "Premier League";
    std::vector<Team> teams;
    std::vector<Player> players;
    bool foundRoot = false;

    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token != QXmlStreamReader::StartElement) {
            continue;
        }

        const auto tag = reader.name();
        const QXmlStreamAttributes attrs = reader.attributes();

        if (!foundRoot) {
            if (tag != QLatin1String("SmartFootballDb")) {
                if (errorMsg) {
                    *errorMsg = QString("Ожидался корневой тег <SmartFootballDb>, получен <%1>.")
                                    .arg(tag.toString());
                }
                return false;
            }
            foundRoot = true;
            if (attrs.hasAttribute("league") && !attrs.value("league").toString().trimmed().isEmpty()) {
                leagueName = attrs.value("league").toString().trimmed();
            }
            continue;
        }

        if (tag == QLatin1String("Team")) {
            Team t;
            long long rawId = 0;
            if (!readLongAttr(attrs, "id", rawId, errorMsg) ||
                !readUIntAttr(attrs, "badgeCode", t.badgeCode, errorMsg) ||
                !readUIntAttr(attrs, "leaguePos", t.leaguePosition, errorMsg)) {
                return false;
            }
            if (!t.setIdChecked(rawId)) {
                if (errorMsg) {
                    *errorMsg = QString("Некорректный id клуба: %1.").arg(rawId);
                }
                return false;
            }
            t.name = attrs.value("name").toString();
            t.shortName = attrs.value("shortName").toString();
            t.normalize();
            if (!t.isValid()) {
                if (errorMsg) {
                    *errorMsg = QString("Некорректные поля клуба id=%1.").arg(t.id);
                }
                return false;
            }
            teams.push_back(t);
        } else if (tag == QLatin1String("Player")) {
            Player p;
            long long rawId = 0;
            long long rawGoals = 0;
            long long rawAssists = 0;
            double rawRating = 0.0;
            double rawValue = 0.0;
            double rawXG = 0.0;
            double rawXA = 0.0;

            if (!readLongAttr(attrs, "id", rawId, errorMsg) ||
                !readUIntAttr(attrs, "photoCode", p.photoCode, errorMsg) ||
                !readUIntAttr(attrs, "teamId", p.teamId, errorMsg) ||
                !readDoubleAttr(attrs, "rating", rawRating, errorMsg) ||
                !readDoubleAttr(attrs, "marketValueM", rawValue, errorMsg) ||
                !readLongAttr(attrs, "goals", rawGoals, errorMsg) ||
                !readLongAttr(attrs, "assists", rawAssists, errorMsg) ||
                !readOptionalDoubleAttr(attrs, "xG", rawXG, true, errorMsg) ||
                !readOptionalDoubleAttr(attrs, "xA", rawXA, true, errorMsg) ||
                !readBoolAttr(attrs, "favorite", p.isFavorite, errorMsg)) {
                return false;
            }

            // Позицию задаём до сеттера голов (для проверки GK)
            p.name = attrs.value("name").toString().trimmed();
            p.position = attrs.value("position").toString().trimmed().toUpper();
            p.fullName = attrs.value("fullName").toString().trimmed();
            p.setScoutNoteChecked(attrs.value("note").toString());

            if (!readOptionalDoubleAttr(attrs, "xG", p.xG, true, errorMsg) ||
                !readOptionalDoubleAttr(attrs, "xA", p.xA, true, errorMsg) ||
                !readOptionalDoubleAttr(attrs, "ictIndex", p.ictIndex, false, errorMsg) ||
                !readOptionalDoubleAttr(attrs, "form", p.form, false, errorMsg) ||
                !readOptionalIntAttr(attrs, "minutes", p.minutes, errorMsg) ||
                !readOptionalIntAttr(attrs, "cleanSheets", p.cleanSheets, errorMsg) ||
                !readOptionalIntAttr(attrs, "yellowCards", p.yellowCards, errorMsg) ||
                !readOptionalIntAttr(attrs, "redCards", p.redCards, errorMsg)) {
                return false;
            }

            if (!p.setIdChecked(rawId) ||
                !p.setRatingChecked(rawRating) ||
                !p.setMarketValueChecked(rawValue) ||
                !p.setGoalsChecked(rawGoals) ||
                !p.setAssistsChecked(rawAssists) ||
                !p.setXGChecked(rawXG) ||
                !p.setXAChecked(rawXA) ||
                !p.isValid()) {
                if (errorMsg) {
                    *errorMsg = QString("Некорректные данные игрока '%1' (id=%2).").arg(p.name).arg(rawId);
                }
                return false;
            }
            players.push_back(p);
        }
    }

    if (reader.hasError()) {
        if (errorMsg) {
            *errorMsg = QString("Ошибка разбора XML (строка %1): %2")
                            .arg(reader.lineNumber())
                            .arg(reader.errorString());
        }
        return false;
    }

    if (!foundRoot || teams.empty() || players.empty()) {
        if (errorMsg) {
            *errorMsg = "База должна содержать минимум 1 клуб и 1 игрока.";
        }
        return false;
    }

    if (!outRepo.setData(std::move(teams), std::move(players), errorMsg)) {
        return false;
    }
    outRepo.setLeagueName(leagueName);
    return true;
}
