#pragma once

#include "model/LeagueRepository.h"

#include <QMainWindow>

class QButtonGroup;
class QStackedWidget;
class ScoutingPage;

/**
 * @brief Main SmartFootball window: left navigation rail + stacked pages.
 *
 * League, Scouting and Compare pages are connected to the shared model and
 * controller; the remaining sections are intentionally outside this module.
 */
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

private:
    void setupUi();
    void applyTheme();
    void openPage(int index);
    void saveDatabase();

    LeagueRepository m_repository;
    QButtonGroup* m_navGroup = nullptr;
    QStackedWidget* m_pages = nullptr;
    ScoutingPage* m_scoutingPage = nullptr;
};
