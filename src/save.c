#include "save.h"
#include <inttypes.h>
#ifdef _WIN32
#include <windows.h>
#endif

#define SAVE_HEADER "FARM_SAVE 1"
#define TEMP_SUFFIX ".tmp"

// Пишем поля в фиксированном порядке, включая все слоты рюкзака.
static int write_save(FILE* file, const Player* player, const GameClock* clock)
{
    const Stats* stats = &player->stats;
    if (fprintf(file, "%s\n%s\n", SAVE_HEADER, player->name) < 0 ||
        fprintf(file, "hero %d %d %d %d %d %d %d\n",
            player->hp, player->max_hp, player->stamina, player->max_stamina,
            player->attack, player->defense, player->gold) < 0 ||
        fprintf(file, "clock %d %d\n", clock->day, clock->hour) < 0 ||
        fprintf(file, "stats %" PRIuMAX " %" PRIuMAX " %" PRIuMAX " %" PRIuMAX
            " %d %d %d %" PRIdMAX " %" PRIdMAX "\n",
            stats->steps, stats->resources, stats->medkits, stats->monsters,
            stats->deepest_floor, stats->max_damage_dealt, stats->max_damage_taken,
            stats->best_floor_seconds, played_seconds(player)) < 0) return 0;

    for (int slot = 0; slot < INV_SIZE; slot++) {
        if (fprintf(file, "slot %d %d\n", player->counts[slot], player->ids[slot]) < 0)
            return 0;
    }
    return 1;
}

// Заменяем сохранение после успешной записи и закрытия временного файла.
int save_player(const char* path, const Player* player, const GameClock* clock)
{
    char temp[INPUT_SIZE + sizeof(TEMP_SUFFIX)];
    int length = snprintf(temp, sizeof(temp), "%s%s", path, TEMP_SUFFIX);
    if (length < 0 || (size_t)length >= sizeof(temp)) return 0;

    FILE* file = fopen(temp, "wx");
    if (!file) return 0;
    int written = write_save(file, player, clock);
    if (fclose(file) != 0) written = 0;
    if (written) {
#ifdef _WIN32
        if (MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING)) return 1;
#else
        if (rename(temp, path) == 0) return 1;
#endif
    }
    remove(temp);
    return 0;
}
