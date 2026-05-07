#include "offseason.h"
#include "database.h"
#include "team.h"
#include "player.h"
#include "league.h"
#include "season.h"
#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ── Award summary ───────────────────────────────────── */
void offseason_award_summary(GameState *gs) {
    ui_header("SEASON AWARDS");

    /* Hart Trophy: highest scoring skater */
    int hart_id = -1; int hart_pts = -1;
    /* Vezina: best GAA */
    int vez_id = -1; float vez_gaa = 999.f;
    /* Norris: best D-man points */
    int nor_id = -1; int nor_pts = -1;
    /* Calder: best rookie (age <= 22) */
    int cal_id = -1; int cal_pts = -1;
    /* Richard: most goals */
    int ric_id = -1; int ric_g = -1;

    for (int i = 0; i < gs->num_players; i++) {
        Player *pl = &gs->players[i];
        if (pl->team_id < 0 || pl->team_id == -999) continue;
        if (pl->gp < 41) continue; /* must play half season */

        int pts = pl->goals + pl->assists;

        if (pl->position != POS_GOALIE) {
            if (pts > hart_pts) { hart_pts = pts; hart_id = pl->id; }
            if (pl->goals > ric_g) { ric_g = pl->goals; ric_id = pl->id; }
            if ((pl->position == POS_LEFT_DEFENSE || pl->position == POS_RIGHT_DEFENSE)
                    && pts > nor_pts) { nor_pts = pts; nor_id = pl->id; }
            if (pl->age <= 22 && pts > cal_pts) { cal_pts = pts; cal_id = pl->id; }
        } else if (pl->g_gp >= 25) {
            if (pl->g_gaa < vez_gaa) { vez_gaa = pl->g_gaa; vez_id = pl->id; }
        }
    }

#define AWARD_LINE(name, id, detail) { \
    Player *_p = db_get_player(gs, id); \
    Team *_t = _p ? db_get_team(gs, _p->team_id) : NULL; \
    printf("  %-22s  %-20s  (%s)  %s\n", name, \
        _p ? _p->last_name : "N/A", \
        _t ? _t->abbrev : "--", detail); }

    char buf[32];
    snprintf(buf, 32, "%d pts", hart_pts);    AWARD_LINE("Hart Trophy (MVP):",    hart_id, buf);
    snprintf(buf, 32, "%.2f GAA",vez_gaa);    AWARD_LINE("Vezina (Best Goalie):", vez_id,  buf);
    snprintf(buf, 32, "%d pts", nor_pts);     AWARD_LINE("Norris (Best D-man):",  nor_id,  buf);
    snprintf(buf, 32, "%d goals", ric_g);     AWARD_LINE("Richard (Goals):",      ric_id,  buf);
    snprintf(buf, 32, "%d pts", cal_pts);     AWARD_LINE("Calder (Best Rookie):", cal_id,  buf);
    printf("\n");
}

/* ── Player development and aging ────────────────────── */
void offseason_player_development(GameState *gs) {
    for (int i = 0; i < gs->num_players; i++) {
        Player *pl = &gs->players[i];
        if (pl->team_id == -999) continue;
        player_end_of_season_dev(pl, pl->gp);
    }
    printf(COL_GREEN "  Player development complete.\n" COL_RESET);
}

/* ── Generate new rookies ─────────────────────────────── */
void offseason_generate_rookies(GameState *gs, int count) {
    static const Position pos_pool[] = {
        POS_CENTER, POS_LEFT_WING, POS_RIGHT_WING,
        POS_LEFT_DEFENSE, POS_RIGHT_DEFENSE, POS_GOALIE,
        POS_CENTER, POS_LEFT_WING, POS_RIGHT_WING, POS_LEFT_DEFENSE
    };
    int added = 0;
    for (int i = 0; i < count && gs->num_players < MAX_PLAYERS; i++) {
        Player *pl = &gs->players[gs->num_players];
        Position p = pos_pool[i % (int)(sizeof(pos_pool)/sizeof(pos_pool[0]))];
        int pot = 55 + rand() % 40;
        player_generate_rookie(pl, gs->next_player_id++, p, pot);
        pl->team_id = -1;
        gs->num_players++;
        gs->free_agents[gs->num_free_agents++] = pl->id;
        added++;
    }
    printf(COL_GREEN "  Generated %d new rookies entering the draft.\n" COL_RESET, added);
}

/* ── Entry draft ─────────────────────────────────────── */
static void generate_draft_class(GameState *gs) {
    gs->draft_count = 64;
    for (int i = 0; i < gs->draft_count; i++) {
        Prospect *p = &gs->draft_class[i];
        static const Position pp[] = {
            POS_CENTER, POS_LEFT_WING, POS_RIGHT_WING,
            POS_LEFT_DEFENSE, POS_RIGHT_DEFENSE, POS_GOALIE,
            POS_CENTER, POS_LEFT_WING, POS_RIGHT_WING, POS_LEFT_DEFENSE
        };
        p->position  = pp[i % 10];
        p->potential = 55 + rand() % 40;
        /* Round 1 picks are better */
        if (i < 32) p->overall = 60 + rand() % 20;
        else        p->overall = 45 + rand() % 20;

        /* Random names */
        static const char *fn[] = {"Connor","Jack","Owen","Matvei","Leo","Shane","Will","Brayden",
                                    "Alexei","Mikael","Anton","Dylan","Oliver","Nolan","Mason"};
        static const char *ln[] = {"Smith","Jones","Brown","Davis","Taylor","Wilson","Anderson",
                                    "Thomas","Moore","Harris","Martin","Thompson","Clark","Young"};
        strncpy(p->first_name, fn[rand()%15], MAX_NAME_LEN-1);
        strncpy(p->last_name,  ln[rand()%14], MAX_NAME_LEN-1);
    }
}

static void determine_draft_order(GameState *gs, int league_id) {
    /* Worst teams pick first */
    League *lg = NULL;
    for (int i = 0; i < gs->num_leagues; i++)
        if (gs->leagues[i].id == league_id) { lg = &gs->leagues[i]; break; }
    if (!lg) return;

    int ids[32]; int n = lg->num_teams;
    for (int i = 0; i < n; i++) ids[i] = lg->team_ids[i];

    /* Sort by points ascending (worst first) */
    for (int i = 1; i < n; i++) {
        int key = ids[i], j = i-1;
        Team *kt = db_get_team(gs, key);
        while (j >= 0) {
            Team *jt = db_get_team(gs, ids[j]);
            if (jt && kt && jt->points > kt->points) { ids[j+1] = ids[j]; j--; }
            else break;
        }
        ids[j+1] = key;
    }
    for (int i = 0; i < n; i++) gs->draft_order[i] = ids[i];
    gs->draft_pick = 0;
}

void offseason_entry_draft(GameState *gs) {
    generate_draft_class(gs);
    determine_draft_order(gs, gs->season.league_id);

    League *lg = NULL;
    for (int i = 0; i < gs->num_leagues; i++)
        if (gs->leagues[i].id == gs->season.league_id) { lg = &gs->leagues[i]; break; }
    int n_teams = lg ? lg->num_teams : 32;

    ui_header("ENTRY DRAFT");
    printf("  Draft order is set. Worst teams pick first.\n");
    printf("  Your team: " COL_BWHITE "%s\n\n" COL_RESET,
        db_get_team(gs, gs->player_team_id) ?
        db_get_team(gs, gs->player_team_id)->name : "?");

    /* Find player's pick position */
    for (int i = 0; i < n_teams; i++)
        if (gs->draft_order[i] == gs->player_team_id) break;

    /* Simulate CPU picks until player's turn */
    int pick = 0;
    while (pick < (int)gs->draft_count) {
        int team_idx = pick % n_teams;
        int team_id  = gs->draft_order[team_idx];

        if (team_id == gs->player_team_id && pick < 64) {
            /* Player picks */
            ui_clear();
            ui_header("YOUR DRAFT PICK");
            Team *pt = db_get_team(gs, gs->player_team_id);
            printf("  Pick #%d — Your pick, " COL_BWHITE "%s\n\n" COL_RESET,
                pick+1, pt ? pt->name : "?");

            /* Show top available */
            printf("  Top available prospects:\n");
            printf("  %-3s  %-4s  %-20s  %-20s  OVR  POT\n","#","POS","FIRST","LAST");
            int show = gs->draft_count < 10 ? gs->draft_count : 10;
            for (int i = 0; i < show; i++) {
                if (gs->draft_class[i].first_name[0] == '\0') continue;
                Prospect *p = &gs->draft_class[i];
                printf("  %-3d  %-4s  %-20s  %-20s  %2d   %2d\n",
                    i+1, POS_NAMES[p->position], p->first_name, p->last_name,
                    p->overall, p->potential);
            }

            int choice = ui_get_int("Select prospect", 1, gs->draft_count);
            Prospect *chosen = &gs->draft_class[choice-1];

            /* Create player from prospect */
            if (gs->num_players < MAX_PLAYERS) {
                Player *pl = &gs->players[gs->num_players];
                player_generate_rookie(pl, gs->next_player_id++, chosen->position, chosen->potential);
                strncpy(pl->first_name, chosen->first_name, MAX_NAME_LEN-1);
                strncpy(pl->last_name,  chosen->last_name,  MAX_NAME_LEN-1);
                pl->overall = chosen->overall;
                pl->potential = chosen->potential;

                /* Sign to entry-level contract */
                if (pt && pt->roster_count < ROSTER_SIZE) {
                    pl->team_id = gs->player_team_id;
                    pt->roster[pt->roster_count++] = pl->id;
                    pl->contract.salary_k = NHL_MIN_SALARY_K + rand()%400;
                    pl->contract.years = 3;
                    pt->salary_total_k += pl->contract.salary_k;
                    pt->cap_space_k    -= pl->contract.salary_k;
                }
                gs->num_players++;

                printf(COL_GREEN "  Drafted: %s %s (%s, OVR %d, POT %d)\n" COL_RESET,
                    pl->first_name, pl->last_name,
                    POS_NAMES[pl->position], pl->overall, pl->potential);
            }
            /* Clear this prospect */
            memset(chosen, 0, sizeof(*chosen));
            ui_pause();
        } else {
            /* CPU picks best available */
            int best = -1, best_ovr = -1;
            for (int i = 0; i < gs->draft_count; i++) {
                if (gs->draft_class[i].first_name[0] == '\0') continue;
                if (gs->draft_class[i].overall > best_ovr) {
                    best_ovr = gs->draft_class[i].overall;
                    best = i;
                }
            }
            if (best < 0) break;
            Prospect *chosen = &gs->draft_class[best];
            Team *t = db_get_team(gs, team_id);

            if (gs->num_players < MAX_PLAYERS) {
                Player *pl = &gs->players[gs->num_players];
                player_generate_rookie(pl, gs->next_player_id++, chosen->position, chosen->potential);
                strncpy(pl->first_name, chosen->first_name, MAX_NAME_LEN-1);
                strncpy(pl->last_name,  chosen->last_name,  MAX_NAME_LEN-1);
                pl->overall   = chosen->overall;
                pl->potential = chosen->potential;
                if (t && t->roster_count < ROSTER_SIZE) {
                    pl->team_id = team_id;
                    t->roster[t->roster_count++] = pl->id;
                    pl->contract.salary_k = NHL_MIN_SALARY_K + rand()%400;
                    pl->contract.years = 3;
                    t->salary_total_k += pl->contract.salary_k;
                    t->cap_space_k    -= pl->contract.salary_k;
                }
                gs->num_players++;
            }
            memset(chosen, 0, sizeof(*chosen));
        }

        pick++;
        if (pick % n_teams == 0 && pick >= n_teams * 2) break; /* 2 rounds */
    }

    printf(COL_GREEN "\n  Draft complete!\n" COL_RESET);
    ui_pause();
}

/* ── Contract renewals: AI teams re-sign players ─────── */
void offseason_resign_players(GameState *gs) {
    /* Expire contracts first */
    team_expire_contracts(gs);
    db_compute_cap_space(gs);

    /* AI teams try to re-sign their own free agents */
    for (int ti = 0; ti < gs->num_teams; ti++) {
        if (ti == gs->player_team_id) continue;
        Team *t = &gs->teams[ti];
        League *lg = NULL;
        for (int li = 0; li < gs->num_leagues; li++)
            if (gs->leagues[li].id == gs->season.league_id) { lg = &gs->leagues[li]; break; }
        int cap = lg ? lg->salary_cap_k : NHL_SALARY_CAP_K;

        for (int ri = 0; ri < t->roster_count; ri++) {
            Player *pl = db_get_player(gs, t->roster[ri]);
            if (!pl || pl->contract.years > 0) continue;
            /* Try to re-sign */
            int new_sal = pl->contract.salary_k + rand() % 500 - 100;
            new_sal = CLAMP(new_sal, NHL_MIN_SALARY_K, cap / 10);
            if (t->cap_space_k >= new_sal && t->roster_count <= ROSTER_SIZE) {
                pl->contract.salary_k = new_sal;
                pl->contract.years    = 1 + rand() % 4;
                t->salary_total_k += new_sal;
                t->cap_space_k    -= new_sal;
            } else {
                /* Can't afford → release */
                team_release_player(gs, ti, pl->id);
                ri--;
            }
        }
    }
    printf(COL_GREEN "  Contract renewals processed.\n" COL_RESET);
}

/* ── Free agency: player signs with best offer ──────── */
void offseason_free_agency(GameState *gs) {
    db_build_free_agent_list(gs);

    ui_header("FREE AGENCY");
    Team *pt = db_get_team(gs, gs->player_team_id);
    if (!pt) return;

    printf("  Your cap space: $%dK ($%.1fM)\n\n",
        pt->cap_space_k, pt->cap_space_k / 1000.0f);

    int keep_going = 1;
    while (keep_going) {
        /* Show top free agents */
        printf(COL_CYAN "  Top Free Agents:\n" COL_RESET);
        printf("  %-3s  %-4s  %-20s  OVR  Age  Est. Salary\n","#","POS","NAME");
        ui_separator();

        /* Sort FA by overall */
        int sorted[MAX_PLAYERS]; int ns = gs->num_free_agents;
        for (int i = 0; i < ns; i++) sorted[i] = gs->free_agents[i];
        for (int i = 1; i < ns; i++) {
            int key = sorted[i], j = i-1;
            Player *kp = db_get_player(gs, key);
            while (j >= 0) {
                Player *jp = db_get_player(gs, sorted[j]);
                if (jp && kp && jp->overall < kp->overall) { sorted[j+1] = sorted[j]; j--; }
                else break;
            }
            sorted[j+1] = key;
        }

        int show = ns < 20 ? ns : 20;
        for (int i = 0; i < show; i++) {
            Player *pl = db_get_player(gs, sorted[i]);
            if (!pl) continue;
            int est_sal = NHL_MIN_SALARY_K + (pl->overall - 60) * 200;
            est_sal = CLAMP(est_sal, NHL_MIN_SALARY_K, 12000);
            printf("  %-3d  %-4s  %-20s  %2d   %2d   $%dK\n",
                i+1, pos_str(pl->position), pl->last_name, pl->overall, pl->age, est_sal);
        }

        printf("\n  1. Sign a player\n");
        printf("  2. Release a player from roster\n");
        printf("  0. Done with free agency\n\n");

        int choice = ui_get_int("Choice", 0, 2);
        if (choice == 0) { keep_going = 0; break; }

        if (choice == 1) {
            int fa_idx = ui_get_int("Select player # to sign", 1, show);
            Player *pl = db_get_player(gs, sorted[fa_idx-1]);
            if (!pl) continue;

            int est_sal = NHL_MIN_SALARY_K + (pl->overall - 60) * 200;
            est_sal = CLAMP(est_sal, NHL_MIN_SALARY_K, 12000);
            printf("  Offering: $%dK/yr  Years: ", est_sal);
            int yrs = ui_get_int("Contract years", 1, 7);

            if (pt->cap_space_k < est_sal) {
                printf(COL_RED "  Not enough cap space! Need $%dK, have $%dK\n" COL_RESET,
                    est_sal, pt->cap_space_k);
            } else if (pt->roster_count >= ROSTER_SIZE) {
                printf(COL_RED "  Roster full! Release a player first.\n" COL_RESET);
            } else {
                if (team_sign_free_agent(gs, gs->player_team_id, pl->id, est_sal, yrs)) {
                    printf(COL_GREEN "  Signed %s %s! $%dK x%d yrs\n" COL_RESET,
                        pl->first_name, pl->last_name, est_sal, yrs);
                } else {
                    printf(COL_RED "  Could not sign player.\n" COL_RESET);
                }
            }
            ui_pause();
        } else if (choice == 2) {
            /* Show roster for release */
            team_show_finances(gs, gs->player_team_id);
            printf("  Enter player # from roster to release, or 0 to cancel:\n");
            if (pt->roster_count == 0) { printf("  (roster empty)\n"); ui_pause(); continue; }
            int idx = ui_get_int("Roster slot", 0, pt->roster_count);
            if (idx > 0 && idx <= pt->roster_count) {
                Player *rel = db_get_player(gs, pt->roster[idx-1]);
                if (rel) {
                    if (rel->contract.no_trade) {
                        printf(COL_RED "  Player has a no-trade clause and cannot be released.\n" COL_RESET);
                    } else if (ui_confirm("Release this player?")) {
                        team_release_player(gs, gs->player_team_id, rel->id);
                        printf(COL_GREEN "  Released %s %s.\n" COL_RESET,
                            rel->first_name, rel->last_name);
                    }
                }
            }
            ui_pause();
        }
    }

    /* AI signs remaining FAs */
    db_build_free_agent_list(gs);
    for (int i = 0; i < gs->num_free_agents; i++) {
        Player *pl = db_get_player(gs, gs->free_agents[i]);
        if (!pl) continue;
        int est_sal = NHL_MIN_SALARY_K + (pl->overall - 60) * 200;
        est_sal = CLAMP(est_sal, NHL_MIN_SALARY_K, 12000);

        /* Pick a random team that can afford */
        for (int ti = 0; ti < gs->num_teams; ti++) {
            if (ti == gs->player_team_id) continue;
            Team *t = &gs->teams[ti];
            if (t->cap_space_k >= est_sal && t->roster_count < ROSTER_SIZE) {
                if (rand() % 3 == 0) {
                    team_sign_free_agent(gs, ti, pl->id, est_sal, 1 + rand()%3);
                    break;
                }
            }
        }
    }
}

/* ── Master offseason flow ──────────────────────────── */
void offseason_run(GameState *gs) {
    ui_clear();
    ui_header("OFFSEASON");
    printf("  The regular season is over. Time for the offseason!\n\n");

    offseason_award_summary(gs);
    ui_pause();

    /* Reset season records */
    for (int i = 0; i < gs->num_teams; i++) {
        Team *t = &gs->teams[i];
        t->wins = t->losses = t->otl = 0;
        t->goals_for = t->goals_against = t->points = 0;
    }
    for (int i = 0; i < gs->num_players; i++)
        player_reset_season_stats(&gs->players[i]);

    offseason_player_development(gs);

    /* Age players and retire */
    int retired[64]; int nr = 0;
    player_age_and_retire(gs, retired, &nr);
    if (nr > 0) {
        printf("\n" COL_YELLOW "  %d player(s) have retired:\n" COL_RESET, nr);
        for (int i = 0; i < nr; i++) {
            Player *pl = db_get_player(gs, retired[i]);
            if (pl) printf("    %s %s (Age %d, OVR %d)\n",
                pl->first_name, pl->last_name, pl->age, pl->overall);
        }
        ui_pause();
    }

    offseason_generate_rookies(gs, 40);
    offseason_resign_players(gs);
    offseason_entry_draft(gs);
    offseason_free_agency(gs);

    /* Re-auto-set lines for all teams */
    for (int i = 0; i < gs->num_teams; i++)
        db_auto_set_lines(gs, gs->teams[i].id);

    gs->year++;
    gs->season.season_over = 0;
    gs->season.current_day = 1;

    printf(COL_GREEN "\n  Offseason complete! Starting season %d.\n" COL_RESET, gs->year);
    ui_pause();
}
