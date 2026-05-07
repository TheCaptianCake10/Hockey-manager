#ifndef TEAM_H
#define TEAM_H

#include "types.h"

/* Roster management */
int  team_add_player(GameState *gs, int team_id, int player_id);
int  team_remove_player(GameState *gs, int team_id, int player_id);

/* Signing / releasing */
int  team_sign_free_agent(GameState *gs, int team_id, int player_id,
                          int salary_k, int years);
void team_release_player(GameState *gs, int team_id, int player_id);
int  team_can_afford(const GameState *gs, int team_id, int salary_k);

/* Roster/finance display */
void team_show_roster(GameState *gs, int team_id);
void team_show_finances(const GameState *gs, int team_id);

/* Trade */
int  team_trade_player(GameState *gs, int from_team, int to_team, int player_id);

/* Contract renewals */
void team_expire_contracts(GameState *gs);

/* Update team standings points */
void team_update_points(Team *t);

#endif /* TEAM_H */
