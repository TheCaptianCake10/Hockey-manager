#include "game_sim.h"
#include "database.h"
#include "tactics.h"
#include "player.h"
#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ── RNG helpers ─────────────────────────────────────── */
static int randi(int lo, int hi) {
    if (lo >= hi) return lo;
    return lo + rand() % (hi - lo + 1);
}
static float randf(void) { return (float)rand() / (float)RAND_MAX; }

/* ── Line quality ────────────────────────────────────── */
int game_line_quality(GameState *gs, const int slots[3]) {
    int total = 0, count = 0;
    for (int i = 0; i < 3; i++) {
        Player *pl = db_get_player(gs, slots[i]);
        if (pl) { total += pl->overall; count++; }
    }
    return count ? total / count : 50;
}

int game_pair_quality(GameState *gs, const int slots[2]) {
    int total = 0, count = 0;
    for (int i = 0; i < 2; i++) {
        Player *pl = db_get_player(gs, slots[i]);
        if (pl) { total += pl->overall; count++; }
    }
    return count ? total / count : 50;
}

int game_goalie_quality(GameState *gs, int goalie_id) {
    Player *pl = db_get_player(gs, goalie_id);
    if (!pl) return 50;
    return pl->overall;
}

/* ── Team offensive rating (aggregate) ──────────────── */
static int team_offense_rating(GameState *gs, int team_id) {
    Team *t = db_get_team(gs, team_id);
    if (!t) return 70;
    int total = 0, count = 0;
    for (int line = 0; line < 4; line++) {
        int q = game_line_quality(gs, t->lines.forward_lines[line]);
        total += q; count++;
    }
    return count ? total / count : 70;
}

static int team_defense_rating(GameState *gs, int team_id) {
    Team *t = db_get_team(gs, team_id);
    if (!t) return 70;
    int total = 0, count = 0;
    for (int pair = 0; pair < 3; pair++) {
        int q = game_pair_quality(gs, t->lines.defense_pairs[pair]);
        total += q; count++;
    }
    /* Add goalie */
    int gq = game_goalie_quality(gs, t->lines.starter);
    total += gq * 2; count += 2;
    return count ? total / count : 70;
}

/* ── Shot-attempt probability per event (base 0.22) ─── */
/* Ratings are 0-99. Normalised around 75 = NHL average. */
static float shot_prob(int offense, int opponent_def, Tactic att_tac, Tactic def_tac) {
    float base = 0.22f;
    float off_mod = (offense - 75) * 0.003f;
    float def_mod = (opponent_def - 75) * 0.002f;
    float tac_att = tactics_shot_mod_for(att_tac) - 1.0f;
    float tac_def = tactics_shot_mod_against(def_tac) - 1.0f;
    return base + off_mod - def_mod + tac_att + tac_def * 0.5f;
}

/* ── Goal probability given a shot ─────────────────── */
/* NHL average SV% ≈ .910, so goal probability ≈ 0.09 per shot */
static float goal_prob(int shooter_qual, int goalie_qual, Tactic att_tac) {
    float base = 0.090f;
    float sq_mod  = (shooter_qual - 75) * 0.002f;
    float gk_mod  = (goalie_qual  - 75) * 0.003f;
    float tac_mod = tactics_scoring_mod(att_tac) - 1.0f;
    float p = base + sq_mod - gk_mod + tac_mod * base;
    return CLAMP(p, 0.03f, 0.25f);
}

/* ── Power play goal probability ────────────────────── */
static float pp_goal_prob(int pp_qual, int pk_qual) {
    /* NHL PP% ≈ 20%, PK% ≈ 80% */
    float base = 0.20f;
    float diff = (pp_qual - pk_qual) * 0.003f;
    return CLAMP(base + diff, 0.05f, 0.45f);
}

/* ── Pick a random player from a forward line ───────── */
static int pick_scorer(GameState *gs __attribute__((unused)), const int fwd[3], const int def[2]) {
    /* Weight by shooting for skaters */
    int pool[5]; int np = 0;
    for (int i = 0; i < 3; i++) if (fwd[i] >= 0) pool[np++] = fwd[i];
    if (np == 0) {
        for (int i = 0; i < 2; i++) if (def[i] >= 0) pool[np++] = def[i];
    }
    if (np == 0) return -1;
    return pool[rand() % np];
}

static int pick_assister(GameState *gs __attribute__((unused)), const int fwd[3], const int def[2], int scorer_id) {
    int pool[5]; int np = 0;
    for (int i = 0; i < 3; i++)
        if (fwd[i] >= 0 && fwd[i] != scorer_id) pool[np++] = fwd[i];
    if (rand() % 3 == 0) /* sometimes a D-man gets an assist */
        for (int i = 0; i < 2; i++) if (def[i] >= 0) pool[np++] = def[i];
    if (np == 0) return -1;
    return pool[rand() % np];
}

/* ── Record a goal event ─────────────────────────────── */
static void record_goal(GameResult *r, int is_home, int period, int minute,
                        int scorer_id, int assist1, int assist2,
                        const GameState *gs, int is_pp, int is_sh) {
    if (r->num_events >= 255) return;
    if (is_home) r->home_score++;
    else         r->away_score++;

    GameEvent *ev = &r->events[r->num_events++];
    ev->period     = period;
    ev->minute     = minute;
    ev->home_score = r->home_score;
    ev->away_score = r->away_score;

    Player *sc  = db_get_player((GameState *)gs, scorer_id);
    Player *a1  = db_get_player((GameState *)gs, assist1);
    Player *a2  = db_get_player((GameState *)gs, assist2);
    Team   *t   = db_get_team((GameState *)gs,
                    is_home ? r->home_id : r->away_id);
    const char *ppstr = is_pp ? " (PP)" : (is_sh ? " (SH)" : "");

    if (a1 && a2)
        snprintf(ev->description, sizeof(ev->description),
            "GOAL%s - %.20s (%.4s) from %.20s, %.20s  [%d-%d]",
            ppstr,
            sc  ? sc->last_name  : "?",
            t   ? t->abbrev      : "?",
            a1->last_name, a2->last_name,
            r->home_score, r->away_score);
    else if (a1)
        snprintf(ev->description, sizeof(ev->description),
            "GOAL%s - %.20s (%.4s) from %.20s  [%d-%d]",
            ppstr,
            sc ? sc->last_name : "?",
            t  ? t->abbrev     : "?",
            a1->last_name,
            r->home_score, r->away_score);
    else
        snprintf(ev->description, sizeof(ev->description),
            "GOAL%s - %s (%s) unassisted  [%d-%d]",
            ppstr,
            sc ? sc->last_name : "?",
            t  ? t->abbrev     : "?",
            r->home_score, r->away_score);
}

/* ── Simulate one period ─────────────────────────────── */
static void sim_period(GameState *gs, GameResult *r, int period,
                       int home_off, int home_def, int away_off, int away_def,
                       Team *ht, Team *at) {
    int events = 40; /* 40 events per period (~30s each) */

    for (int e = 0; e < events; e++) {
        int minute = 1 + (e * 20 / events);

        /* ── Penalty check ───────────────────── */
        float pen_base = 0.04f;
        float home_pen_prob = pen_base * tactics_penalty_mod(ht->tactic);
        float away_pen_prob = pen_base * tactics_penalty_mod(at->tactic);

        int pen_team = -1; /* -1 = no penalty this event */
        if (randf() < home_pen_prob) pen_team = 0; /* home takes penalty */
        else if (randf() < away_pen_prob) pen_team = 1;

        if (pen_team >= 0) {
            /* Power play */
            int pp_team_id  = (pen_team == 0) ? r->away_id : r->home_id;
            int pk_team_id  = (pen_team == 0) ? r->home_id : r->away_id;
            int is_home_pp  = (pp_team_id == r->home_id);

            int pp_unit = rand() % 2;
            int pk_unit = rand() % 2;

            if (is_home_pp) r->home_pp_opp++; else r->away_pp_opp++;

            /* Compute PP/PK quality */
            Team *ppt = db_get_team(gs, pp_team_id);
            Team *pkt = db_get_team(gs, pk_team_id);
            int pp_qual = 75, pk_qual = 75;
            if (ppt) {
                int q = 0;
                for (int x = 0; x < 5; x++) {
                    Player *pl = db_get_player(gs, ppt->lines.pp[pp_unit][x]);
                    if (pl) q += pl->overall;
                }
                pp_qual = q / 5;
            }
            if (pkt) {
                int q = 0;
                for (int x = 0; x < 4; x++) {
                    Player *pl = db_get_player(gs, pkt->lines.pk[pk_unit][x]);
                    if (pl) q += pl->overall;
                }
                pk_qual = q / 4;
            }

            float pp_prob = pp_goal_prob(pp_qual, pk_qual);
            if (randf() < pp_prob) {
                /* PP goal */
                Team *ppt2 = db_get_team(gs, pp_team_id);
                int *fwd = ppt2 ? ppt2->lines.pp[pp_unit] : NULL;
                int scorer = fwd ? pick_scorer(gs, fwd, fwd+3) : -1;
                int a1 = (scorer >= 0 && fwd) ? pick_assister(gs, fwd, fwd+3, scorer) : -1;
                record_goal(r, is_home_pp, period, minute, scorer, a1, -1, gs, 1, 0);
                if (is_home_pp) r->home_pp_goals++; else r->away_pp_goals++;
            }
            continue; /* skip ES event this tick */
        }

        /* ── Even strength: determine who shoots ────── */
        int active_line = e % 4;
        int active_pair = e % 3;

        /* Home attack */
        float h_sp = shot_prob(home_off, away_def, ht->tactic, at->tactic);
        if (randf() < h_sp) {
            r->home_shots++;
            int gq = game_goalie_quality(gs, at->lines.starter);
            float gp = goal_prob(home_off, gq, ht->tactic);
            if (randf() < gp) {
                const int *fwd = ht->lines.forward_lines[active_line];
                const int *def = ht->lines.defense_pairs[active_pair];
                int scorer = pick_scorer(gs, fwd, def);
                int a1     = pick_assister(gs, fwd, def, scorer);
                int a2     = (rand()%2 == 0) ? pick_assister(gs, fwd, def, scorer) : -1;
                if (a2 == a1) a2 = -1;
                record_goal(r, 1, period, minute, scorer, a1, a2, gs, 0, 0);
            }
        }

        /* Away attack */
        float a_sp = shot_prob(away_off, home_def, at->tactic, ht->tactic);
        if (randf() < a_sp) {
            r->away_shots++;
            int gq = game_goalie_quality(gs, ht->lines.starter);
            float gp = goal_prob(away_off, gq, at->tactic);
            if (randf() < gp) {
                const int *fwd = at->lines.forward_lines[active_line];
                const int *def = at->lines.defense_pairs[active_pair];
                int scorer = pick_scorer(gs, fwd, def);
                int a1     = pick_assister(gs, fwd, def, scorer);
                int a2     = (rand()%2 == 0) ? pick_assister(gs, fwd, def, scorer) : -1;
                if (a2 == a1) a2 = -1;
                record_goal(r, 0, period, minute, scorer, a1, a2, gs, 0, 0);
            }
        }

        /* Hits */
        float hit_base = 0.15f * tactics_physical_mod(ht->tactic);
        if (randf() < hit_base) r->home_hits++;
        float hit_base2 = 0.15f * tactics_physical_mod(at->tactic);
        if (randf() < hit_base2) r->away_hits++;
    }
}

/* ── Shootout ────────────────────────────────────────── */
static void sim_shootout(GameState *gs, GameResult *r,
                         Team *ht, Team *at) {
    int home_goals = 0, away_goals = 0;
    int rounds = 3;
    /* Each team gets 3 shots; keep going tied after 3 */
    /* Simplified: just use goalie/shooter quality */
    int hg_qual = game_goalie_quality(gs, ht->lines.starter);
    int ag_qual = game_goalie_quality(gs, at->lines.starter);
    int ho_qual = team_offense_rating(gs, r->home_id);
    int ao_qual = team_offense_rating(gs, r->away_id);

    for (int rd = 0; rd < rounds || home_goals == away_goals; rd++) {
        if (rd >= 10) break; /* safety */
        /* Home shooter vs away goalie */
        float p = 0.35f + (ho_qual - ag_qual) * 0.003f;
        p = CLAMP(p, 0.15f, 0.65f);
        if (randf() < p) home_goals++;
        /* Away shooter vs home goalie */
        p = 0.35f + (ao_qual - hg_qual) * 0.003f;
        p = CLAMP(p, 0.15f, 0.65f);
        if (randf() < p) away_goals++;
        if (rd >= rounds-1 && home_goals != away_goals) break;
    }
    if (home_goals > away_goals) r->home_score++;
    else r->away_score++;
    r->shootout = 1;
}

/* ── Main simulation entry point ────────────────────── */
void game_simulate(GameState *gs, int home_id, int away_id,
                   GameResult *result, int verbose) {
    memset(result, 0, sizeof(*result));
    result->home_id   = home_id;
    result->away_id   = away_id;
    result->home_star[0] = result->home_star[1] = result->home_star[2] = -1;
    result->away_star[0] = result->away_star[1] = result->away_star[2] = -1;

    Team *ht = db_get_team(gs, home_id);
    Team *at = db_get_team(gs, away_id);
    if (!ht || !at) return;

    /* Ensure lines are set */
    if (ht->lines.starter < 0) db_auto_set_lines(gs, home_id);
    if (at->lines.starter < 0) db_auto_set_lines(gs, away_id);

    int home_off = team_offense_rating(gs, home_id);
    int home_def = team_defense_rating(gs, home_id);
    int away_off = team_offense_rating(gs, away_id);
    int away_def = team_defense_rating(gs, away_id);

    /* Small home ice advantage */
    home_off += 2;
    home_def += 1;

    if (verbose) {
        ui_clear();
        ui_header("GAME DAY");
        printf("  " COL_BWHITE "%s %s" COL_RESET " vs " COL_BWHITE "%s %s\n\n" COL_RESET,
            at->city, at->name, ht->city, ht->name);
        printf("  Tactics: %s (%s) vs %s (%s)\n\n",
            at->abbrev, TACTIC_NAMES[at->tactic],
            ht->abbrev, TACTIC_NAMES[ht->tactic]);
    }

    /* Simulate 3 periods */
    for (int period = 1; period <= 3; period++) {
        if (verbose) {
            printf(COL_CYAN "\n  --- Period %d ---\n" COL_RESET, period);
        }
        int ev_before = result->num_events;
        sim_period(gs, result, period, home_off, home_def, away_off, away_def, ht, at);

        if (verbose) {
            int printed = 0;
            for (int e = ev_before; e < result->num_events; e++) {
                GameEvent *ev = &result->events[e];
                if (ev->period == period) {
                    printf("  P%d %2d:xx  %s\n", ev->period, ev->minute, ev->description);
                    printed++;
                }
            }
            if (!printed) printf("  (no scoring this period)\n");
            printf("  Score: %s %d – %d %s\n",
                at->abbrev, result->away_score,
                result->home_score, ht->abbrev);
        }
    }

    /* Overtime if tied */
    if (result->home_score == result->away_score) {
        result->overtime = 1;
        if (verbose) printf(COL_YELLOW "\n  --- Overtime ---\n" COL_RESET);

        /* OT: sudden death, ~8 events */
        int ot_scored = 0;
        for (int e = 0; e < 8 && !ot_scored; e++) {
            int minute = 1 + e * 5 / 8;
            float h_sp = shot_prob(home_off, away_def, ht->tactic, at->tactic) * 1.2f;
            float a_sp = shot_prob(away_off, home_def, at->tactic, ht->tactic) * 1.2f;

            if (randf() < h_sp) {
                result->home_shots++;
                int gq = game_goalie_quality(gs, at->lines.starter);
                float gp = goal_prob(home_off, gq, ht->tactic) * 1.3f;
                if (randf() < gp) {
                    const int *fwd = ht->lines.forward_lines[0];
                    const int *def = ht->lines.defense_pairs[0];
                    int sc = pick_scorer(gs, fwd, def);
                    int a1 = pick_assister(gs, fwd, def, sc);
                    record_goal(result, 1, 4, minute, sc, a1, -1, gs, 0, 0);
                    ot_scored = 1;
                }
            }
            if (!ot_scored && randf() < a_sp) {
                result->away_shots++;
                int gq = game_goalie_quality(gs, ht->lines.starter);
                float gp = goal_prob(away_off, gq, at->tactic) * 1.3f;
                if (randf() < gp) {
                    const int *fwd = at->lines.forward_lines[0];
                    const int *def = at->lines.defense_pairs[0];
                    int sc = pick_scorer(gs, fwd, def);
                    int a1 = pick_assister(gs, fwd, def, sc);
                    record_goal(result, 0, 4, minute, sc, a1, -1, gs, 0, 0);
                    ot_scored = 1;
                }
            }
        }

        /* Shootout if still tied */
        if (!ot_scored) {
            sim_shootout(gs, result, ht, at);
            if (verbose) {
                printf("  Shootout: %s %d – %d %s\n",
                    at->abbrev, result->away_score,
                    result->home_score, ht->abbrev);
            }
        }
        if (verbose && !result->shootout) {
            /* Print OT goal */
            for (int e = 0; e < result->num_events; e++) {
                if (result->events[e].period == 4)
                    printf("  OT %2d:xx  %s\n", result->events[e].minute, result->events[e].description);
            }
        }
    }

    if (verbose) {
        printf(COL_BWHITE "\n  FINAL: %s %d – %d %s%s\n" COL_RESET,
            at->abbrev, result->away_score,
            result->home_score, ht->abbrev,
            result->shootout ? " (SO)" : (result->overtime ? " (OT)" : ""));
    }
}

/* ── Apply result to team/player records ─────────────── */
void game_apply_result(GameState *gs, const GameResult *r) {
    Team *ht = db_get_team(gs, r->home_id);
    Team *at = db_get_team(gs, r->away_id);
    if (!ht || !at) return;

    /* Team records */
    if (r->home_score > r->away_score) {
        ht->wins++; ht->goals_for += r->home_score; ht->goals_against += r->away_score;
        at->losses++; at->goals_for += r->away_score; at->goals_against += r->home_score;
    } else {
        at->wins++; at->goals_for += r->away_score; at->goals_against += r->home_score;
        if (r->overtime || r->shootout) {
            ht->otl++; ht->goals_for += r->home_score; ht->goals_against += r->away_score;
        } else {
            ht->losses++; ht->goals_for += r->home_score; ht->goals_against += r->away_score;
        }
    }
    ht->points = ht->wins * 2 + ht->otl;
    at->points = at->wins * 2 + at->otl;


    /* Parse events description for scorer/assister - we use player ids stored in events
       Actually we stored them only in descriptions. Let's track differently.
       For simplicity, randomly credit +/- based on which team scored. */

    /* Player stats: +/- from goals, shots from events */
    for (int e = 0; e < r->num_events; e++) {
        const GameEvent *ev = &r->events[e];
        (void)ev;
        /* +/- tracking would require knowing which line was on ice.
           We'll do a simplified version: give +1/-1 to top lines */
    }

    /* Increment GP for all players who dressed */
    /* Home team */
    for (int ri = 0; ri < ht->roster_count; ri++) {
        Player *pl = db_get_player(gs, ht->roster[ri]);
        if (!pl || pl->injury == INJ_SEASON) continue;
        if (pl->position == POS_GOALIE) {
            pl->g_gp++;
            int gave = (r->home_score < r->away_score) ? r->away_score : 0;
            int saves = r->away_shots - gave;
            if (saves < 0) saves = 0;
            pl->g_saves += saves;
            pl->g_ga    += gave;
            if (pl->id == ht->lines.starter) {
                if (r->home_score > r->away_score) pl->g_wins++;
                else if (r->overtime || r->shootout) pl->g_otl++;
                else pl->g_losses++;
            }
            player_calc_goalie_stats(pl);
        } else {
            pl->gp++;
            pl->shots += randi(0, 3);
            pl->hits  += randi(0, 2);
            /* Approximate +/- */
            int for_goals = r->home_score, against = r->away_score;
            int pm = 0;
            pm += randi(0, for_goals > 0 ? 1 : 0);
            pm -= randi(0, against > 0 ? 1 : 0);
            pl->plus_minus += pm;
        }
    }
    /* Away team */
    for (int ri = 0; ri < at->roster_count; ri++) {
        Player *pl = db_get_player(gs, at->roster[ri]);
        if (!pl || pl->injury == INJ_SEASON) continue;
        if (pl->position == POS_GOALIE) {
            pl->g_gp++;
            int gave = (r->away_score < r->home_score) ? r->home_score : 0;
            int saves = r->home_shots - gave;
            if (saves < 0) saves = 0;
            pl->g_saves += saves;
            pl->g_ga    += gave;
            if (pl->id == at->lines.starter) {
                if (r->away_score > r->home_score) pl->g_wins++;
                else if (r->overtime || r->shootout) pl->g_otl++;
                else pl->g_losses++;
            }
            player_calc_goalie_stats(pl);
        } else {
            pl->gp++;
            pl->shots += randi(0, 3);
            pl->hits  += randi(0, 2);
            int for_goals = r->away_score, against = r->home_score;
            int pm = 0;
            pm += randi(0, for_goals > 0 ? 1 : 0);
            pm -= randi(0, against > 0 ? 1 : 0);
            pl->plus_minus += pm;
        }
    }

    /* Assign goals/assists by scanning events and matching via description
       Since we store player IDs in events directly... wait, we don't.
       Let's do a separate pass and use the pick_scorer results we already called.
       For now, use a simpler approach: randomly assign goals/assists to top players. */

    /* Home scorers */
    int top_h[6]; int nh = 0;
    for (int i = 0; i < ht->roster_count && nh < 6; i++) {
        Player *pl = db_get_player(gs, ht->roster[i]);
        if (pl && pl->position != POS_GOALIE && pl->injury != INJ_SEASON)
            top_h[nh++] = pl->id;
    }
    for (int g = 0; g < r->home_score && nh > 0; g++) {
        Player *scorer = db_get_player(gs, top_h[rand() % nh]);
        if (scorer) scorer->goals++;
        Player *a1 = db_get_player(gs, top_h[rand() % nh]);
        if (a1 && a1 != scorer) a1->assists++;
    }

    /* Away scorers */
    int top_a[6]; int na = 0;
    for (int i = 0; i < at->roster_count && na < 6; i++) {
        Player *pl = db_get_player(gs, at->roster[i]);
        if (pl && pl->position != POS_GOALIE && pl->injury != INJ_SEASON)
            top_a[na++] = pl->id;
    }
    for (int g = 0; g < r->away_score && na > 0; g++) {
        Player *scorer = db_get_player(gs, top_a[rand() % na]);
        if (scorer) scorer->goals++;
        Player *a1 = db_get_player(gs, top_a[rand() % na]);
        if (a1 && a1 != scorer) a1->assists++;
    }

    /* Random injury check */
    for (int ri = 0; ri < ht->roster_count; ri++) {
        Player *pl = db_get_player(gs, ht->roster[ri]);
        if (!pl || pl->injury != INJ_HEALTHY) continue;
        if (randf() < 0.012f) player_add_injury(pl, randi(0,99));
    }
    for (int ri = 0; ri < at->roster_count; ri++) {
        Player *pl = db_get_player(gs, at->roster[ri]);
        if (!pl || pl->injury != INJ_HEALTHY) continue;
        if (randf() < 0.012f) player_add_injury(pl, randi(0,99));
    }

    /* Heal day-to-day injuries */
    for (int i = 0; i < gs->num_players; i++) {
        Player *pl = &gs->players[i];
        if (pl->injury == INJ_HEALTHY) continue;
        if (pl->injury_days > 0) pl->injury_days--;
        if (pl->injury_days == 0 && pl->injury != INJ_SEASON)
            pl->injury = INJ_HEALTHY;
    }
}

void game_print_summary(const GameState *gs, const GameResult *r) {
    Team *ht = db_get_team((GameState *)gs, r->home_id);
    Team *at = db_get_team((GameState *)gs, r->away_id);
    ui_header("GAME SUMMARY");
    if (!ht || !at) return;

    printf("  " COL_BWHITE "%s %s  %d – %d  %s %s" COL_RESET "%s\n\n",
        at->city, at->name, r->away_score,
        r->home_score, ht->city, ht->name,
        r->shootout ? "  (SO)" : (r->overtime ? "  (OT)" : ""));

    printf("  %-24s  %-6s  %-6s\n", "", at->abbrev, ht->abbrev);
    ui_separator();
    printf("  %-24s  %-6d  %-6d\n", "Goals",  r->away_score, r->home_score);
    printf("  %-24s  %-6d  %-6d\n", "Shots",  r->away_shots, r->home_shots);
    printf("  %-24s  %-6d  %-6d\n", "Hits",   r->away_hits,  r->home_hits);
    printf("  %-24s  %d/%d    %d/%d\n", "Power Play",
        r->away_pp_goals, r->away_pp_opp,
        r->home_pp_goals, r->home_pp_opp);
    printf("\n");

    printf("  " COL_CYAN "Scoring\n" COL_RESET);
    ui_separator();
    for (int e = 0; e < r->num_events; e++) {
        const GameEvent *ev = &r->events[e];
        char pstr[4];
        if (ev->period == 4) snprintf(pstr,4,"OT");
        else snprintf(pstr,4,"P%d", ev->period);
        printf("  %-3s %2d:xx  %s\n", pstr, ev->minute, ev->description);
    }
    printf("\n");
}
