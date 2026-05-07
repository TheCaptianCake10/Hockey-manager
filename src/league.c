#include "league.h"
#include "database.h"
#include "ui.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int league_get_conference_id(const GameState *gs, int team_id) {
    int div_id = league_get_division_id(gs, team_id);
    for (int i = 0; i < gs->num_divisions; i++)
        if (gs->divisions[i].id == div_id) return gs->divisions[i].conference_id;
    return -1;
}

int league_get_division_id(const GameState *gs, int team_id) {
    for (int i = 0; i < gs->num_teams; i++)
        if (gs->teams[i].id == team_id) return gs->teams[i].division_id;
    return -1;
}

const char *league_division_name(const GameState *gs, int division_id) {
    for (int i = 0; i < gs->num_divisions; i++)
        if (gs->divisions[i].id == division_id) return gs->divisions[i].name;
    return "Unknown";
}

const char *league_conference_name(const GameState *gs, int team_id) {
    int conf_id = league_get_conference_id(gs, team_id);
    for (int i = 0; i < gs->num_conferences; i++)
        if (gs->conferences[i].id == conf_id) return gs->conferences[i].name;
    return "Unknown";
}

static int cmp_by_points(const void *a, const void *b, void *ctx) {
    GameState *gs = (GameState *)ctx;
    Team *ta = db_get_team(gs, *(int *)a);
    Team *tb = db_get_team(gs, *(int *)b);
    if (!ta || !tb) return 0;
    if (tb->points != ta->points) return tb->points - ta->points;
    /* tiebreaker: regulation wins (wins - not counting OTL) */
    return tb->wins - ta->wins;
}

/* Portable qsort_r via wrapper */
static GameState *_sort_gs;
static int _sort_cmp(const void *a, const void *b) {
    return cmp_by_points(a, b, _sort_gs);
}

void league_division_standings(GameState *gs, int division_id,
                                int *out_ids, int *out_count) {
    *out_count = 0;
    for (int i = 0; i < gs->num_teams; i++)
        if (gs->teams[i].division_id == division_id)
            out_ids[(*out_count)++] = gs->teams[i].id;
    _sort_gs = gs;
    qsort(out_ids, *out_count, sizeof(int), _sort_cmp);
}

void league_conference_standings(GameState *gs, int conference_id,
                                  int *out_ids, int *out_count) {
    *out_count = 0;
    for (int i = 0; i < gs->num_teams; i++) {
        if (league_get_conference_id(gs, gs->teams[i].id) == conference_id)
            out_ids[(*out_count)++] = gs->teams[i].id;
    }
    _sort_gs = gs;
    qsort(out_ids, *out_count, sizeof(int), _sort_cmp);
}

void league_show_standings(GameState *gs, int league_id) {
    ui_header("LEAGUE STANDINGS");
    (void)league_id;

    /* Show by conference -> division */
    for (int ci = 0; ci < gs->num_conferences; ci++) {
        Conference *conf = &gs->conferences[ci];
        printf(COL_BWHITE "\n  %s Conference\n" COL_RESET, conf->name);

        for (int di = 0; di < gs->num_divisions; di++) {
            Division *div = &gs->divisions[di];
            if (div->conference_id != conf->id) continue;

            printf(COL_CYAN "\n  %s Division\n" COL_RESET, div->name);
            printf("  %-25s  W   L  OTL  PTS  GF  GA  DIFF\n","TEAM");
            ui_separator();

            int ids[16]; int count = 0;
            league_division_standings(gs, div->id, ids, &count);
            for (int r = 0; r < count; r++) {
                Team *t = db_get_team(gs, ids[r]);
                if (!t) continue;
                print_standings_row(t, r+1);
            }
        }
    }
    printf("\n");
}

void league_show_division_standings(GameState *gs, int division_id) {
    int ids[16]; int count = 0;
    league_division_standings(gs, division_id, ids, &count);
    const char *dname = league_division_name(gs, division_id);
    printf(COL_CYAN "\n  %s Division\n" COL_RESET, dname);
    printf("  %-25s  W   L  OTL  PTS  GF  GA  DIFF\n","TEAM");
    ui_separator();
    for (int r = 0; r < count; r++) {
        Team *t = db_get_team(gs, ids[r]);
        if (t) print_standings_row(t, r+1);
    }
    printf("\n");
}

void league_show_leaders(GameState *gs, int league_id) {
    (void)league_id;
    ui_header("STATISTICAL LEADERS");

    /* Top 10 scorers */
    int scorer_ids[MAX_PLAYERS]; int sc = 0;
    for (int i = 0; i < gs->num_players; i++) {
        Player *pl = &gs->players[i];
        if (pl->team_id == -999) continue;
        if (pl->position != POS_GOALIE && pl->team_id >= 0)
            scorer_ids[sc++] = pl->id;
    }
    /* Sort by points */
    _sort_gs = gs; /* reuse, sort differently */
    /* inline sort by points */
    for (int i = 1; i < sc; i++) {
        int key = scorer_ids[i], j = i-1;
        Player *kp = db_get_player(gs, key);
        while (j >= 0) {
            Player *jp = db_get_player(gs, scorer_ids[j]);
            int kpts = kp ? kp->goals + kp->assists : 0;
            int jpts = jp ? jp->goals + jp->assists : 0;
            if (jpts < kpts) { scorer_ids[j+1] = scorer_ids[j]; j--; }
            else break;
        }
        scorer_ids[j+1] = key;
    }

    printf(COL_CYAN "  Top Scorers\n" COL_RESET);
    printf("  %-3s  %-20s  %-4s  GP  G   A   PTS  +/-\n","POS","NAME","TEAM");
    ui_separator();
    int show = sc < 10 ? sc : 10;
    for (int i = 0; i < show; i++) {
        Player *pl = db_get_player(gs, scorer_ids[i]);
        if (!pl) continue;
        Team *t = db_get_team(gs, pl->team_id);
        printf("  %-3s  %-20s  %-4s  %2d  %2d  %2d  %3d  %+3d\n",
            pos_str(pl->position),
            pl->last_name,
            t ? t->abbrev : "FA",
            pl->gp, pl->goals, pl->assists, pl->goals+pl->assists, pl->plus_minus);
    }

    /* Top goalies */
    int goalie_ids[MAX_PLAYERS]; int gc = 0;
    for (int i = 0; i < gs->num_players; i++) {
        Player *pl = &gs->players[i];
        if (pl->position == POS_GOALIE && pl->team_id >= 0 && pl->g_gp >= 5)
            goalie_ids[gc++] = pl->id;
    }
    /* Sort by SV% */
    for (int i = 1; i < gc; i++) {
        int key = goalie_ids[i], j = i-1;
        Player *kp = db_get_player(gs, key);
        while (j >= 0) {
            Player *jp = db_get_player(gs, goalie_ids[j]);
            float ksv = kp ? kp->g_sv_pct : 0;
            float jsv = jp ? jp->g_sv_pct : 0;
            if (jsv < ksv) { goalie_ids[j+1] = goalie_ids[j]; j--; }
            else break;
        }
        goalie_ids[j+1] = key;
    }

    printf("\n" COL_CYAN "  Top Goalies\n" COL_RESET);
    printf("  %-20s  %-4s  GP  W   L   OTL  GAA   SV%%\n","NAME","TEAM");
    ui_separator();
    int gshow = gc < 10 ? gc : 10;
    for (int i = 0; i < gshow; i++) {
        Player *pl = db_get_player(gs, goalie_ids[i]);
        if (!pl) continue;
        Team *t = db_get_team(gs, pl->team_id);
        printf("  %-20s  %-4s  %2d  %2d  %2d  %3d  %.2f  .%03d\n",
            pl->last_name,
            t ? t->abbrev : "FA",
            pl->g_gp, pl->g_wins, pl->g_losses, pl->g_otl,
            pl->g_gaa, (int)(pl->g_sv_pct*1000));
    }
    printf("\n");
}
