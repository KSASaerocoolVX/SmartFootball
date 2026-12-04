#include "io/DatabaseManager.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

namespace {

const Team team{1, 3, QStringLiteral("Клуб & партнёры"), QStringLiteral("ARS"), 4};
const Player player{4, 154561, QStringLiteral("Иван \"Ваня\" Иванов"), 1, QStringLiteral("MID"),
                    7.123456789012345, 40.123456789012345, 8, 6, true};

const QByteArray validXml = R"xml(<?xml version="1.0"?>
<SmartFootballDb league="Another League">
    <Teams><Team id="1" badgeCode="3" name="Arsenal" shortName="ARS" leaguePos="1"/></Teams>
    <Players><Player id="4" photoCode="154561" name="Salah" teamId="1" position="MID"
                     rating="8.12" marketValueM="55.0" goals="8" assists="6" favorite="true"/></Players>
</SmartFootballDb>)xml";

}  // namespace

class TestDatabaseManager : public QObject {
    Q_OBJECT

private slots:
    void loadsBundledDatabase();
    void savesAndReloadsAllFields();
    void rejectsUnwritablePath();
    void rejectsMissingFile();
    void rejectsInvalidXml_data();
    void rejectsInvalidXml();
};

void TestDatabaseManager::loadsBundledDatabase() {
    const QString path = DatabaseManager::resolveDefaultDatabasePath();
    LeagueRepository repository;
    QString error;
    QVERIFY2(DatabaseManager::loadFromFile(path, repository, &error), qPrintable(error));
    QCOMPARE(repository.leagueName(), QStringLiteral("Premier League"));
    QCOMPARE(repository.teams().size(), std::size_t(8));
    QCOMPARE(repository.players().size(), std::size_t(14));

    const Player* salah = repository.findPlayerById(4);
    QVERIFY(salah);
    QCOMPARE(salah->name, QStringLiteral("Salah"));
    QCOMPARE(salah->goals, 8);
    QVERIFY(repository.findTeamById(salah->teamId));
}

void TestDatabaseManager::savesAndReloadsAllFields() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("league.xml"));
    LeagueRepository original;
    original.setLeagueName(QStringLiteral("Тестовая лига"));
    QString error;
    QVERIFY2(original.setData({team}, {player}, &error), qPrintable(error));
    QVERIFY2(DatabaseManager::saveToFile(path, original, &error), qPrintable(error));
    QVERIFY(QFile::exists(path));

    LeagueRepository restored;
    QVERIFY2(DatabaseManager::loadFromFile(path, restored, &error), qPrintable(error));
    QCOMPARE(restored.leagueName(), original.leagueName());
    QCOMPARE(restored.teams().size(), std::size_t(1));
    QCOMPARE(restored.players().size(), std::size_t(1));
    const auto& club = restored.teams().front();
    QCOMPARE(club.id, team.id);
    QCOMPARE(club.badgeCode, team.badgeCode);
    QCOMPARE(club.name, team.name);
    QCOMPARE(club.shortName, team.shortName);
    QCOMPARE(club.leaguePosition, team.leaguePosition);

    const auto& footballer = restored.players().front();
    QCOMPARE(footballer.id, player.id);
    QCOMPARE(footballer.photoCode, player.photoCode);
    QCOMPARE(footballer.name, player.name);
    QCOMPARE(footballer.teamId, player.teamId);
    QCOMPARE(footballer.position, player.position);
    QVERIFY(footballer.rating == player.rating);
    QVERIFY(footballer.marketValueM == player.marketValueM);
    QCOMPARE(footballer.goals, player.goals);
    QCOMPARE(footballer.assists, player.assists);
    QCOMPARE(footballer.isFavorite, player.isFavorite);
}

void TestDatabaseManager::rejectsUnwritablePath() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    LeagueRepository repository;
    QVERIFY(repository.setData({team}, {player}));
    QString error;
    QVERIFY(!DatabaseManager::saveToFile(directory.filePath(QStringLiteral("absent/league.xml")), repository, &error));
    QVERIFY(!error.isEmpty());
}

void TestDatabaseManager::rejectsMissingFile() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    LeagueRepository repository;
    QString error;
    QVERIFY(!DatabaseManager::loadFromFile(directory.filePath(QStringLiteral("absent.xml")), repository, &error));
    QVERIFY(error.contains(QStringLiteral("не найден")));
}

void TestDatabaseManager::rejectsInvalidXml_data() {
    QTest::addColumn<QByteArray>("xml");
    QTest::addColumn<QString>("expectedPart");

    QTest::newRow("malformed") << QByteArray("<SmartFootballDb><Teams></SmartFootballDb>")
                              << QStringLiteral("Ошибка разбора XML");
    QTest::newRow("wrong-root") << QByteArray("<Unknown/>") << QStringLiteral("корневой тег");
    QTest::newRow("empty-data") << QByteArray("<SmartFootballDb><Teams/><Players/></SmartFootballDb>")
                                << QStringLiteral("минимум 1 клуб");
    QTest::newRow("missing-attribute") << QByteArray(validXml).replace(" goals=\"8\"", "")
                                       << QStringLiteral("обязательный атрибут");
    QTest::newRow("invalid-number") << QByteArray(validXml).replace("goals=\"8\"", "goals=\"many\"")
                                    << QStringLiteral("Некорректное целое значение");
    QTest::newRow("invalid-rating") << QByteArray(validXml).replace("rating=\"8.12\"", "rating=\"15.0\"")
                                    << QStringLiteral("Некорректные данные игрока");
    QTest::newRow("dangling-team") << QByteArray(validXml).replace("teamId=\"1\"", "teamId=\"2\"")
                                    << QStringLiteral("несуществующий teamId");
}

void TestDatabaseManager::rejectsInvalidXml() {
    QFETCH(QByteArray, xml);
    QFETCH(QString, expectedPart);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile file(directory.filePath(QStringLiteral("bad.xml")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(xml), qint64(xml.size()));
    file.close();

    LeagueRepository repository;
    repository.setLeagueName(QStringLiteral("Исходная лига"));
    QVERIFY(repository.setData({team}, {player}));
    QString error;
    QVERIFY(!DatabaseManager::loadFromFile(file.fileName(), repository, &error));
    QVERIFY2(error.contains(expectedPart), qPrintable(error));
    QCOMPARE(repository.leagueName(), QStringLiteral("Исходная лига"));
    QCOMPARE(repository.teams().size(), std::size_t(1));
    QCOMPARE(repository.teams().front().name, team.name);
    QCOMPARE(repository.players().size(), std::size_t(1));
    QCOMPARE(repository.players().front().name, player.name);
}

QTEST_GUILESS_MAIN(TestDatabaseManager)
#include "TestDatabaseManager.moc"
