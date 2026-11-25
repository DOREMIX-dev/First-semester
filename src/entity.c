#include "entity.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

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
