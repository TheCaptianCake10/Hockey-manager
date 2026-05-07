#ifndef GAME_SIM_H
#define GAME_SIM_H

#include "types.h"

typedef struct {
    int period;        /* 1-3 or 4=OT */
    int minute;        /* 1-20 within period */
    int home_score;
    int away_score;
    char description[192];
} GameEvent;

typedef struct {
    int   home_id;
    int   away_id;
    int   home_score;
    int   away_score;
    int   overtime;
    int   shootout;
    int   home_shots;
    int   away_shots;
    int   home_hits;
    int   away_hits;
    int   home_pp_goals;
    int   away_pp_goals;
    int   home_pp_opp;
    int   away_pp_opp;
    GameEvent events[256];
    int   num_events;

    /* Top performers */
    int   home_star[3];  /* player IDs, best 3 stars */
    int   away_star[3];
} GameResult;

/* Simulate a complete game.
   verbose = 1 → print play-by-play to stdout
   verbose = 0 → silent (AI games)  */
void game_simulate(GameState *gs,
                   int home_id, int away_id,
                   GameResult *result,
                   int verbose);

/* Print full game summary */
void game_print_summary(const GameState *gs, const GameResult *r);

/* Apply game result to team records and player stats */
void game_apply_result(GameState *gs, const GameResult *r);

/* Get quality rating for a forward line (0-99) */
int game_line_quality(GameState *gs, const int slots[3]);
/* Get quality rating for a defense pair (0-99) */
int game_pair_quality(GameState *gs, const int slots[2]);
/* Get goalie rating */
int game_goalie_quality(GameState *gs, int goalie_id);

#endif /* GAME_SIM_H */
