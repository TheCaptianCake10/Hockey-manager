#include "season.h"
#include "database.h"
#include "game_sim.h"
#include "team.h"
#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* NHL season runs ~186 days (Oct 10 – April 18 approx) */
#define SEASON_START_DAY  1
#define SEASON_END_DAY    186

/* ── Simple date calculation ─────────────────────────── */
int season_day_to_date(int day, int year, char *buf, int buflen) {
    /* Start: Oct 10 */
    static const int month_days[] = {31,31,28,31,30,31,30,31,31,30,31,30,31};
    static const char *month_names[] = {"","Jan","Feb","Mar","Apr","May","Jun",
                                        "Jul","Aug","Sep","Oct","Nov","Dec"};
    int month = 10, mday = 10;
    int remaining = day - 1;
    while (remaining > 0) {
        int md = month_days[month];
        if (remaining < md - mday + 1) { mday += remaining; remaining = 0; }
        else { remaining -= (md - mday + 1); mday = 1; month++; if (month > 12) { month = 1; year++; } }
    }
    snprintf(buf, buflen, "%s %d, %d", month_names[month], mday, year);
    return 1;
}

/* ── Generate a round-robin schedule ─────────────────── */
void season_generate_schedule(GameState *gs, int league_id) {
    Season *s = &gs->season;
    s->season_year  = gs->year;
    s->league_id    = league_id;
    s->num_games    = 0;
    s->current_day  = 1;
    s->playoffs_started = 0;
    s->season_over      = 0;
    s->champion_id      = -1;

    /* Collect teams in this league */
    League *lg = NULL;
    for (int i = 0; i < gs->num_leagues; i++)
        if (gs->leagues[i].id == league_id) { lg = &gs->leagues[i]; break; }
    if (!lg || lg->num_teams < 2) return;

    int teams[32]; int n = lg->num_teams;
    for (int i = 0; i < n; i++) teams[i] = lg->team_ids[i];

    /* Each team plays 82 games: home+away against division opponents more,
       less against non-division. Simplified: just round-robin with repetitions. */

    /* Round-robin: each pair plays 2 games (home/away) per round
       We'll do enough rounds to reach ~82 games per team */
    int total_rounds = 0;
    {
        /* Pairs: n*(n-1)/2 pairs per round, each team plays n-1 per round */
        /* We want ~82 games per team, so rounds = 82/(n-1) rounds */
        int pairs_per_round = n * (n-1) / 2;
        (void)pairs_per_round;
        total_rounds = 82 / (n-1);
        if (total_rounds < 1) total_rounds = 1;
    }

    /* Day spread: spread games across SEASON_END_DAY days */
    /* Each day can have multiple games */
    int day_spread = SEASON_END_DAY - 4; /* leave last 4 days */
    int day = 1;

    for (int round = 0; round < total_rounds && s->num_games < MAX_SCHEDULE-10; round++) {
        /* Shuffle teams for variety */
        for (int i = n-1; i > 0; i--) {
            int j = rand() % (i+1);
            int tmp = teams[i]; teams[i] = teams[j]; teams[j] = tmp;
        }
        for (int i = 0; i < n && s->num_games < MAX_SCHEDULE-2; i++) {
            for (int j = i+1; j < n && s->num_games < MAX_SCHEDULE-1; j++) {
                ScheduleGame *g = &s->games[s->num_games++];
                g->home_id = teams[i]; g->away_id = teams[j];
                g->home_score = g->away_score = 0;
                g->played = 0; g->overtime = 0; g->shootout = 0;
                g->day = day;

                /* Alternate home/away in second half of rounds */
                if (round >= total_rounds / 2) {
                    int tmp = g->home_id; g->home_id = g->away_id; g->away_id = tmp;
                }

                day += day_spread / (total_rounds * n * (n-1) / 2 + 1);
                if (day > day_spread) day = 1 + rand() % (day_spread/2);
            }
        }
    }

    /* Sort by day */
    for (int i = 1; i < s->num_games; i++) {
        ScheduleGame key = s->games[i]; int j = i-1;
        while (j >= 0 && s->games[j].day > key.day) { s->games[j+1] = s->games[j]; j--; }
        s->games[j+1] = key;
    }

    /* Fix day numbering to spread evenly */
    for (int i = 0; i < s->num_games; i++) {
        s->games[i].day = 1 + (i * day_spread) / s->num_games;
    }

    s->regular_season_days = SEASON_END_DAY;
}

/* ── Show upcoming schedule for a team ──────────────── */
void season_show_schedule(const GameState *gs, int team_id, int days_ahead) {
    const Season *s = &gs->season;
    Team *pt = db_get_team((GameState*)gs, team_id);
    if (!pt) return;

    ui_header("SCHEDULE");
    printf("  Upcoming games for " COL_BWHITE "%s %s" COL_RESET ":\n\n",
        pt->city, pt->name);
    printf("  %-14s  %-6s  %-25s  %-6s  %s\n","DATE","","OPPONENT","","RESULT");
    ui_separator();

    int shown = 0;
    for (int i = 0; i < s->num_games && shown < 20; i++) {
        const ScheduleGame *g = &s->games[i];
        if (g->home_id != team_id && g->away_id != team_id) continue;
        if (g->day < s->current_day - 3) continue;
        if (g->day > s->current_day + days_ahead) continue;

        int is_home  = (g->home_id == team_id);
        int opp_id   = is_home ? g->away_id : g->home_id;
        Team *opp    = db_get_team((GameState*)gs, opp_id);
        char date[32];
        season_day_to_date(g->day, gs->year, date, sizeof(date));

        printf("  %-14s  %-6s  %-25s",
            date,
            is_home ? "HOME" : "AWAY",
            opp ? opp->name : "???");

        if (g->played) {
            int our_score = is_home ? g->home_score : g->away_score;
            int opp_score = is_home ? g->away_score : g->home_score;
            const char *result = (our_score > opp_score) ? COL_GREEN "W" : COL_RED "L";
            printf("  %s%d-%d" COL_RESET "%s\n",
                result, our_score, opp_score,
                g->shootout ? "(SO)" : g->overtime ? "(OT)" : "");
        } else {
            printf("  %s\n", g->day == s->current_day ? COL_YELLOW "TODAY" COL_RESET : "");
        }
        shown++;
    }
    printf("\n");
}

/* ── Simulate all games on current day ───────────────── */
static void sim_day(GameState *gs) {
    Season *s = &gs->season;
    for (int i = 0; i < s->num_games; i++) {
        ScheduleGame *g = &s->games[i];
        if (g->day != s->current_day || g->played) continue;

        /* Skip player's game (handled separately) */
        if (g->home_id == gs->player_team_id || g->away_id == gs->player_team_id)
            continue;

        GameResult result;
        game_simulate(gs, g->home_id, g->away_id, &result, 0);
        game_apply_result(gs, &result);

        g->home_score = result.home_score;
        g->away_score = result.away_score;
        g->overtime   = result.overtime;
        g->shootout   = result.shootout;
        g->played     = 1;
    }
}

void season_advance_day(GameState *gs) {
    sim_day(gs);
    gs->season.current_day++;

    /* Update injury day counters (already done in game_apply_result, but for rest days) */
    for (int i = 0; i < gs->num_players; i++) {
        Player *pl = &gs->players[i];
        if (pl->injury == INJ_HEALTHY || pl->injury == INJ_SEASON) continue;
        if (pl->injury_days > 0) pl->injury_days--;
        if (pl->injury_days == 0) pl->injury = INJ_HEALTHY;
    }

    if (gs->season.current_day > gs->season.regular_season_days)
        gs->season.season_over = 1;
}

ScheduleGame *season_next_player_game(GameState *gs) {
    Season *s = &gs->season;
    for (int i = 0; i < s->num_games; i++) {
        ScheduleGame *g = &s->games[i];
        if (!g->played && (g->home_id == gs->player_team_id || g->away_id == gs->player_team_id))
            return g;
    }
    return NULL;
}

void season_simulate_to_next_player_game(GameState *gs) {
    Season *s = &gs->season;
    ScheduleGame *next = season_next_player_game(gs);
    if (!next) {
        printf(COL_YELLOW "  No more games this season.\n" COL_RESET);
        return;
    }
    int target = next->day;
    while (s->current_day < target) {
        sim_day(gs);
        s->current_day++;
    }
    printf(COL_GREEN "  Simulated to day %d.\n" COL_RESET, target);
}

void season_simulate_week(GameState *gs) {
    Season *s = &gs->season;
    int end = s->current_day + 7;
    if (end > s->regular_season_days) end = s->regular_season_days;
    while (s->current_day <= end) {
        sim_day(gs);
        s->current_day++;
    }
    printf(COL_GREEN "  Simulated 1 week.\n" COL_RESET);
}

void season_simulate_rest_of_season(GameState *gs) {
    Season *s = &gs->season;
    while (s->current_day <= s->regular_season_days) {
        sim_day(gs);
        s->current_day++;
    }
    s->season_over = 1;
    printf(COL_GREEN "  Regular season complete!\n" COL_RESET);
}
