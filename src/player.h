#ifndef PLAYER_H
#define PLAYER_H

#include <stdint.h>
#include <time.h>

#define INV_SIZE 10
#define MAX_ITEMS 11
#define MAX_NAME_LEN 32
#define MAX_FARMER_NAME 33


typedef enum StatusEffect {
    HEALTHY, SPRAIN, POISON, VIGOR
} StatusEffect;

typedef struct Buff {
    StatusEffect type;
    int steps_left;
} Buff;

// Щит готов, включён или уже потрачен.
typedef enum ShieldState {
    SHIELD_READY, SHIELD_ACTIVE, SHIELD_SPENT
} ShieldState;

// Накопленные показатели героя; -1 означает, что рекорда этажа пока нет.
typedef struct Stats {
    uintmax_t steps, resources, medkits, monsters;
    int deepest_floor, max_damage_dealt, max_damage_taken;
    intmax_t best_floor_seconds, played_seconds;
} Stats;

typedef struct Player {
    char name[MAX_FARMER_NAME];
    int hp, max_hp;
    int stamina, max_stamina;
    int attack, defense;
    ShieldState shield;
    int gold;
    int x, y;
    Buff buff;
    Stats stats;
    time_t session_started;
    int counts[INV_SIZE];
    int ids[INV_SIZE];
} Player;

Player* create_player(Player* previous);
void destroy_player(Player* player);
void print_player(const Player* player);
intmax_t elapsed_seconds(time_t start, time_t end);
intmax_t played_seconds(const Player* player);
void print_stats(const Player* player);
void print_status(const Player* player);
int apply_step_effect(Player* player, int base_cost);
int damage_player(Player* player, int damage);
void show_inventory(const int* counts, const char item_names[][MAX_NAME_LEN], const int* ids);
void add_item(int* counts, int* ids);
int collect_item(Player* player, int item_id);
void drop_item(int* counts, int* ids);
int count_item(const int* ids, int item_id);
const char* plural_raz(int n);
void show_most_common(const int* ids, const char item_names[][MAX_NAME_LEN]);
void find_item(const int* counts, const char item_names[][MAX_NAME_LEN], const int* ids);

#endif
