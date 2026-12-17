#include "ui/PlayerProfilePage.h"

#include "ui/FmAnalyticsWidget.h"
#include "ui/FmStyle.h"

#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

// Плитка статистики: подпись сверху, крупное значение снизу.
QFrame* buildStatTile(const QString& title, QLabel** outValue, QWidget* parent) {
    auto* tile = new QFrame(parent);
    tile->setObjectName("innerTile");
    auto* box = new QVBoxLayout(tile);
    box->setContentsMargins(12, 8, 12, 8);
    box->setSpacing(2);

    auto* caption = new QLabel(title, tile);
    caption->setObjectName("mutedLabel");
    auto* value = new QLabel("—", tile);
    value->setObjectName("kpiValue");
    box->addWidget(caption);
    box->addWidget(value);

    *outValue = value;
    return tile;
}

// Рамка с подписью и крупным значением (рейтинг, стоимость).
QFrame* buildMetricBox(const QString& title, QLabel* value, int minWidth, QWidget* parent) {
    auto* box = new QFrame(parent);
    box->setObjectName("metricBox");
    box->setMinimumWidth(minWidth);
    auto* layout = new QVBoxLayout(box);
    layout->setContentsMargins(14, 10, 14, 10);

    auto* caption = new QLabel(title, box);
    caption->setObjectName("mutedLabel");
    caption->setAlignment(Qt::AlignCenter);
    value->setParent(box);
    value->setAlignment(Qt::AlignCenter);
    layout->addWidget(caption);
    layout->addWidget(value);
    return box;
}

QString positionPillStyle(const QString& position) {
    return QString("background-color: %1; color: #090d16; font-weight: bold; font-size: 10px; "
                   "border-radius: 4px; padding: 2px 7px;")
        .arg(FmStyle::positionColor(position).name());
}

}  // namespace

PlayerProfilePage::PlayerProfilePage(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    // --- Шапка игрока ---
    auto* header = new QFrame(this);
    header->setObjectName("card");
    auto* headerRow = new QHBoxLayout(header);
    headerRow->setContentsMargins(16, 14, 16, 14);
    headerRow->setSpacing(16);

    m_portraitLabel = new QLabel("—", header);
    m_portraitLabel->setObjectName("portraitBox");
    m_portraitLabel->setFixedSize(104, 126);
    m_portraitLabel->setAlignment(Qt::AlignCenter);

    m_positionLabel = new QLabel(header);
    m_positionLabel->setFixedHeight(22);
    m_clubLabel = new QLabel("—", header);
    m_clubLabel->setObjectName("mutedLabel");
    auto* metaRow = new QHBoxLayout();
    metaRow->setSpacing(8);
    metaRow->addWidget(m_positionLabel);
    metaRow->addWidget(m_clubLabel, 1);

    m_nameLabel = new QLabel("Выберите игрока", header);
    m_nameLabel->setObjectName("playerHeroName");
    m_nameLabel->setWordWrap(true);
    m_starsLabel = new QLabel("Клик по игроку в Scouting покажет его здесь", header);
    m_starsLabel->setObjectName("fmStarsLabel");

    auto* idColumn = new QVBoxLayout();
    idColumn->setSpacing(6);
    idColumn->addLayout(metaRow);
    idColumn->addWidget(m_nameLabel);
    idColumn->addWidget(m_starsLabel);
    idColumn->addStretch(1);

    m_ratingLabel = new QLabel("—");
    m_ratingLabel->setObjectName("heroRating");
    m_valueLabel = new QLabel("—");
    m_valueLabel->setObjectName("heroValue");

    m_favoriteButton = new QPushButton("★ В шорт-лист", header);
    m_favoriteButton->setObjectName("secondaryButton");
    m_favoriteButton->setCursor(Qt::PointingHandCursor);
    connect(m_favoriteButton, &QPushButton::clicked, this, [this]() { emit favoriteToggled(m_playerId); });

    m_compareButton = new QPushButton("Сравнить…", header);
    m_compareButton->setObjectName("accentButton");
    m_compareButton->setCursor(Qt::PointingHandCursor);
    connect(m_compareButton, &QPushButton::clicked, this, [this]() { emit compareRequested(m_playerId); });

    auto* actionsColumn = new QVBoxLayout();
    actionsColumn->setSpacing(8);
    actionsColumn->addStretch(1);
    actionsColumn->addWidget(m_favoriteButton);
    actionsColumn->addWidget(m_compareButton);
    actionsColumn->addStretch(1);

    headerRow->addWidget(m_portraitLabel);
    headerRow->addLayout(idColumn, 1);
    headerRow->addWidget(buildMetricBox("РЕЙТИНГ", m_ratingLabel, 122, header));
    headerRow->addWidget(buildMetricBox("СТОИМОСТЬ", m_valueLabel, 134, header));
    headerRow->addLayout(actionsColumn);
    layout->addWidget(header);

    // --- Три колонки: радар | статистика сезона | скаутский отчёт ---
    auto* body = new QHBoxLayout();
    body->setSpacing(12);

    m_analytics = new FmAnalyticsWidget(this);
    m_analytics->setShowPitch(true);
    body->addWidget(m_analytics, 5);

    auto* statsCard = new QFrame(this);
    statsCard->setObjectName("card");
    auto* statsBox = new QVBoxLayout(statsCard);
    statsBox->setContentsMargins(14, 12, 14, 14);
    statsBox->setSpacing(10);
    auto* statsTitle = new QLabel("СТАТИСТИКА СЕЗОНА", statsCard);
    statsTitle->setObjectName("sectionTitle");
    statsBox->addWidget(statsTitle);

    const std::array<QString, 9> statTitles = {
        "ГОЛЫ", "АССИСТЫ", "xG",
        "xA", "МИНУТЫ", "СУХИЕ МАТЧИ",
        "ЖК / КК", "ФОРМА", "ICT"};
    auto* grid = new QGridLayout();
    grid->setSpacing(8);
    for (int i = 0; i < 9; ++i) {
        grid->addWidget(buildStatTile(statTitles[i], &m_statValues[i], statsCard), i / 3, i % 3);
    }
    statsBox->addLayout(grid, 1);
    body->addWidget(statsCard, 4);

    auto* editorCard = new QFrame(this);
    editorCard->setObjectName("card");
    auto* editorBox = new QVBoxLayout(editorCard);
    editorBox->setContentsMargins(14, 12, 14, 14);
    editorBox->setSpacing(10);
    auto* editorTitle = new QLabel("СКАУТСКИЙ ОТЧЁТ И ОЦЕНКА", editorCard);
    editorTitle->setObjectName("sectionTitle");
    editorBox->addWidget(editorTitle);

    m_ratingSpin = new QDoubleSpinBox(editorCard);
    m_ratingSpin->setRange(0.0, 10.0);  // те же границы, что проверяет Player::isValidRating
    m_ratingSpin->setSingleStep(0.05);
    m_ratingSpin->setDecimals(2);

    m_valueSpin = new QDoubleSpinBox(editorCard);
    m_valueSpin->setRange(0.0, 500.0);
    m_valueSpin->setSingleStep(1.0);
    m_valueSpin->setDecimals(1);
    m_valueSpin->setPrefix("€");
    m_valueSpin->setSuffix("M");

    auto* form = new QFormLayout();
    form->setSpacing(8);
    form->addRow("Рейтинг:", m_ratingSpin);
    form->addRow("Стоимость:", m_valueSpin);
    editorBox->addLayout(form);

    auto* noteCaption = new QLabel("Заметка скаута:", editorCard);
    noteCaption->setObjectName("mutedLabel");
    m_noteEdit = new QPlainTextEdit(editorCard);
    m_noteEdit->setPlaceholderText("Сильные и слабые стороны, вывод по трансферу…");

    m_saveButton = new QPushButton("Сохранить отчёт", editorCard);
    m_saveButton->setObjectName("accentButton");
    m_saveButton->setCursor(Qt::PointingHandCursor);
    connect(m_saveButton, &QPushButton::clicked, this, [this]() {
        emit valuationSaved(m_playerId, m_ratingSpin->value(), m_valueSpin->value(),
                            m_noteEdit->toPlainText());
    });

    editorBox->addWidget(noteCaption);
    editorBox->addWidget(m_noteEdit, 1);
    editorBox->addWidget(m_saveButton);
    body->addWidget(editorCard, 4);

    layout->addLayout(body, 1);

    setPlayer(nullptr, QString());
}

void PlayerProfilePage::setPlayer(const Player* player, const QString& clubName) {
    m_playerId = player ? player->id : 0;
    m_currentPosition = player ? player->position : QString();
    m_analytics->setPlayers(player);
    m_favoriteButton->setEnabled(player != nullptr);
    m_compareButton->setEnabled(player != nullptr);
    m_saveButton->setEnabled(player != nullptr);
    m_ratingSpin->setEnabled(player != nullptr);
    m_valueSpin->setEnabled(player != nullptr);
    m_noteEdit->setEnabled(player != nullptr);
    m_portraitLabel->setPixmap(QPixmap());

    if (player == nullptr) {
        m_portraitLabel->setText("—");
        m_positionLabel->hide();
        m_clubLabel->setText("—");
        m_nameLabel->setText("Выберите игрока");
        m_starsLabel->setText("Клик по игроку в Scouting покажет его здесь");
        m_ratingLabel->setText("—");
        m_valueLabel->setText("—");
        m_favoriteButton->setText("★ В шорт-лист");
        for (QLabel* value : m_statValues) {
            value->setText("—");
        }
        m_noteEdit->clear();
        return;
    }

    // Портреты подключим вместе с загрузкой картинок, пока в рамке позиция.
    m_portraitLabel->setText(player->position);
    m_positionLabel->show();
    m_positionLabel->setText(player->position);
    m_positionLabel->setStyleSheet(positionPillStyle(player->position));
    m_clubLabel->setText(QString("%1  •  #%2").arg(clubName).arg(player->id));
    m_nameLabel->setText(player->displayFullName());
    m_starsLabel->setText(FmStyle::starSummary(player->rating));

    m_ratingLabel->setText(QString::number(player->rating, 'f', 2));
    m_ratingLabel->setStyleSheet(QString("color: %1; font-size: 17pt; font-weight: bold;")
                                     .arg(FmStyle::ratingColor(player->rating).name()));
    m_valueLabel->setText(player->formattedMarketValue());
    m_favoriteButton->setText(player->isFavorite ? "★ В шорт-листе" : "★ В шорт-лист");

    m_statValues[0]->setText(QString::number(player->goals));
    m_statValues[1]->setText(QString::number(player->assists));
    m_statValues[2]->setText(QString::number(player->xG, 'f', 2));
    m_statValues[3]->setText(QString::number(player->xA, 'f', 2));
    m_statValues[4]->setText(QString::number(player->minutes));
    m_statValues[5]->setText(QString::number(player->cleanSheets));
    m_statValues[6]->setText(QString("%1 / %2").arg(player->yellowCards).arg(player->redCards));
    m_statValues[7]->setText(QString::number(player->form, 'f', 1));
    m_statValues[8]->setText(QString::number(player->ictIndex, 'f', 1));

    m_ratingSpin->setValue(player->rating);
    m_valueSpin->setValue(player->marketValueM);
    m_noteEdit->setPlainText(player->scoutNote);
}

void PlayerProfilePage::setPortrait(const QPixmap& portrait) {
    if (!portrait.isNull()) {
        m_portraitLabel->setPixmap(
            portrait.scaled(m_portraitLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        return;
    }
    m_portraitLabel->setPixmap(QPixmap());
    m_portraitLabel->setText(m_currentPosition.isEmpty() ? QStringLiteral("—") : m_currentPosition);
}
