#ifndef ENTITY_H
#define ENTITY_H

#include <stddef.h>
#include "player.h"

// Столько места отводим под текст события.
#define EVENT_SIZE 256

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
void harvest_resource(Entity* entity, Player* player, const char item_names[][MAX_NAME_LEN],
    char event[EVENT_SIZE]);
void use_healing_item(Entity* entity, Player* player, char event[EVENT_SIZE]);
void fight_monster(Entity* entity, Player* player, const char item_names[][MAX_NAME_LEN],
    char event[EVENT_SIZE]);

#endif
