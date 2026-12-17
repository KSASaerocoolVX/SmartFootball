#pragma once

#include "model/Player.h"
#include "model/Team.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <atomic>
#include <memory>
#include <vector>

class QThread;

// Конфигурация источников лиги и шаблонов изображений
struct FeedEndpoints {
    QString leagueKey = QStringLiteral("epl");
    QString leagueName = QStringLiteral("Premier League");
    QString leagueFeedUrl = QStringLiteral("https://fantasy.premierleague.com/api/bootstrap-static/");
    QStringList fallbackFeedUrls;
    QString espnStandingsUrl = QStringLiteral("https://site.api.espn.com/apis/v2/sports/soccer/eng.1/standings");
    QString espnStatsUrl = QStringLiteral("https://site.api.espn.com/apis/site/v2/sports/soccer/eng.1/statistics");
    QString espnRosterUrlTemplate;
    QString transfermarktUrl = QStringLiteral("https://transfermarkt-api.fly.dev");
    QString transfermarktComp = QStringLiteral("GB1");
    QString badgeUrlTemplate = QStringLiteral("https://resources.premierleague.com/premierleague/badges/70/t%1.png");
    QString portraitUrlTemplate = QStringLiteral("https://resources.premierleague.com/premierleague25/photos/players/110x140/%1.png");
    QString portraitFallbackTemplate = QStringLiteral("https://resources.premierleague.com/premierleague/photos/players/110x140/p%1.png");
};

// Загрузчик статистики из нескольких API, эмблем и портретов (WinINET)
class LiveFeedFetcher : public QObject {
    Q_OBJECT

public:
    explicit LiveFeedFetcher(QObject* parent = nullptr);
    ~LiveFeedFetcher() override;

    static QString resolveDefaultConfigPath();
    static bool parsePremierLeagueJson(const QByteArray& jsonBytes,
                                       std::vector<Team>& outTeams,
                                       std::vector<Player>& outPlayers,
                                       QString* errorMsg = nullptr);
    static int mergeEspnStandings(const QByteArray& jsonBytes, std::vector<Team>& teams);
    static int mergeEspnRoster(const QByteArray& jsonBytes, unsigned int teamId, std::vector<Player>& players);
    static int mergeEspnLeaders(const QByteArray& jsonBytes, std::vector<Player>& players);
    static int mergeTransfermarktSquad(const QByteArray& jsonBytes,
                                       unsigned int teamId,
                                       std::vector<Player>& players,
                                       QHash<unsigned int, QString>* outPortraitUrls = nullptr);
    static double parseTransfermarktPrice(const QByteArray& jsonBytes, const QString& playerName);

    const FeedEndpoints& endpoints() const { return m_endpoints; }
    void setEndpoints(const FeedEndpoints& endpoints);
    bool loadEndpointsFromFile(const QString& filePath, QString* errorMsg = nullptr);
    QStringList availableLeagues() const;
    bool selectLeague(const QString& leagueKey, QString* errorMsg = nullptr);

    bool isSyncing() const { return m_isSyncing; }
    void fetchLiveLeagueData(const QString& customUrl = QString());
    void fetchTransfermarktPrice(unsigned int playerId, const QString& playerName);
    void requestTeamBadge(unsigned int badgeCode);
    void requestPortrait(unsigned int photoCode);

signals:
    void leagueDataReady(const QString& leagueName,
                         const std::vector<Team>& teams,
                         const std::vector<Player>& players);
    void transfermarktPriceReady(unsigned int playerId, double marketValueM);
    void fetchError(const QString& error);
    void badgeReady(unsigned int badgeCode, const QString& filePath);
    void portraitReady(unsigned int photoCode, const QString& filePath);

private:
    QString cacheDir() const;
    void downloadImage(bool isBadge, unsigned int code, const QString& url,
                       const QString& fallbackUrl, const QString& destPath);
    void trackWorker(QThread* worker);

    FeedEndpoints m_endpoints;
    QHash<QString, FeedEndpoints> m_leagues;
    std::shared_ptr<std::atomic<bool>> m_cancelFlag = std::make_shared<std::atomic<bool>>(false);
    bool m_isSyncing = false;
    QSet<QString> m_inFlightKeys;
    QSet<QString> m_failedKeys;
    QSet<QThread*> m_activeThreads;
    QHash<unsigned int, QString> m_portraitUrls;
    QHash<unsigned int, QString> m_badgeUrls;
};

Q_DECLARE_METATYPE(std::vector<Team>)
Q_DECLARE_METATYPE(std::vector<Player>)
