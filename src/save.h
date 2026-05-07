#ifndef SAVE_H
#define SAVE_H

#include "types.h"

int  save_game(const GameState *gs, const char *filename);
int  load_game(GameState *gs, const char *filename);
void save_list_files(void);

#endif /* SAVE_H */
