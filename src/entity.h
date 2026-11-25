#ifndef ENTITY_H
#define ENTITY_H

#include <stddef.h>

// Виды объектов на карте.
typedef enum EntityType {
    ENT_TREE, ENT_ROCK, ENT_HEAL, ENT_MONSTER
} EntityType;

// Данные одного объекта на карте.
typedef struct Entity {
    EntityType type;
    char symbol;
    int x, y;
    int hp, max_hp;
    int attack, defense;
    int drop_item_id;
    int is_alive;
} Entity;

Entity make_entity(EntityType type, int x, int y, int depth);
Entity* allocate_entities(size_t count);
Entity* find_entity_at(Entity* entities, size_t count, int x, int y);
void destroy_entities(Entity* entities);

#endif
