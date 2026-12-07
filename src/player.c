#include "player.h"
#include "utils.h"
#include <ctype.h>
#include <inttypes.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define START_HP 100
#define START_STAMINA 50

// Системное время может быть недоступно или переведено назад.
intmax_t elapsed_seconds(time_t start, time_t end)
{
    if (start == (time_t)-1 || end == (time_t)-1 || end < start) return 0;
    double seconds = difftime(end, start);
    return seconds >= (double)INTMAX_MAX ? INTMAX_MAX : (intmax_t)seconds;
}

// Складываем время предыдущих сессий и текущей.
intmax_t played_seconds(const Player* player)
{
    intmax_t elapsed = elapsed_seconds(player->session_started, time(NULL));
    intmax_t accumulated = player->stats.played_seconds;
    return elapsed > INTMAX_MAX - accumulated ? INTMAX_MAX : accumulated + elapsed;
}

// Показываем статистику в меню и при завершении сессии героя.
void print_stats(const Player* player)
{
    const Stats* stats = &player->stats;
    printf("\nСтатистика героя %s\n", player->name);
    printf("Шагов в походах: %" PRIuMAX "\n", stats->steps);
    printf("Ресурсов добыто: %" PRIuMAX "\n", stats->resources);
    printf("Аптечек собрано: %" PRIuMAX "\n", stats->medkits);
    printf("Монстров побеждено: %" PRIuMAX "\n", stats->monsters);
    printf("Максимальный этаж: %d\n", stats->deepest_floor);
    printf("Максимальный нанесённый урон: %d\n", stats->max_damage_dealt);
    printf("Максимальный полученный урон: %d\n", stats->max_damage_taken);
    if (stats->best_floor_seconds < 0) puts("Рекорд этажа: пока нет");
    else printf("Рекорд этажа: %" PRIdMAX " сек.\n", stats->best_floor_seconds);
    printf("Общее время в игре: %" PRIdMAX " сек.\n", played_seconds(player));
}

void destroy_player(Player* player)
{
    if (!player) return;
    print_stats(player);
    printf("Память структуры по адресу %p освобождена\n", (void*)player);
    free(player);
}

// С таким уроном герой начинает игру.
#define START_ATTACK 5
#define START_DEFENSE 2
#define SHIELD_HP_DIVISOR 2

Player* create_player(Player* previous)
{
    char name[MAX_FARMER_NAME];
    int confirm;
    Player* player;

    if (previous && (!read_int("Удалить прежнего героя? 1 — да, 0 — нет: ",
        0, 1, &confirm) || !confirm)) return previous;
    if (!read_text("Введите имя фермера: ", name, sizeof(name))) return previous;
    player = calloc(1, sizeof(*player));
    if (!player) {
        puts("Не удалось выделить память для персонажа.");
        return previous;
    }
    strcpy(player->name, name);
    player->hp = player->max_hp = START_HP;
    player->stamina = player->max_stamina = START_STAMINA;
    player->attack = START_ATTACK;
    player->defense = START_DEFENSE;
    player->stats.best_floor_seconds = -1;
    destroy_player(previous);
    player->session_started = time(NULL);
    return player;
}

void print_player(const Player* player)
{
    printf("%s | HP: %d/%d | Выносливость: %d/%d | Золото: %d\n",
        player->name, player->hp, player->max_hp,
        player->stamina, player->max_stamina, player->gold);
}

#define EFFECT_CHANCE_PERCENT 5
#define EFFECT_DURATION 10
#define PERCENT_TOTAL 100
#define SPRAIN_COST_MULTIPLIER 2
#define POISON_DAMAGE 2

static const char* status_name(StatusEffect effect)
{
    switch (effect) {
    case SPRAIN: return "Растяжение";
    case POISON: return "Отравление";
    case VIGOR: return "Бодрость";
    case HEALTHY: return "Здоров";
    }
    return "Здоров";
}

void print_status(const Player* player)
{
    printf("Состояние: %s", status_name(player->buff.type));
    if (player->buff.steps_left > 0) printf(" (%d ходов)", player->buff.steps_left);
    putchar('\n');
}

// Щит включается, когда после урона остаётся меньше половины здоровья.
int damage_player(Player* player, int damage)
{
    int lost = damage < player->hp ? damage : player->hp;
    player->hp -= lost;
    if (player->shield == SHIELD_READY && player->hp > 0 &&
        player->hp < player->max_hp - player->max_hp / SHIELD_HP_DIVISOR) {
        player->shield = SHIELD_ACTIVE;
    }
    return lost;
}

int apply_step_effect(Player* player, int base_cost)
{
    Buff* buff = &player->buff;
    int cost = base_cost;

    switch (buff->type) {
    case SPRAIN: cost *= SPRAIN_COST_MULTIPLIER; break;
    case POISON:
        damage_player(player, POISON_DAMAGE);
        break;
    case VIGOR: cost = 0; break;
    case HEALTHY: break;
    }

    if (buff->steps_left > 0 && --buff->steps_left == 0) buff->type = HEALTHY;

    if (rand() % PERCENT_TOTAL < EFFECT_CHANCE_PERCENT) {
        buff->type = (StatusEffect)(SPRAIN + rand() % (VIGOR - SPRAIN + 1));
        buff->steps_left = EFFECT_DURATION;
        printf("%s. Новый эффект: %s (%d ходов).\n",
            buff->type == SPRAIN ? "Герой наступил на колючку" : "Герой съел странную ягоду",
            status_name(buff->type), buff->steps_left);
    }
    return cost;
}

void show_inventory(const int* counts, const char item_names[][MAX_NAME_LEN], const int* ids)
{
    int i;

    for (i = 0; i < INV_SIZE; i++) {
        printf("Слот %d: [%d] - %s\n", i, counts[i], item_names[ids[i]]);
    }
}

// Кладём предмет в первый пустой слот.
int collect_item(Player* player, int item_id)
{
    for (int slot = 0; slot < INV_SIZE; slot++) {
        if (player->counts[slot] == 0) {
            player->counts[slot] = 1;
            player->ids[slot] = item_id;
            return 1;
        }
    }
    return 0;
}

void add_item(int* counts, int* ids)
{
    int slot, item;

    if (!read_int("Введите индекс слота: ", 0, INV_SIZE - 1, &slot) ||
        !read_int("Введите ID предмета: ", 0, MAX_ITEMS - 1, &item)) return;
    if (counts[slot] == INT_MAX) {
        printf("Слот переполнен.\n");
        return;
    }

    if (slot >= 0 && slot < INV_SIZE && item >= 0 && item < MAX_ITEMS) {
        counts[slot] = counts[slot] + 1;
        ids[slot] = item;
    }
    else {
        printf("Введен неверный индекс или ID\n");
    }
}

void drop_item(int* counts, int* ids)
{
    int slot;

    if (!read_int("Введите индекс слота с которого хотите выбросить предметы: ",
        0, INV_SIZE - 1, &slot)) return;

    if (slot >= 0 && slot < INV_SIZE) {
        counts[slot] = 0;
        ids[slot] = 0;
    }
    else {
        printf("Введен неверный индекс слота!\n");
    }
}

int count_item(const int* ids, int item_id)
{
    int i, total = 0;

    for (i = 0; i < INV_SIZE; i++) {
        if (ids[i] == item_id) {
            total++;
        }
    }
    return total;
}

const char* plural_raz(int n)
{
    int n10 = n % 10;
    int n100 = n % 100;
    if (n100 >= 11 && n100 <= 14) return "раз";
    if (n10 == 1) return "раз";
    if (n10 >= 2 && n10 <= 4) return "раза";
    return "раз";
}

void show_most_common(const int* ids, const char item_names[][MAX_NAME_LEN])
{
    int item;
    int best_item = 0;
    int best_count = 0;

    for (item = 1; item < MAX_ITEMS; item++) {
        int c = count_item(ids, item);
        if (best_count < c) {
            best_count = c;
            best_item = item;
        }
    }

    if (best_count == 0) {
        printf("В инвентаре нет предметов.\n");
        return;
    }

    printf("Самый частовстречаемый предмет: %s (ID %d), он встречается %d %s.\n",
        item_names[best_item], best_item, best_count, plural_raz(best_count));
}

void find_item(const int* counts, const char item_names[][MAX_NAME_LEN], const int* ids)
{
    char search[MAX_NAME_LEN];
    int id = -1;
    int i;
    int found_slot = 0;
    if (!read_text("Введите название предмета для поиска: ", search, sizeof(search))) return;

    for (i = 0; i < MAX_ITEMS; i++) {
        if (strcmp(item_names[i], search) == 0) {
            id = i;
            break;
        }
    }

    if (id == -1) {
        printf("Предмет '%s' не найден в каталоге.\n", search);
        return;
    }

    if (id == 0) {
        printf("'%s' — это пустой слот, а не предмет.\n", search);
        return;
    }

    printf("ID предмета '%s': %d\n", search, id);
    printf("Слоты с этим предметом:\n");
    for (i = 0; i < INV_SIZE; i++) {
        if (ids[i] == id && counts[i] > 0) {
            printf("  Слот %d: %d шт.\n", i, counts[i]);
            found_slot = 1;
        }
    }
    if (!found_slot) {
        printf("  В инвентаре этого предмета нет.\n");
    }
}
