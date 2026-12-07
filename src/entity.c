#include "entity.h"
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

// Характеристики объектов на первом этаже.
#define TREE_DURABILITY 10
#define ROCK_DURABILITY 15
#define MONSTER_HP 12
#define MONSTER_ATTACK 5
#define MONSTER_DEFENSE 2
#define DEPTH_STAT_PERCENT 50
#define PERCENT_TOTAL 100
#define WOOD_ITEM_ID 1
#define STONE_ITEM_ID 2
#define BAD_APPLE_ITEM_ID 10
#define NO_ITEM_ID 0
#define HEALING_HP 20
#define HEALING_STAMINA 10
#define DEFENSE_DIVISOR 2
#define MIN_DAMAGE 1
#define MONSTER_GOLD 10
#define TROPHY_CHANCE_PERCENT 30

// На глубоких этажах характеристики выше.
static int scaled_stat(int base, int depth)
{
    long long multiplier = PERCENT_TOTAL + (long long)(depth - 1) * DEPTH_STAT_PERCENT;
    long long result = base * multiplier / PERCENT_TOTAL;
    return result > INT_MAX ? INT_MAX : (int)result;
}

// Задаём значок и характеристики объекта.
Entity make_entity(EntityType type, int x, int y, int depth)
{
    Entity entity = {.type = type, .x = x, .y = y, .is_alive = 1};
    switch (type) {
    case ENT_TREE:
        entity.symbol = 'T';
        entity.max_hp = scaled_stat(TREE_DURABILITY, depth);
        entity.drop_item_id = WOOD_ITEM_ID;
        break;
    case ENT_ROCK:
        entity.symbol = 'R';
        entity.max_hp = scaled_stat(ROCK_DURABILITY, depth);
        entity.drop_item_id = STONE_ITEM_ID;
        break;
    case ENT_HEAL:
        entity.symbol = '+';
        entity.max_hp = 1;
        entity.drop_item_id = NO_ITEM_ID;
        break;
    case ENT_MONSTER:
        entity.symbol = 'M';
        entity.max_hp = scaled_stat(MONSTER_HP, depth);
        entity.attack = scaled_stat(MONSTER_ATTACK, depth);
        entity.defense = scaled_stat(MONSTER_DEFENSE, depth);
        entity.drop_item_id = BAD_APPLE_ITEM_ID;
        break;
    }
    entity.hp = entity.max_hp;
    return entity;
}

// Выделяем память для объектов и обнуляем их поля.
Entity* allocate_entities(size_t count)
{
    if (count == 0 || count > SIZE_MAX / sizeof(Entity)) return NULL;
    Entity* entities = malloc(count * sizeof(*entities));
    if (!entities) return NULL;
    for (size_t i = 0; i < count; i++) entities[i] = (Entity){0};
    return entities;
}

// Ищем объект, который ещё есть на клетке.
Entity* find_entity_at(Entity* entities, size_t count, int x, int y)
{
    for (size_t i = 0; i < count; i++) {
        Entity* entity = &entities[i];
        if (entity->is_alive && entity->x == x && entity->y == y) return entity;
    }
    return NULL;
}

// Освобождаем память всех объектов этажа.
void destroy_entities(Entity* entities)
{
    if (!entities) return;
    printf("Память массива сущностей по адресу %p освобождена\n", (void*)entities);
    free(entities);
}

// Бьём по ресурсу и кладём добычу в рюкзак.
void harvest_resource(Entity* entity, Player* player, const char item_names[][MAX_NAME_LEN],
    char event[EVENT_SIZE])
{
    int damage = player->attack < entity->hp ? player->attack : entity->hp;
    entity->hp -= damage;
    if (entity->hp > 0) {
        snprintf(event, EVENT_SIZE, "Нанесено %d урона. Прочность ресурса: %d/%d.",
            damage, entity->hp, entity->max_hp);
        return;
    }

    entity->is_alive = 0;
    // Считаем только ресурсы, которые поместились в рюкзак.
    if (collect_item(player, entity->drop_item_id)) {
        if (player->stats.resources < UINTMAX_MAX) player->stats.resources++;
        snprintf(event, EVENT_SIZE, "Нанесено %d урона. Вы добыли ресурс: %s!",
            damage, item_names[entity->drop_item_id]);
    } else
        snprintf(event, EVENT_SIZE, "Нанесено %d урона. Ресурс уничтожен. Рюкзак полон!", damage);
}

// Аптечка пополняет здоровье и выносливость.
void use_healing_item(Entity* entity, Player* player, char event[EVENT_SIZE])
{
    int hp = player->max_hp - player->hp;
    int stamina = player->max_stamina - player->stamina;
    if (hp > HEALING_HP) hp = HEALING_HP;
    if (stamina > HEALING_STAMINA) stamina = HEALING_STAMINA;
    player->hp += hp;
    player->stamina += stamina;
    entity->is_alive = 0;
    if (player->stats.medkits < UINTMAX_MAX) player->stats.medkits++;
    snprintf(event, EVENT_SIZE, "Аптечка восстановила %d HP и %d выносливости.", hp, stamina);
}

// Из атаки вычитаем половину защиты. Минимальный урон — 1.
static int attack_damage(int attack, int defense)
{
    int damage = attack - defense / DEFENSE_DIVISOR;
    return damage < MIN_DAMAGE ? MIN_DAMAGE : damage;
}

// За победу даём золото и проверяем, выпал ли трофей.
static void reward_victory(Entity* entity, Player* player, const char item_names[][MAX_NAME_LEN],
    int damage, char event[EVENT_SIZE])
{
    entity->is_alive = 0;
    if (player->stats.monsters < UINTMAX_MAX) player->stats.monsters++;
    int available = INT_MAX - player->gold;
    int reward = available < MONSTER_GOLD ? available : MONSTER_GOLD;
    player->gold += reward;
    int length = snprintf(event, EVENT_SIZE, "Нанесено %d урона. Монстр побеждён. Получено %d золотых.",
        damage, reward);
    // Если выпал трофей, добавляем его название к сообщению.
    if (length < 0 || length >= EVENT_SIZE || rand() % PERCENT_TOTAL >= TROPHY_CHANCE_PERCENT) return;
    if (collect_item(player, entity->drop_item_id))
        snprintf(event + length, EVENT_SIZE - (size_t)length, " Трофей: %s!", item_names[entity->drop_item_id]);
    else
        snprintf(event + length, EVENT_SIZE - (size_t)length, " Рюкзак полон!");
}

// Герой бьёт первым. Если монстр выжил, он отвечает.
void fight_monster(Entity* entity, Player* player, const char item_names[][MAX_NAME_LEN],
    char event[EVENT_SIZE])
{
    int damage = attack_damage(player->attack, entity->defense);
    if (damage > entity->hp) damage = entity->hp;
    entity->hp -= damage;
    // Учитываем фактический урон в бою после защиты и ограничения по HP.
    if (damage > player->stats.max_damage_dealt) player->stats.max_damage_dealt = damage;
    if (entity->hp == 0) {
        reward_victory(entity, player, item_names, damage, event);
    // Щит блокирует один удар монстра.
    } else if (player->shield == SHIELD_ACTIVE) {
        player->shield = SHIELD_SPENT;
        snprintf(event, EVENT_SIZE, "Монстру нанесено %d урона. Магический щит поглотил ответный удар.", damage);
    } else {
        ShieldState previous_shield = player->shield;
        int lost = damage_player(player, attack_damage(entity->attack, player->defense));
        if (lost > player->stats.max_damage_taken) player->stats.max_damage_taken = lost;
        snprintf(event, EVENT_SIZE, "Монстру нанесено %d урона. Герой потерял %d HP.%s",
            damage, lost, previous_shield != player->shield ? " Магический щит активирован!" : "");
    }
}
