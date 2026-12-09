#ifndef SAVE_H
#define SAVE_H

#include "player.h"
#include "utils.h"

#define SAVE_PATH "save.txt"

int save_player(const char* path, const Player* player, const GameClock* clock);
void load_player(const char* path, Player** current, GameClock* clock);

#endif
