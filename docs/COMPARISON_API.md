# API сравнения игроков

Вызовите `ScoutController::comparePlayers(firstId, secondId)`. Контроллер ищет по идентификаторам в полном списке, полученном при создании или через `setPlayers`. Поиск и фильтры Scouting на сравнение не влияют, поэтому Compare работает с полной базой.

Метод возвращает `PlayerComparisonResult` — `std::variant<PlayerComparison, QString>`. При успехе `first` и `second` содержат копии объектов `Player`, включая имя, позицию, `teamId`, рейтинг, рыночную стоимость, голы, ассисты, `xG` и `xA`. Для суммарного вклада каждого игрока вызовите `goalContributions()`.

| Поле результата | Значение |
| --- | --- |
| `ratingDifference` | Разница в рейтинге |
| `marketValueDifferenceM` | Разница в стоимости в миллионах евро |
| `goalsDifference` | Разница в количестве голов |
| `assistsDifference` | Разница в количестве ассистов |
| `goalContributionsDifference` | Разница в суммарном вкладе «голы + ассисты» |
| `xGDifference` | Разница в ожидаемых голах |
| `xADifference` | Разница в ожидаемых ассистах |

Все разницы считаются в порядке «первый минус второй». При совпадении значений разница равна нулю. При одинаковых, некорректных или отсутствующих ID вернётся сообщение об ошибке на русском языке. Если в старом XML нет атрибутов `xG` или `xA`, загрузчик использует `0.0` для обратной совместимости.

```cpp
#include "logic/ScoutController.h"

// repository — загруженный LeagueRepository.
ScoutController scout(repository.players());
const auto result = scout.comparePlayers(3, 7);
if (const auto* comparison = std::get_if<PlayerComparison>(&result)) {
    // Передать данные игроков и разницы в виджеты Compare.
    const auto firstTotal = comparison->first.goalContributions();
    const auto secondTotal = comparison->second.goalContributions();
} else {
    const QString& error = std::get<QString>(result);
    // Показать ошибку рядом с выбором игроков.
}
```

На странице Compare заполните два списка игроками из репозитория и храните `Player::id` в данных каждого пункта. Передайте выбранные ID в контроллер. Названия клубов получайте через `LeagueRepository::findTeamById`, используя `teamId` из результата. Покажите показатели в двух колонках и отдельно выведите разницы по рейтингу, стоимости, голам, ассистам, `xG`, `xA` и «Г+А». API возвращает фактические показатели и не определяет победителя. Реализованная `ComparePage` показывает сообщение для пустой базы, отсутствующего ID и одинакового выбора.
