#ifndef TACTICS_H
#define TACTICS_H

#include "types.h"

/* Returns shot multiplier for attacking team (vs base) */
float tactics_shot_mod_for(Tactic t);
/* Returns shot multiplier against (defensive factor) */
float tactics_shot_mod_against(Tactic t);
/* Scoring chance modifier */
float tactics_scoring_mod(Tactic t);
/* Physical/hits modifier */
float tactics_physical_mod(Tactic t);
/* Penalty draw modifier */
float tactics_penalty_mod(Tactic t);

void tactics_menu(GameState *gs, int team_id);
void tactics_show(int team_id, const GameState *gs);

#endif /* TACTICS_H */
