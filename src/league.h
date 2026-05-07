#ifndef LEAGUE_H
#define LEAGUE_H

#include "types.h"

void league_show_standings(GameState *gs, int league_id);
void league_show_division_standings(GameState *gs, int division_id);
void league_show_leaders(GameState *gs, int league_id);
int  league_get_conference_id(const GameState *gs, int team_id);
int  league_get_division_id(const GameState *gs, int team_id);
const char *league_division_name(const GameState *gs, int division_id);
const char *league_conference_name(const GameState *gs, int team_id);

/* Returns array of team IDs sorted by points for a given division */
void league_division_standings(GameState *gs, int division_id,
                                int *out_ids, int *out_count);

/* All teams in league sorted by points (wildcard/conference) */
void league_conference_standings(GameState *gs, int conference_id,
                                  int *out_ids, int *out_count);

#endif /* LEAGUE_H */
