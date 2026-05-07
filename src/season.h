#ifndef SEASON_H
#define SEASON_H

#include "types.h"
#include "game_sim.h"

void season_generate_schedule(GameState *gs, int league_id);
void season_show_schedule(const GameState *gs, int team_id, int days_ahead);
void season_advance_day(GameState *gs);
void season_simulate_to_next_player_game(GameState *gs);
void season_simulate_week(GameState *gs);
void season_simulate_rest_of_season(GameState *gs);
ScheduleGame *season_next_player_game(GameState *gs);
int  season_day_to_date(int day, int year, char *buf, int buflen);

#endif /* SEASON_H */
