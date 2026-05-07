#ifndef PLAYER_H
#define PLAYER_H

#include "types.h"

int  player_calc_overall(const Player *pl);
void player_update_overall(Player *pl);
void player_calc_goalie_stats(Player *pl);
void player_reset_season_stats(Player *pl);
void player_end_of_season_dev(Player *pl, int games_played);
void player_age_and_retire(GameState *gs, int *retired_ids, int *num_retired);
void player_generate_rookie(Player *pl, int id, Position pos, int potential);
void player_generate_fa_pool(GameState *gs);
void player_add_injury(Player *pl, int severity_roll);

#endif /* PLAYER_H */
