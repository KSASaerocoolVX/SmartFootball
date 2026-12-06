#include "io/LiveFeedFetcher.h"

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wininet.h>
#endif

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QMetaObject>
#include <QPointer>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <string>

namespace {

constexpr int kMaxConcurrentImageDownloads = 4;

double jsonToDouble(const QJsonValue& val) {
    if (val.isDouble()) {
        return val.toDouble();
    }
    if (val.isString()) {
        return val.toString().toDouble();
    }
    return 0.0;
}

const QHash<QString, double>& curatedMarketValues() {
    static const QHash<QString, double> values = {
        {"Haaland", 200.0}, {"Saka", 150.0}, {"Palmer", 130.0}, {"Foden", 140.0},
        {"Rice", 120.0}, {"Rodri", 130.0}, {"Saliba", 80.0}, {"Odegaard", 110.0},
        {"Ødegaard", 110.0}, {"Isak", 100.0}, {"Wirtz", 140.0}, {"Salah", 55.0},
        {"Van Dijk", 28.0}, {"Bruno Fernandes", 55.0}, {"B.Fernandes", 55.0},
        {"Son", 38.0}, {"Watkins", 55.0}, {"Gabriel", 75.0}, {"Raya", 40.0},
        {"Gvardiol", 75.0}, {"Caicedo", 80.0}, {"Maddison", 60.0},
        {"Gordon", 60.0}, {"Mbeumo", 50.0}, {"Eze", 55.0}, {"Alisson", 25.0}
    };
    return values;
}

QString mapElementTypeToPos(int elementType) {
    switch (elementType) {
        case 1:
            return "GK";
        case 2:
            return "DEF";
        case 4:
            return "FWD";
        case 3:
        default:
            return "MID";
    }
}

bool isValidImageHeader(const QByteArray& bytes) {
    if (bytes.size() < 12) {
        return false;
    }
    // PNG, JPEG или WebP сигнатуры
    const bool isPng = bytes.startsWith("\x89PNG\r\n\x1a\n");
    const bool isJpg = static_cast<unsigned char>(bytes[0]) == 0xFF &&
                       static_cast<unsigned char>(bytes[1]) == 0xD8 &&
                       static_cast<unsigned char>(bytes[2]) == 0xFF;
    const bool isWebp = bytes.startsWith("RIFF") && bytes.mid(8, 4) == "WEBP";
    return isPng || isJpg || isWebp;
}

#ifdef Q_OS_WIN
struct ScopedInternetHandle {
    HINTERNET handle = nullptr;
    ~ScopedInternetHandle() {
        if (handle) {
            InternetCloseHandle(handle);
        }
    }
};

bool isTransientWinInetError(DWORD err) {
    return err == ERROR_INTERNET_NAME_NOT_RESOLVED ||
           err == ERROR_INTERNET_TIMEOUT ||
           err == ERROR_INTERNET_CANNOT_CONNECT;
}
#endif

bool downloadUrlBytes(const QString& url,
                      const std::atomic<bool>& cancelFlag,
                      QByteArray& outBytes,
                      int& outHttpStatus,
                      QString* errorMsg) {
    outBytes.clear();
    outHttpStatus = 0;

#ifdef Q_OS_WIN
    const auto attemptOnce = [&](DWORD& lastWinErr) -> bool {
        lastWinErr = 0;
        outHttpStatus = 0;
        outBytes.clear();

        ScopedInternetHandle session{
            InternetOpenW(L"SmartFootball/1.0", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0)
        };
        if (!session.handle) {
            lastWinErr = GetLastError();
            if (errorMsg) {
                *errorMsg = QString("Ошибка WinINET InternetOpenW (%1).").arg(lastWinErr);
            }
            return false;
        }

        DWORD connectTimeoutMs = 10000;
        DWORD sendTimeoutMs = 10000;
        DWORD receiveTimeoutMs = 15000;
        InternetSetOptionW(session.handle, INTERNET_OPTION_CONNECT_TIMEOUT, &connectTimeoutMs, sizeof(connectTimeoutMs));
        InternetSetOptionW(session.handle, INTERNET_OPTION_SEND_TIMEOUT, &sendTimeoutMs, sizeof(sendTimeoutMs));
        InternetSetOptionW(session.handle, INTERNET_OPTION_RECEIVE_TIMEOUT, &receiveTimeoutMs, sizeof(receiveTimeoutMs));

        DWORD flags = INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE;
        if (url.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
            flags |= INTERNET_FLAG_SECURE;
        }

        const std::wstring wUrl = url.toStdWString();
        ScopedInternetHandle request{
            InternetOpenUrlW(session.handle, wUrl.c_str(), nullptr, 0, flags, 0)
        };
        if (!request.handle) {
            lastWinErr = GetLastError();
            if (errorMsg) {
                *errorMsg = QString("Ошибка WinINET запроса %1 (код %2).").arg(url).arg(lastWinErr);
            }
            return false;
        }

        DWORD statusCode = 0;
        DWORD statusSize = sizeof(statusCode);
        if (HttpQueryInfoW(request.handle,
                           HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER,
                           &statusCode,
                           &statusSize,
                           nullptr)) {
            outHttpStatus = static_cast<int>(statusCode);
            if (statusCode != 200) {
                if (errorMsg) {
                    *errorMsg = QString("HTTP статус %1 при загрузке %2.").arg(statusCode).arg(url);
                }
                return false;
            }
        }

        char buffer[16384];
        DWORD bytesRead = 0;
        while (!cancelFlag.load(std::memory_order_relaxed)) {
            if (!InternetReadFile(request.handle, buffer, sizeof(buffer), &bytesRead)) {
                lastWinErr = GetLastError();
                if (errorMsg) {
                    *errorMsg = QString("Ошибка чтения WinINET для %1 (код %2).").arg(url).arg(lastWinErr);
                }
                outBytes.clear();
                return false;
            }
            if (bytesRead == 0) {
                break;
            }
            outBytes.append(buffer, static_cast<int>(bytesRead));
        }

        if (cancelFlag.load(std::memory_order_relaxed)) {
            if (errorMsg) {
                *errorMsg = QStringLiteral("Загрузка отменена.");
            }
            outBytes.clear();
            return false;
        }

        if (outBytes.isEmpty()) {
            if (errorMsg) {
                *errorMsg = QString("Пустой ответ от %1.").arg(url);
            }
            return false;
        }
        return true;
    };

    for (int attempt = 0; attempt < 2; ++attempt) {
        if (cancelFlag.load(std::memory_order_relaxed)) {
            if (errorMsg) {
                *errorMsg = QStringLiteral("Загрузка отменена.");
            }
            return false;
        }
        DWORD winErr = 0;
        if (attemptOnce(winErr)) {
            return true;
        }
        if (attempt == 0 && outHttpStatus == 0 && isTransientWinInetError(winErr) &&
            !cancelFlag.load(std::memory_order_relaxed)) {
            QThread::msleep(250);
            continue;
        }
        return false;
    }
    return false;
#else
    Q_UNUSED(url)
    Q_UNUSED(cancelFlag)
    if (errorMsg) {
        *errorMsg = QStringLiteral("WinINET доступен только на Windows.");
    }
    return false;
#endif
}

}  // namespace

LiveFeedFetcher::LiveFeedFetcher(QObject* parent) : QObject(parent) {}

LiveFeedFetcher::~LiveFeedFetcher() {
    m_cancelFlag->store(true, std::memory_order_relaxed);
    m_downloadQueue.clear();

    const QSet<QThread*> threads = m_activeThreads;
    for (QThread* thread : threads) {
        if (thread) {
            thread->disconnect(this);
            thread->wait(2000);
        }
    }
    m_activeThreads.clear();
}

void LiveFeedFetcher::trackWorker(QThread* worker) {
    m_activeThreads.insert(worker);
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    connect(worker, &QThread::finished, this, [this, worker]() {
        m_activeThreads.remove(worker);
    });
    worker->start();
}

QString LiveFeedFetcher::cacheDir() const {
    QDir dir(QCoreApplication::applicationDirPath());
    if (!dir.exists()) {
        dir = QDir::current();
    }
    dir.mkpath("cache/badges");
    dir.mkpath("cache/portraits");
    return dir.filePath("cache");
}

bool LiveFeedFetcher::parsePremierLeagueJson(const QByteArray& jsonBytes,
                                             std::vector<Team>& outTeams,
                                             std::vector<Player>& outPlayers,
                                             QString* errorMsg) {
    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorMsg) {
            *errorMsg = QString("Некорректный JSON: %1").arg(parseErr.errorString());
        }
        return false;
    }

    const QJsonObject root = doc.object();
    const QJsonArray teamsArr = root.value("teams").toArray();
    const QJsonArray elementsArr = root.value("elements").toArray();
    if (teamsArr.isEmpty() || elementsArr.isEmpty()) {
        if (errorMsg) {
            *errorMsg = "В JSON отсутствуют массивы 'teams' или 'elements'.";
        }
        return false;
    }

    std::vector<Team> parsedTeams;
    parsedTeams.reserve(teamsArr.size());
    std::map<unsigned int, Team> teamMap;

    for (const QJsonValue& val : teamsArr) {
        const QJsonObject obj = val.toObject();
        Team t;
        const long long rawId = obj.value("id").toInt();
        const int rawCode = obj.value("code").toInt();
        const int rawPos = obj.value("position").toInt(static_cast<int>(rawId));
        if (!t.setIdChecked(rawId) || rawCode < 0 || rawPos < 0) {
            continue;
        }
        t.badgeCode = static_cast<unsigned int>(rawCode);
        t.leaguePosition = static_cast<unsigned int>(rawPos);
        t.name = obj.value("name").toString();
        t.shortName = obj.value("short_name").toString();
        t.normalize();
        if (!t.isValid()) {
            continue;
        }
        parsedTeams.push_back(t);
        teamMap[t.id] = t;
    }
    std::sort(parsedTeams.begin(), parsedTeams.end(),
              [](const Team& a, const Team& b) { return a.id < b.id; });

    struct ElementScore {
        QJsonObject obj;
        int minutes = 0;
        int points = 0;
        int cost = 0;
    };
    std::map<unsigned int, std::vector<ElementScore>> grouped;
    for (const QJsonValue& val : elementsArr) {
        const QJsonObject obj = val.toObject();
        const int rawTid = obj.value("team").toInt();
        if (rawTid <= 0) {
            continue;
        }
        const unsigned int tid = static_cast<unsigned int>(rawTid);
        if (teamMap.find(tid) == teamMap.end()) {
            continue;
        }
        grouped[tid].push_back(ElementScore{
            obj,
            obj.value("minutes").toInt(),
            obj.value("total_points").toInt(),
            obj.value("now_cost").toInt()
        });
    }

    const auto& curated = curatedMarketValues();
    std::vector<Player> parsedPlayers;

    for (const Team& t : parsedTeams) {
        auto& roster = grouped[t.id];
        std::sort(roster.begin(), roster.end(), [](const ElementScore& a, const ElementScore& b) {
            if (a.minutes != b.minutes) {
                return a.minutes > b.minutes;
            }
            if (a.points != b.points) {
                return a.points > b.points;
            }
            return a.cost > b.cost;
        });

        const std::size_t limit = std::min<std::size_t>(15, roster.size());
        for (std::size_t i = 0; i < limit; ++i) {
            const QJsonObject& obj = roster[i].obj;
            Player p;
            const long long rawId = obj.value("id").toInt();
            const int rawCode = obj.value("code").toInt();
            if (!p.setIdChecked(rawId) || rawCode < 0) {
                continue;
            }
            p.photoCode = static_cast<unsigned int>(rawCode);
            p.name = obj.value("web_name").toString().trimmed();
            const QString first = obj.value("first_name").toString().trimmed();
            const QString second = obj.value("second_name").toString().trimmed();
            p.fullName = (first + " " + second).trimmed();
            if (p.fullName.isEmpty()) {
                p.fullName = p.name;
            }
            if (p.name.isEmpty()) {
                continue;
            }

            p.teamId = t.id;
            p.position = mapElementTypeToPos(obj.value("element_type").toInt(3));

            const int goalsRaw = std::max(0, obj.value("goals_scored").toInt());
            const int assistsRaw = std::max(0, obj.value("assists").toInt());
            p.setAssistsChecked(assistsRaw);
            p.goals = (p.position == "GK")
                          ? 0
                          : static_cast<unsigned short>(std::min(goalsRaw, 65534));
            p.minutes = std::max(0, obj.value("minutes").toInt());
            p.cleanSheets = std::max(0, obj.value("clean_sheets").toInt());
            p.yellowCards = std::max(0, obj.value("yellow_cards").toInt());
            p.redCards = std::max(0, obj.value("red_cards").toInt());
            p.xG = std::max(0.0, jsonToDouble(obj.value("expected_goals")));
            p.xA = std::max(0.0, jsonToDouble(obj.value("expected_assists")));
            p.ictIndex = jsonToDouble(obj.value("ict_index"));
            p.form = jsonToDouble(obj.value("form"));
            const int nowCost = obj.value("now_cost").toInt(45);

            const double rawRating =
                6.15 +
                std::min(1.05, p.form * 0.11) +
                std::min(0.85, p.ictIndex * 0.0085) +
                std::min(0.45, p.goals * 0.08 + p.assists * 0.06) +
                std::min(0.30, p.minutes / 3200.0) +
                ((p.position == "GK" || p.position == "DEF") && p.cleanSheets >= 3 ? 0.18 : 0.0);
            p.setRatingChecked(std::round(std::clamp(rawRating, 6.00, 9.20) * 100.0) / 100.0);

            if (curated.contains(p.name)) {
                p.setMarketValueChecked(curated.value(p.name));
            } else {
                const double rawVal = std::max(4.0, (nowCost - 38) * 1.45 + (p.rating - 6.2) * 14.0);
                p.setMarketValueChecked(std::round(rawVal * 10.0) / 10.0);
            }

            if (p.isValid()) {
                parsedPlayers.push_back(p);
            }
        }
    }

    if (parsedTeams.empty() || parsedPlayers.empty()) {
        if (errorMsg) {
            *errorMsg = "Не удалось извлечь команды или игроков из JSON.";
        }
        return false;
    }

    outTeams = std::move(parsedTeams);
    outPlayers = std::move(parsedPlayers);
    return true;
}

void LiveFeedFetcher::fetchLiveLeagueData() {
    if (m_isSyncing) {
        emit fetchError("Синхронизация Premier League уже выполняется.");
        return;
    }

    m_isSyncing = true;
    QPointer<LiveFeedFetcher> self(this);
    const auto cancelFlag = m_cancelFlag;

    QThread* worker = QThread::create([self, cancelFlag]() {
        QByteArray bytes;
        int httpStatus = 0;
        QString err;
        std::vector<Team> teams;
        std::vector<Player> players;

        bool ok = downloadUrlBytes(
            QStringLiteral("https://fantasy.premierleague.com/api/bootstrap-static/"),
            *cancelFlag,
            bytes,
            httpStatus,
            &err);
        if (ok) {
            ok = parsePremierLeagueJson(bytes, teams, players, &err);
        }

        if (cancelFlag->load(std::memory_order_relaxed)) {
            return;
        }

        QMetaObject::invokeMethod(
            self.data(),
            [self, ok, teams = std::move(teams), players = std::move(players), err]() {
                if (!self || self->m_cancelFlag->load(std::memory_order_relaxed)) {
                    return;
                }
                self->m_isSyncing = false;
                if (!ok) {
                    emit self->fetchError(err);
                } else {
                    emit self->leagueDataReady(QStringLiteral("Premier League"), teams, players);
                }
            },
            Qt::QueuedConnection);
    });

    trackWorker(worker);
}

void LiveFeedFetcher::requestTeamBadge(unsigned int badgeCode) {
    if (badgeCode == 0 || badgeCode >= std::numeric_limits<unsigned int>::max()) {
        return;
    }
    const QString key = QString("badge_%1").arg(badgeCode);
    if (m_failedKeys.contains(key)) {
        return;
    }

    const QString destPath = QDir(cacheDir()).filePath(QString("badges/t%1.png").arg(badgeCode));
    if (QFile::exists(destPath)) {
        QTimer::singleShot(0, this, [this, badgeCode, destPath]() {
            emit badgeReady(badgeCode, destPath);
        });
        return;
    }

    const QString url = QString("https://resources.premierleague.com/premierleague/badges/70/t%1.png").arg(badgeCode);
    enqueueDownload(DownloadTask{true, badgeCode, key, url, QString(), destPath});
}

void LiveFeedFetcher::requestPortrait(unsigned int photoCode) {
    if (photoCode == 0 || photoCode >= std::numeric_limits<unsigned int>::max()) {
        return;
    }
    const QString key = QString("portrait_%1").arg(photoCode);
    if (m_failedKeys.contains(key)) {
        return;
    }

    const QString destPath = QDir(cacheDir()).filePath(QString("portraits/p%1.png").arg(photoCode));
    if (QFile::exists(destPath)) {
        QTimer::singleShot(0, this, [this, photoCode, destPath]() {
            emit portraitReady(photoCode, destPath);
        });
        return;
    }

    const QString url = QString("https://resources.premierleague.com/premierleague25/photos/players/110x140/%1.png")
                            .arg(photoCode);
    const QString fallback = QString("https://resources.premierleague.com/premierleague/photos/players/110x140/p%1.png")
                                 .arg(photoCode);
    enqueueDownload(DownloadTask{false, photoCode, key, url, fallback, destPath});
}

void LiveFeedFetcher::enqueueDownload(const DownloadTask& task) {
    if (m_inFlightKeys.contains(task.key) || m_failedKeys.contains(task.key)) {
        return;
    }
    m_inFlightKeys.insert(task.key);
    m_downloadQueue.push_back(task);
    pumpDownloadQueue();
}

void LiveFeedFetcher::pumpDownloadQueue() {
    while (m_activeDownloads < kMaxConcurrentImageDownloads &&
           !m_downloadQueue.empty() &&
           !m_cancelFlag->load(std::memory_order_relaxed)) {
        const DownloadTask task = m_downloadQueue.front();
        m_downloadQueue.pop_front();
        ++m_activeDownloads;

        QPointer<LiveFeedFetcher> self(this);
        const auto cancelFlag = m_cancelFlag;

        QThread* worker = QThread::create([self, cancelFlag, task]() {
            QByteArray bytes;
            int httpStatus = 0;
            QString err;
            bool ok = downloadUrlBytes(task.url, *cancelFlag, bytes, httpStatus, &err) &&
                      isValidImageHeader(bytes);

            if (ok && !cancelFlag->load(std::memory_order_relaxed)) {
                const QString tmpPath = task.destPath + ".tmp";
                QFile::remove(tmpPath);
                QFile f(tmpPath);
                if (f.open(QIODevice::WriteOnly)) {
                    const qint64 written = f.write(bytes);
                    f.close();
                    if (written == bytes.size()) {
                        QFile::remove(task.destPath);
                        ok = QFile::rename(tmpPath, task.destPath);
                    } else {
                        QFile::remove(tmpPath);
                        ok = false;
                    }
                } else {
                    ok = false;
                }
            }

            if (cancelFlag->load(std::memory_order_relaxed)) {
                return;
            }

            QMetaObject::invokeMethod(
                self.data(),
                [self, task, ok]() {
                    if (!self || self->m_cancelFlag->load(std::memory_order_relaxed)) {
                        return;
                    }
                    --self->m_activeDownloads;
                    self->m_inFlightKeys.remove(task.key);

                    if (ok && QFile::exists(task.destPath)) {
                        if (task.isBadge) {
                            emit self->badgeReady(task.code, task.destPath);
                        } else {
                            emit self->portraitReady(task.code, task.destPath);
                        }
                        self->pumpDownloadQueue();
                        return;
                    }

                    if (!task.fallbackUrl.isEmpty()) {
                        DownloadTask retry = task;
                        retry.url = task.fallbackUrl;
                        retry.fallbackUrl.clear();
                        self->m_inFlightKeys.insert(retry.key);
                        self->m_downloadQueue.push_back(retry);
                    } else {
                        self->m_failedKeys.insert(task.key);
                    }
                    self->pumpDownloadQueue();
                },
                Qt::QueuedConnection);
        });

        trackWorker(worker);
    }
}
