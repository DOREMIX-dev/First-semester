#include "map.h"
#include "entity.h"
#include "utils.h"
#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

#define MAP_MIN_SIZE 5
#define MAP_MAX_SIZE 30
#define OBSTACLE_PERCENT 20
#define PERCENT_TOTAL 100
#define TILE_WALL '#'
#define TILE_FLOOR '.'
#define TILE_UP 'U'
#define TILE_DOWN 'D'
#define TILE_HERO '@'
#define TILE_UNKNOWN '?'
#define VISIBILITY_RADIUS 4

typedef struct Map {
    char** cells;
    int width;
    int height;
    int depth;
    time_t entered_at;
    // Храним здесь объекты этажа.
    Entity* entities;
    size_t entity_count;
} Map;

// Храним итоги похода и последнее событие.
typedef struct Trip {
    size_t resources;
    size_t monsters;
    char event[EVENT_SIZE];
} Trip;

typedef enum TripState {
    IN_PROGRESS, RETURNED_HOME, EVACUATED, INTERRUPTED
} TripState;

static void clear_cells(Map* dungeon)
{
    int y;
    if (dungeon->cells) {
        for (y = 0; y < dungeon->height; y++) free(dungeon->cells[y]);
        free(dungeon->cells);
    }
    dungeon->cells = NULL;
    dungeon->width = 0;
    dungeon->height = 0;
}

static void destroy_map(Map* map)
{
    // При удалении карты освобождаем и её объекты.
    destroy_entities(map->entities);
    clear_cells(map);
    printf("Память структуры по адресу %p освобождена\n", (void*)map);
    free(map);
}

int allocate_map(Map* dungeon, int width, int height)
{
    int y;
    if (dungeon->cells || width < MAP_MIN_SIZE || width > MAP_MAX_SIZE ||
        height < MAP_MIN_SIZE || height > MAP_MAX_SIZE) return 0;
    dungeon->width = width;
    dungeon->height = height;
    dungeon->cells = calloc((size_t)height, sizeof(*dungeon->cells));
    if (!dungeon->cells) {
        clear_cells(dungeon);
        return 0;
    }
    for (y = 0; y < height; y++) {
        dungeon->cells[y] = malloc((size_t)width * sizeof(*dungeon->cells[y]));
        if (!dungeon->cells[y]) {
            clear_cells(dungeon);
            return 0;
        }
    }
    return 1;
}

int random_between(int minimum, int maximum)
{
    return minimum + rand() % (maximum - minimum + 1);
}

/* Проход от старта до D: сначала по горизонтали, затем по вертикали. */
int is_stair_path(int x, int y, int start_x, int start_y, int down_x, int down_y)
{
    int min_x = start_x < down_x ? start_x : down_x;
    int max_x = start_x > down_x ? start_x : down_x;
    int min_y = start_y < down_y ? start_y : down_y;
    int max_y = start_y > down_y ? start_y : down_y;
    return (y == start_y && x >= min_x && x <= max_x) ||
        (x == down_x && y >= min_y && y <= max_y);
}

int generate_map(Map* dungeon, Player* player)
{
    int x, y, down_x, down_y, up_x;
    int candidates = 0;
    int obstacles;
    int width = random_between(MAP_MIN_SIZE, MAP_MAX_SIZE);
    int height = random_between(MAP_MIN_SIZE, MAP_MAX_SIZE);
    if (!allocate_map(dungeon, width, height)) return 0;
    player->x = random_between(1, width - 2);
    player->y = random_between(1, height - 2);
    up_x = player->x == width - 2 ? player->x - 1 : player->x + 1;
    do {
        down_x = random_between(1, width - 2);
        down_y = random_between(1, height - 2);
    } while ((down_x == player->x && down_y == player->y) ||
        (down_x == up_x && down_y == player->y));

    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            dungeon->cells[y][x] = (x == 0 || y == 0 || x == width - 1 || y == height - 1)
                ? TILE_WALL : TILE_FLOOR;
        }
    }
    dungeon->cells[player->y][up_x] = TILE_UP;
    dungeon->cells[down_y][down_x] = TILE_DOWN;
    for (y = 1; y < height - 1; y++) {
        for (x = 1; x < width - 1; x++) {
            if (dungeon->cells[y][x] == TILE_FLOOR &&
                !is_stair_path(x, y, player->x, player->y, down_x, down_y)) candidates++;
        }
    }
    obstacles = ((width - 2) * (height - 2) * OBSTACLE_PERCENT + PERCENT_TOTAL - 1) / PERCENT_TOTAL;
    // Выделяем память под объекты этажа.
    if (obstacles > candidates) obstacles = candidates;
    if (obstacles > 0) {
        dungeon->entities = allocate_entities((size_t)obstacles);
        if (!dungeon->entities) return 0;
    }
    /* Выбор без повторений: число препятствий не зависит от удачи в цикле. */
    for (y = 1; y < height - 1; y++) {
        for (x = 1; x < width - 1; x++) {
            if (dungeon->cells[y][x] != TILE_FLOOR ||
                is_stair_path(x, y, player->x, player->y, down_x, down_y)) continue;
            if (random_between(1, candidates) <= obstacles) {
                // Выбираем случайный объект и добавляем его в массив.
                EntityType type = (EntityType)random_between(ENT_TREE, ENT_MONSTER);
                dungeon->entities[dungeon->entity_count++] = make_entity(type, x, y, dungeon->depth);
                obstacles--;
            }
            candidates--;
        }
    }
    return 1;
}

/* Туман скрывает только изображение, сами клетки карты не меняются. */
char visible_tile(const Map* dungeon, const Player* player, int x, int y)
{
    int dx = x - player->x;
    int dy = y - player->y;
    if (dx * dx + dy * dy > VISIBILITY_RADIUS * VISIBILITY_RADIUS) return TILE_UNKNOWN;
    if (dx == 0 && dy == 0) return TILE_HERO;
    Entity* entity = find_entity_at(dungeon->entities, dungeon->entity_count, x, y);
    // Показываем значок объекта на карте.
    if (entity) return entity->symbol;
    return dungeon->cells[y][x];
}

void print_map(const Map* dungeon, const Player* player)
{
    int x, y;
    printf("\nГлубина: %d | Размер: %dx%d\n", dungeon->depth, dungeon->width, dungeon->height);
    for (y = 0; y < dungeon->height; y++) {
        for (x = 0; x < dungeon->width; x++) {
            putchar(visible_tile(dungeon, player, x, y));
        }
        putchar('\n');
    }
}

int can_walk(const Map* dungeon, int x, int y)
{
    char tile;
    if (x < 0 || y < 0 || x >= dungeon->width || y >= dungeon->height) return 0;
    // На занятую клетку пройти нельзя.
    if (find_entity_at(dungeon->entities, dungeon->entity_count, x, y)) return 0;
    tile = dungeon->cells[y][x];
    return tile == TILE_FLOOR || tile == TILE_UP || tile == TILE_DOWN;
}

#define STEP_COST 1
// Столько выносливости тратим на действие.
#define INTERACTION_COST 2
#define FLOOR_COST 5
#define FLOOR_REWARD 10
#define GOLD_LOSS_DIVISOR 2

static void spend_stamina(Player* player, int cost)
{
    player->stamina = player->stamina > cost ? player->stamina - cost : 0;
}

static int evacuate_if_needed(Player* player, const GameClock* clock)
{
    if (player->hp > 0 && player->stamina > 0 && clock->hour != BEDTIME_HOUR) return 0;
    int fee = player->gold / GOLD_LOSS_DIVISOR;
    player->gold -= fee;
    printf("Герой потерял сознание. Спасатели доставили его домой за %d золотых.\n", fee);
    return 1;
}

// Замеряем этаж только при успешном спуске.
static void enter_floor(Map* next, const Map* previous, Stats* stats)
{
    next->entered_at = time(NULL);
    if (next->depth > stats->deepest_floor) stats->deepest_floor = next->depth;
    if (previous && previous->entered_at != (time_t)-1 &&
        next->entered_at != (time_t)-1 && next->entered_at >= previous->entered_at) {
        intmax_t seconds = elapsed_seconds(previous->entered_at, next->entered_at);
        if (stats->best_floor_seconds < 0 || seconds < stats->best_floor_seconds)
            stats->best_floor_seconds = seconds;
    }
}

static int next_floor(Map** map, Player* player, GameClock* clock, char event[EVENT_SIZE])
{
    if ((*map)->depth == INT_MAX) return 0;
    Map* next = calloc(1, sizeof(*next));
    if (!next) {
        puts("Не удалось выделить память для нового этажа.");
        return 0;
    }
    next->depth = (*map)->depth + 1;
    if (!generate_map(next, player) || !advance_clock(clock, 1)) {
        destroy_map(next);
        return 0;
    }

    enter_floor(next, *map, &player->stats);
    destroy_map(*map);
    *map = next;
    // На новом этаже щит снова готов.
    player->shield = SHIELD_READY;
    spend_stamina(player, FLOOR_COST);
    int available = INT_MAX - player->gold;
    int reward = next->depth > available / FLOOR_REWARD ? available : FLOOR_REWARD * next->depth;
    player->gold += reward;
    snprintf(event, EVENT_SIZE, "Вы спустились на следующий этаж и получили %d золотых.", reward);
    return 1;
}

typedef enum Direction {
    UP = 'W', LEFT = 'A', DOWN = 'S', RIGHT = 'D', QUIT = 'Q'
} Direction;

static int read_direction(Direction* direction)
{
    char text[INPUT_SIZE];
    for (;;) {
        if (!read_text("W/A/S/D — движение, Q — домой с лестницы U: ", text, sizeof(text))) return 0;
        if (text[1] == '\0') {
            int command = toupper((unsigned char)text[0]);
            if (command == UP || command == LEFT || command == DOWN || command == RIGHT || command == QUIT) {
                *direction = (Direction)command;
                return 1;
            }
        }
        puts("Введите одну команду W, A, S, D или Q и нажмите Enter.");
    }
}

// Делаем шаг и записываем его результат.
static void take_step(Player* player, int x, int y, int cost, char event[EVENT_SIZE])
{
    int hp_before = player->hp;
    ShieldState previous_shield = player->shield;
    if (player->stats.steps < UINTMAX_MAX) player->stats.steps++;
    player->x = x;
    player->y = y;
    spend_stamina(player, apply_step_effect(player, cost));
    if (player->hp < hp_before) {
        snprintf(event, EVENT_SIZE, "Герой потерял %d HP от отравления.%s",
            hp_before - player->hp, previous_shield != player->shield ? " Магический щит активирован!" : "");
    } else {
        snprintf(event, EVENT_SIZE, "Герой сделал шаг.");
    }
}

static int move_hero(Map** map, Player* player, GameClock* clock, Direction direction,
    const char item_names[][MAX_NAME_LEN], Trip* trip)
{
    int x = player->x + (direction == RIGHT) - (direction == LEFT);
    int y = player->y + (direction == DOWN) - (direction == UP);
    Entity* entity = find_entity_at((*map)->entities, (*map)->entity_count, x, y);
    // Добываем ресурс, оставаясь на своей клетке.
    if (entity && (entity->type == ENT_TREE || entity->type == ENT_ROCK)) {
        spend_stamina(player, INTERACTION_COST);
        harvest_resource(entity, player, item_names, trip->event);
        if (!entity->is_alive) trip->resources++;
        return 1;
    }
    // Шагаем на клетку и подбираем аптечку.
    if (entity && entity->type == ENT_HEAL) {
        take_step(player, x, y, INTERACTION_COST, trip->event);
        if (player->hp > 0 && player->stamina > 0) use_healing_item(entity, player, trip->event);
        return 1;
    }
    // Тратим выносливость и обмениваемся ударами.
    if (entity && entity->type == ENT_MONSTER) {
        spend_stamina(player, INTERACTION_COST);
        fight_monster(entity, player, item_names, trip->event);
        if (!entity->is_alive) trip->monsters++;
        return 1;
    }
    if (!can_walk(*map, x, y)) {
        snprintf(trip->event, sizeof(trip->event), "Проход закрыт стеной или препятствием.");
        return 1;
    }

    take_step(player, x, y, STEP_COST, trip->event);
    if (player->hp == 0 || player->stamina == 0) return 1;
    if ((*map)->cells[y][x] != TILE_DOWN) return 1;
    return next_floor(map, player, clock, trip->event);
}

// Обрабатываем команду героя.
static TripState update_trip(Map** map, Player* player, GameClock* clock, Direction direction,
    const char item_names[][MAX_NAME_LEN], Trip* trip)
{
    if (direction == QUIT) {
        if ((*map)->cells[player->y][player->x] == TILE_UP) return RETURNED_HOME;
        snprintf(trip->event, sizeof(trip->event), "Вернуться домой можно только с лестницы U.");
        return IN_PROGRESS;
    }
    if (!move_hero(map, player, clock, direction, item_names, trip)) return INTERRUPTED;
    return evacuate_if_needed(player, clock) ? EVACUATED : IN_PROGRESS;
}

// Показываем карту, состояние героя и последнее событие.
static void render_trip(const Map* map, const Player* player, const GameClock* clock, const Trip* trip)
{
    const char* term = getenv("TERM");
#ifdef _WIN32
    int terminal = _isatty(_fileno(stdout));
#else
    int terminal = isatty(STDOUT_FILENO);
#endif
    if (terminal && term && strcmp(term, "dumb") != 0) fputs("\033[2J\033[H", stdout);
    puts("Подземелье: @ — герой, # — стена, T — дерево, R — камень, + — аптечка, M — монстр, U — домой, D — вниз.");
    print_map(map, player);
    printf("HP: %d/%d | Выносливость: %d/%d | Золото: %d | Этаж: %d | Время: %02d:00\n",
        player->hp, player->max_hp, player->stamina, player->max_stamina,
        player->gold, map->depth, clock->hour);
    print_status(player);
    if (player->shield == SHIELD_ACTIVE) puts("Магический щит активен.");
    printf("Последнее событие: %s\n", trip->event);
}

// Записываем итоги похода в дневник.
static void write_trip_report(const Player* player, const GameClock* clock, const Map* map,
    const Trip* trip, TripState state)
{
    FILE* diary = fopen("diary.txt", "a");
    if (!diary) {
        puts("Не удалось открыть diary.txt для отчёта о походе.");
        return;
    }
    int written = fprintf(diary, "%s | Поход завершён: день %d, этаж %d. Ресурсов добыто: %zu. Монстров побеждено: %zu. %s\n",
        player->name, clock->day, map->depth, trip->resources, trip->monsters,
        state == EVACUATED ? "Эвакуация." : "Возвращение домой.");
    if (fclose(diary) != 0 || written < 0) puts("Не удалось сохранить отчёт о походе в diary.txt.");
}

void adventure(Player* player, GameClock* clock, const char item_names[][MAX_NAME_LEN])
{
    if (player->hp == 0 || player->stamina == 0 || clock->hour == BEDTIME_HOUR) {
        puts("Перед приключением нужно отдохнуть.");
        return;
    }
    Map* map = calloc(1, sizeof(*map));
    if (!map) {
        puts("Не удалось выделить память для карты.");
        return;
    }
    map->depth = 1;
    if (!generate_map(map, player)) {
        puts("Не удалось выделить память для клеток карты.");
        destroy_map(map);
        return;
    }
    // На новом этаже щит снова готов.
    player->shield = SHIELD_READY;
    enter_floor(map, NULL, &player->stats);
    Trip trip = {.event = "Поход начался."};
    TripState state = IN_PROGRESS;
    // Показываем карту, читаем команду и выполняем её.
    while (state == IN_PROGRESS) {
        Direction direction;
        render_trip(map, player, clock, &trip);
        if (!read_direction(&direction)) break;
        state = update_trip(&map, player, clock, direction, item_names, &trip);
    }
    if (state == RETURNED_HOME) puts("Вы вернулись домой.");
    if (state == EVACUATED) printf("Последнее событие: %s\n", trip.event);
    if (state == RETURNED_HOME || state == EVACUATED) {
        write_trip_report(player, clock, map, &trip, state);
    }
    destroy_map(map);
    player->x = player->y = 0;
    if (state == EVACUATED) {
        // После обморока герой просыпается утром с полными силами.
        sleep_until_morning(clock);
        player->hp = player->max_hp;
        player->stamina = player->max_stamina;
    }
}
