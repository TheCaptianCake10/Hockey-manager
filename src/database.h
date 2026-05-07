#ifndef DATABASE_H
#define DATABASE_H

#include "types.h"

int  db_load_all(GameState *gs, const char *data_dir);
void db_compute_all_overalls(GameState *gs);
void db_compute_cap_space(GameState *gs);
void db_build_free_agent_list(GameState *gs);

/* Lookup helpers */
Player *db_get_player(GameState *gs, int id);
Team   *db_get_team_by_abbrev(GameState *gs, const char *abbrev);
Team   *db_get_team(GameState *gs, int id);
int     db_find_division_id(GameState *gs, const char *name);
int     db_find_conference_id(GameState *gs, const char *name);

/* Runtime helpers */
void db_fill_short_rosters(GameState *gs);
void db_auto_set_lines(GameState *gs, int team_id);

#endif /* DATABASE_H */
