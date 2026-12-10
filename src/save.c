#include "save.h"
#include <inttypes.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

#define LEGACY_SAVE_HEADER "FARM_SAVE 1"
#define SAVE_HEADER "FARM_SAVE 2"
#define SECONDS_PER_MINUTE 60
#define MINUTES_PER_HOUR 60
#define MAX_OFFLINE_HOURS 24
#define GOLD_PER_MINUTE 2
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
    // Замечаем реальное время после записи основных данных профиля.
    time_t saved_at = time(NULL);
    return saved_at != (time_t)-1 && (intmax_t)saved_at >= 0 &&
        fprintf(file, "saved_at %" PRIdMAX "\n", (intmax_t)saved_at) >= 0;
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

// Читаем целую строку, отклоняя слишком длинные строки и нулевые байты.
static int read_save_line(FILE* file, char* line, size_t capacity)
{
    size_t length = 0;
    int c;
    while ((c = fgetc(file)) != '\n' && c != EOF) {
        if (c == '\0' || length == capacity - 1) return 0;
        line[length++] = (char)c;
    }
    if (length && line[length - 1] == '\r') length--;
    line[length] = '\0';
    return length > 0 && !ferror(file);
}

// Проверяем метку строки, количество чисел и допустимый диапазон каждого поля.
static int read_values(FILE* file, const char* label, uintmax_t* values,
    const uintmax_t* limits, size_t count, size_t optional_record)
{
    char line[INPUT_SIZE];
    size_t label_length = strlen(label);
    if (!read_save_line(file, line, sizeof(line)) ||
        strncmp(line, label, label_length) != 0) return 0;
    char* field = line + label_length;
    for (size_t i = 0; i < count; i++) {
        if (*field != ' ') return 0;
        while (*field == ' ') field++;
        if (i == optional_record && field[0] == '-' && field[1] == '1') {
            values[i] = UINTMAX_MAX;
            field += 2;
            continue;
        }
        if (*field < '0' || *field > '9') return 0;
        char* end;
        errno = 0;
        values[i] = strtoumax(field, &end, 10);
        if (errno == ERANGE || values[i] > limits[i]) return 0;
        field = end;
    }
    return *field == '\0';
}

#define READ_VALUES(file, label, values, limits) \
    read_values(file, label, values, limits, sizeof(values) / sizeof((values)[0]), SIZE_MAX)

static int read_profile(FILE* file, Player* player, GameClock* clock, intmax_t* saved_at)
{
    char line[INPUT_SIZE];
    uintmax_t hero[7], game_time[2], stats[9], slot[2];
    const uintmax_t hero_limits[] = {INT_MAX, INT_MAX, INT_MAX, INT_MAX, INT_MAX, INT_MAX, INT_MAX};
    const uintmax_t clock_limits[] = {INT_MAX, HOURS_PER_DAY - 1};
    const uintmax_t stat_limits[] = {UINTMAX_MAX, UINTMAX_MAX, UINTMAX_MAX, UINTMAX_MAX,
        INT_MAX, INT_MAX, INT_MAX, INTMAX_MAX, INTMAX_MAX};
    const uintmax_t slot_limits[] = {INT_MAX, MAX_ITEMS - 1};
    const size_t record_index = 7;

    if (!read_save_line(file, line, sizeof(line))) return 0;
    int legacy = strcmp(line, LEGACY_SAVE_HEADER) == 0;
    if (!legacy && strcmp(line, SAVE_HEADER) != 0) return 0;
    if (!read_save_line(file, line, sizeof(line)) || strlen(line) >= sizeof(player->name)) return 0;
    strcpy(player->name, line);
    if (!READ_VALUES(file, "hero", hero, hero_limits) ||
        !READ_VALUES(file, "clock", game_time, clock_limits) ||
        !read_values(file, "stats", stats, stat_limits, sizeof(stats) / sizeof(stats[0]), record_index))
        return 0;
    if (hero[1] == 0 || hero[0] > hero[1] || hero[3] == 0 || hero[2] > hero[3] ||
        hero[4] == 0 || game_time[0] == 0) return 0;

    player->hp = (int)hero[0];
    player->max_hp = (int)hero[1];
    player->stamina = (int)hero[2];
    player->max_stamina = (int)hero[3];
    player->attack = (int)hero[4];
    player->defense = (int)hero[5];
    player->gold = (int)hero[6];
    *clock = (GameClock){(int)game_time[0], (int)game_time[1]};
    player->stats = (Stats){
        .steps = stats[0], .resources = stats[1], .medkits = stats[2], .monsters = stats[3],
        .deepest_floor = (int)stats[4], .max_damage_dealt = (int)stats[5],
        .max_damage_taken = (int)stats[6],
        .best_floor_seconds = stats[record_index] == UINTMAX_MAX ? -1 : (intmax_t)stats[record_index],
        .played_seconds = (intmax_t)stats[8]
    };
    for (int i = 0; i < INV_SIZE; i++) {
        if (!READ_VALUES(file, "slot", slot, slot_limits) || (slot[0] == 0 && slot[1] != 0))
            return 0;
        player->counts[i] = (int)slot[0];
        player->ids[i] = (int)slot[1];
    }
    if (!legacy) {
        uintmax_t timestamp[1];
        const uintmax_t time_limit[] = {INTMAX_MAX};
        if (!READ_VALUES(file, "saved_at", timestamp, time_limit)) return 0;
        *saved_at = (intmax_t)timestamp[0];
    }
    return fgetc(file) == EOF && !ferror(file);
}

// Начисляем доход за полные минуты с лимитом в сутки и с учётом вместимости кошелька.
static void apply_offline_progress(Player* player, intmax_t saved_at)
{
    const int max_minutes = MAX_OFFLINE_HOURS * MINUTES_PER_HOUR;
    intmax_t now = (intmax_t)player->session_started;
    intmax_t minutes = saved_at >= 0 && now > saved_at ? (now - saved_at) / SECONDS_PER_MINUTE : 0;
    int credited_minutes = minutes > max_minutes ? max_minutes : (int)minutes;
    int reward = credited_minutes * GOLD_PER_MINUTE;
    if (reward > INT_MAX - player->gold) reward = INT_MAX - player->gold;
    player->gold += reward;
    printf("Вы отсутствовали %" PRIdMAX " мин. Ваша ферма заработала %d золота!\n", minutes, reward);
}

// Меняем активного героя только после полной проверки сохранения.
void load_player(const char* path, Player** current, GameClock* clock)
{
    FILE* file = fopen(path, "r");
    if (!file) {
        if (errno == ENOENT) printf("Файл сохранения %s не найден.\n", path);
        else printf("Не удалось открыть файл сохранения %s.\n", path);
        return;
    }

    Player profile = {0};
    GameClock loaded_clock;
    intmax_t saved_at = -1;
    int valid = read_profile(file, &profile, &loaded_clock, &saved_at);
    if (fclose(file) != 0 || !valid) {
        printf("Файл сохранения %s повреждён или имеет неверный формат.\n", path);
        return;
    }
    Player* loaded = malloc(sizeof(*loaded));
    if (!loaded) {
        puts("Не удалось выделить память для загруженного персонажа.");
        return;
    }

    *loaded = profile;
    destroy_player(*current);
    loaded->session_started = time(NULL);
    *current = loaded;
    *clock = loaded_clock;
    printf("Персонаж %s загружен из %s.\n", loaded->name, path);
    apply_offline_progress(loaded, saved_at);
}
