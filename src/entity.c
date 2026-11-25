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
#define MONSTER_DROP_ID 4
#define NO_ITEM_ID 0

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
        entity.drop_item_id = MONSTER_DROP_ID;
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
