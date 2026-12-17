#include "io/DatabaseManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QXmlStreamReader>
#include <limits>

namespace {

bool setErr(QString* errorMsg, const QString& text) {
    if (errorMsg) {
        *errorMsg = text;
    }
    return false;
}

bool requireAttr(const QXmlStreamAttributes& attrs, const char* name, QString* errorMsg) {
    return attrs.hasAttribute(name) ||
           setErr(errorMsg, QString("Отсутствует обязательный атрибут '%1'.").arg(name));
}

bool readInt(const QXmlStreamAttributes& attrs, const char* name, long long& out, QString* errorMsg) {
    if (!requireAttr(attrs, name, errorMsg)) {
        return false;
    }
    bool ok = false;
    out = attrs.value(name).toLongLong(&ok);
    return ok || setErr(errorMsg, QString("Некорректное целое значение '%1': '%2'.")
                                      .arg(name, attrs.value(name).toString()));
}

bool readOptInt(const QXmlStreamAttributes& attrs, const char* name, int& out, QString* errorMsg) {
    if (!attrs.hasAttribute(name)) {
        return true;
    }
    bool ok = false;
    out = attrs.value(name).toInt(&ok);
    return (ok && out >= 0) || setErr(errorMsg, QString("Некорректное целое значение '%1': '%2'.")
                                                   .arg(name, attrs.value(name).toString()));
}

bool readUInt(const QXmlStreamAttributes& attrs, const char* name, unsigned int& out, QString* errorMsg) {
    long long raw = 0;
    if (!readInt(attrs, name, raw, errorMsg)) {
        return false;
    }
    if (raw < 0 || raw >= static_cast<long long>(std::numeric_limits<unsigned int>::max())) {
        return setErr(errorMsg, QString("Значение '%1' вне диапазона: %2.").arg(name).arg(raw));
    }
    out = static_cast<unsigned int>(raw);
    return true;
}

bool readDbl(const QXmlStreamAttributes& attrs, const char* name, double& out, QString* errorMsg) {
    if (!requireAttr(attrs, name, errorMsg)) {
        return false;
    }
    bool ok = false;
    out = attrs.value(name).toDouble(&ok);
    return ok || setErr(errorMsg, QString("Некорректное дробное значение '%1': '%2'.")
                                      .arg(name, attrs.value(name).toString()));
}

bool readOptDbl(const QXmlStreamAttributes& attrs, const char* name, double& out, bool nonNeg, QString* errorMsg) {
    if (!attrs.hasAttribute(name)) {
        out = 0.0;
        return true;
    }
    if (!readDbl(attrs, name, out, errorMsg)) {
        return false;
    }
    return (qIsFinite(out) && (!nonNeg || out >= 0.0)) ||
           setErr(errorMsg, QString("Некорректное число '%1': %2.").arg(name).arg(out));
}

bool readBool(const QXmlStreamAttributes& attrs, const char* name, bool& out, QString* errorMsg) {
    if (!requireAttr(attrs, name, errorMsg)) {
        return false;
    }
    const QString raw = attrs.value(name).toString().trimmed().toLower();
    if (raw == "true" || raw == "1") {
        out = true;
        return true;
    }
    if (raw == "false" || raw == "0") {
        out = false;
        return true;
    }
    return setErr(errorMsg, QString("Некорректный флаг '%1': '%2'.").arg(name, raw));
}

}  // namespace

QString DatabaseManager::resolveDefaultDatabasePath() {
    for (const QString& root : {QCoreApplication::applicationDirPath(), QDir::currentPath()}) {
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
        return setErr(errorMsg, QString("Не удалось открыть файл для записи: %1").arg(file.errorString()));
    }

    QXmlStreamWriter w(&file);
    w.setAutoFormatting(true);
    w.setAutoFormattingIndent(2);
    w.writeStartDocument();
    w.writeStartElement("SmartFootballDb");
    w.writeAttribute("version", "1");
    w.writeAttribute("league", repo.leagueName());

    w.writeStartElement("Teams");
    for (const Team& t : repo.teams()) {
        w.writeEmptyElement("Team");
        w.writeAttribute("id", QString::number(t.id));
        w.writeAttribute("badgeCode", QString::number(t.badgeCode));
        w.writeAttribute("name", t.name);
        w.writeAttribute("shortName", t.shortName);
        w.writeAttribute("leaguePos", QString::number(t.leaguePosition));
    }
    w.writeEndElement();

    constexpr int kPrec = std::numeric_limits<double>::max_digits10;
    w.writeStartElement("Players");
    for (const Player& p : repo.players()) {
        w.writeEmptyElement("Player");
        w.writeAttribute("id", QString::number(p.id));
        w.writeAttribute("photoCode", QString::number(p.photoCode));
        w.writeAttribute("name", p.name);
        w.writeAttribute("fullName", p.fullName);
        w.writeAttribute("teamId", QString::number(p.teamId));
        w.writeAttribute("position", p.position);
        w.writeAttribute("rating", QString::number(p.rating, 'g', kPrec));
        w.writeAttribute("marketValueM", QString::number(p.marketValueM, 'g', kPrec));
        w.writeAttribute("goals", QString::number(p.goals));
        w.writeAttribute("assists", QString::number(p.assists));
        w.writeAttribute("xG", QString::number(p.xG, 'g', kPrec));
        w.writeAttribute("xA", QString::number(p.xA, 'g', kPrec));
        w.writeAttribute("ictIndex", QString::number(p.ictIndex, 'g', kPrec));
        w.writeAttribute("form", QString::number(p.form, 'g', kPrec));
        w.writeAttribute("minutes", QString::number(p.minutes));
        w.writeAttribute("cleanSheets", QString::number(p.cleanSheets));
        w.writeAttribute("yellowCards", QString::number(p.yellowCards));
        w.writeAttribute("redCards", QString::number(p.redCards));
        w.writeAttribute("favorite", p.isFavorite ? "true" : "false");
        w.writeAttribute("note", p.scoutNote);
    }
    w.writeEndElement();
    w.writeEndElement();
    w.writeEndDocument();

    if (w.hasError() || !file.commit()) {
        return setErr(errorMsg, QString("Ошибка записи файла: %1").arg(file.errorString()));
    }
    return true;
}

bool DatabaseManager::loadFromFile(const QString& filePath, LeagueRepository& outRepo, QString* errorMsg) {
    QFile file(filePath);
    if (!file.exists()) {
        return setErr(errorMsg, QString("Файл базы данных не найден: %1").arg(filePath));
    }
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return setErr(errorMsg, QString("Не удалось открыть файл: %1").arg(file.errorString()));
    }

    QXmlStreamReader reader(&file);
    QString leagueName = "Premier League";
    std::vector<Team> teams;
    std::vector<Player> players;
    bool foundRoot = false;

    while (!reader.atEnd()) {
        if (reader.readNext() != QXmlStreamReader::StartElement) {
            continue;
        }
        const auto tag = reader.name();
        const QXmlStreamAttributes attrs = reader.attributes();

        if (!foundRoot) {
            if (tag != QLatin1String("SmartFootballDb")) {
                return setErr(errorMsg, QString("Ожидался корневой тег <SmartFootballDb>, получен <%1>.").arg(tag.toString()));
            }
            foundRoot = true;
            if (!attrs.value("league").toString().trimmed().isEmpty()) {
                leagueName = attrs.value("league").toString().trimmed();
            }
            continue;
        }

        if (tag == QLatin1String("Team")) {
            Team t;
            long long rawId = 0;
            if (!readInt(attrs, "id", rawId, errorMsg) ||
                !readUInt(attrs, "badgeCode", t.badgeCode, errorMsg) ||
                !readUInt(attrs, "leaguePos", t.leaguePosition, errorMsg)) {
                return false;
            }
            t.name = attrs.value("name").toString();
            t.shortName = attrs.value("shortName").toString();
            t.normalize();
            if (!t.setIdChecked(rawId) || !t.isValid()) {
                return setErr(errorMsg, QString("Некорректные поля клуба id=%1.").arg(rawId));
            }
            teams.push_back(t);
        } else if (tag == QLatin1String("Player")) {
            Player p;
            long long rawId = 0, rawGoals = 0, rawAssists = 0;
            double rawRating = 0.0, rawValue = 0.0, rawXG = 0.0, rawXA = 0.0;
            if (!readInt(attrs, "id", rawId, errorMsg) ||
                !readUInt(attrs, "photoCode", p.photoCode, errorMsg) ||
                !readUInt(attrs, "teamId", p.teamId, errorMsg) ||
                !readDbl(attrs, "rating", rawRating, errorMsg) ||
                !readDbl(attrs, "marketValueM", rawValue, errorMsg) ||
                !readInt(attrs, "goals", rawGoals, errorMsg) ||
                !readInt(attrs, "assists", rawAssists, errorMsg) ||
                !readOptDbl(attrs, "xG", rawXG, true, errorMsg) ||
                !readOptDbl(attrs, "xA", rawXA, true, errorMsg) ||
                !readOptDbl(attrs, "ictIndex", p.ictIndex, false, errorMsg) ||
                !readOptDbl(attrs, "form", p.form, false, errorMsg) ||
                !readOptInt(attrs, "minutes", p.minutes, errorMsg) ||
                !readOptInt(attrs, "cleanSheets", p.cleanSheets, errorMsg) ||
                !readOptInt(attrs, "yellowCards", p.yellowCards, errorMsg) ||
                !readOptInt(attrs, "redCards", p.redCards, errorMsg) ||
                !readBool(attrs, "favorite", p.isFavorite, errorMsg)) {
                return false;
            }
            // Позицию задаём до сеттера голов (для проверки GK)
            p.name = attrs.value("name").toString().trimmed();
            p.position = attrs.value("position").toString().trimmed().toUpper();
            p.fullName = attrs.value("fullName").toString().trimmed();
            p.setScoutNoteChecked(attrs.value("note").toString());

            if (!p.setIdChecked(rawId) || !p.setRatingChecked(rawRating) ||
                !p.setMarketValueChecked(rawValue) || !p.setGoalsChecked(rawGoals) ||
                !p.setAssistsChecked(rawAssists) || !p.setXGChecked(rawXG) ||
                !p.setXAChecked(rawXA) || !p.isValid()) {
                return setErr(errorMsg, QString("Некорректные данные игрока '%1' (id=%2).").arg(p.name).arg(rawId));
            }
            players.push_back(p);
        }
    }

    if (reader.hasError()) {
        return setErr(errorMsg, QString("Ошибка разбора XML (строка %1): %2")
                                    .arg(reader.lineNumber()).arg(reader.errorString()));
    }
    if (!foundRoot || teams.empty() || players.empty()) {
        return setErr(errorMsg, QStringLiteral("База должна содержать минимум 1 клуб и 1 игрока."));
    }
    if (!outRepo.setData(std::move(teams), std::move(players), errorMsg)) {
        return false;
    }
    outRepo.setLeagueName(leagueName);
    return true;
}
