#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "types.h"
#include "ui.h"
#include "database.h"
#include "player.h"
#include "team.h"
#include "league.h"
#include "lines.h"
#include "tactics.h"
#include "game_sim.h"
#include "season.h"
#include "offseason.h"
#include "save.h"

static GameState gs;

/* ── Trade menu ──────────────────────────────────────── */
static void menu_trade(void) {
    ui_clear();
    ui_header("TRADE CENTER");
    Team *pt = db_get_team(&gs, gs.player_team_id);
    if (!pt) return;

    printf("  Select an opposing team to trade with:\n\n");
    for (int i = 0; i < gs.num_teams; i++) {
        if (gs.teams[i].id == gs.player_team_id) continue;
        printf("  %2d. %s %s\n", i+1, gs.teams[i].city, gs.teams[i].name);
    }
    printf("   0. Back\n\n");

    int choice = ui_get_int("Select team", 0, gs.num_teams);
    if (choice == 0) return;
    Team *other = &gs.teams[choice-1];
    if (other->id == gs.player_team_id) return;

    /* Show both rosters */
    printf("\n" COL_CYAN "  Your roster:\n" COL_RESET);
    for (int r = 0; r < pt->roster_count; r++) {
        Player *pl = db_get_player(&gs, pt->roster[r]);
        if (!pl) continue;
        printf("  %2d. %-3s  %-20s  OVR:%2d  $%dK%s\n",
            r+1, pos_str(pl->position), pl->last_name, pl->overall,
            pl->contract.salary_k, pl->contract.no_trade ? " (NTC)" : "");
    }

    printf("\n" COL_CYAN "  %s roster:\n" COL_RESET, other->name);
    for (int r = 0; r < other->roster_count; r++) {
        Player *pl = db_get_player(&gs, other->roster[r]);
        if (!pl) continue;
        printf("  %2d. %-3s  %-20s  OVR:%2d  $%dK%s\n",
            r+1, pos_str(pl->position), pl->last_name, pl->overall,
            pl->contract.salary_k, pl->contract.no_trade ? " (NTC)" : "");
    }

    printf("\n  Enter your player slot to send out (0 = cancel): ");
    int my_slot = ui_get_int("", 0, pt->roster_count);
    if (my_slot == 0) return;
    printf("  Enter their player slot to receive (0 = cancel): ");
    int their_slot = ui_get_int("", 0, other->roster_count);
    if (their_slot == 0) return;

    int my_pid    = pt->roster[my_slot-1];
    int their_pid = other->roster[their_slot-1];
    Player *my_pl    = db_get_player(&gs, my_pid);
    Player *their_pl = db_get_player(&gs, their_pid);

    if (!my_pl || !their_pl) { printf(COL_RED "  Invalid players.\n" COL_RESET); return; }
    if (my_pl->contract.no_trade) {
        printf(COL_RED "  %s has a no-trade clause.\n" COL_RESET, my_pl->last_name); return;
    }

    printf("\n  Propose: %s (%s OVR:%d $%dK) ← → %s (%s OVR:%d $%dK)\n",
        my_pl->last_name, pos_str(my_pl->position), my_pl->overall, my_pl->contract.salary_k,
        their_pl->last_name, pos_str(their_pl->position), their_pl->overall, their_pl->contract.salary_k);

    /* AI acceptance: accept if their player's overall >= my player's overall - 5
       and cap works out */
    int my_cap_after    = pt->cap_space_k    + my_pl->contract.salary_k - their_pl->contract.salary_k;
    int other_cap_after = other->cap_space_k + their_pl->contract.salary_k - my_pl->contract.salary_k;
    int ovr_diff = their_pl->overall - my_pl->overall;
    int ai_accepts = (ovr_diff >= -5) && (other_cap_after >= 0);

    if (ai_accepts) {
        printf(COL_GREEN "\n  Trade accepted!\n" COL_RESET);
        /* Execute trade */
        team_remove_player(&gs, gs.player_team_id, my_pid);
        team_remove_player(&gs, other->id, their_pid);
        team_add_player(&gs, other->id, my_pid);
        team_add_player(&gs, gs.player_team_id, their_pid);
        my_pl->team_id    = other->id;
        their_pl->team_id = gs.player_team_id;
        pt->salary_total_k    += their_pl->contract.salary_k - my_pl->contract.salary_k;
        other->salary_total_k += my_pl->contract.salary_k - their_pl->contract.salary_k;
        pt->cap_space_k    = my_cap_after;
        other->cap_space_k = other_cap_after;
    } else {
        printf(COL_RED "\n  Trade rejected by %s.\n" COL_RESET, other->name);
    }
    ui_pause();
}

/* ── Free agent browser ──────────────────────────────── */
static void menu_free_agents(void) {
    db_build_free_agent_list(&gs);
    ui_clear();
    ui_header("FREE AGENTS");
    Team *pt = db_get_team(&gs, gs.player_team_id);
    if (!pt) return;

    printf("  Your cap space: $%dK  Roster: %d/%d\n\n",
        pt->cap_space_k, pt->roster_count, ROSTER_SIZE);

    int sorted[MAX_PLAYERS]; int ns = gs.num_free_agents;
    for (int i = 0; i < ns; i++) sorted[i] = gs.free_agents[i];
    /* Sort by overall */
    for (int i = 1; i < ns; i++) {
        int key = sorted[i], j = i-1;
        Player *kp = db_get_player(&gs, key);
        while (j >= 0) {
            Player *jp = db_get_player(&gs, sorted[j]);
            if (jp && kp && jp->overall < kp->overall) { sorted[j+1] = sorted[j]; j--; }
            else break;
        }
        sorted[j+1] = key;
    }

    int show = ns < 30 ? ns : 30;
    printf("  %-3s  %-4s  %-20s  OVR  Age  Ask\n","#","POS","NAME");
    ui_separator();
    for (int i = 0; i < show; i++) {
        Player *pl = db_get_player(&gs, sorted[i]);
        if (!pl) continue;
        int ask = NHL_MIN_SALARY_K + (pl->overall - 60) * 200;
        ask = CLAMP(ask, NHL_MIN_SALARY_K, 12000);
        printf("  %-3d  %-4s  %-20s  %2d   %2d   $%dK\n",
            i+1, pos_str(pl->position), pl->last_name, pl->overall, pl->age, ask);
    }

    printf("\n  1. Sign a free agent\n  0. Back\n\n");
    int choice = ui_get_int("Choice", 0, 1);
    if (choice == 0) return;

    int fa_idx = ui_get_int("Select player #", 1, show);
    Player *pl = db_get_player(&gs, sorted[fa_idx-1]);
    if (!pl) return;

    int ask = NHL_MIN_SALARY_K + (pl->overall - 60) * 200;
    ask = CLAMP(ask, NHL_MIN_SALARY_K, 12000);
    printf("  Asking salary: $%dK/yr\n", ask);
    int yrs = ui_get_int("Offer years", 1, 7);

    if (pt->cap_space_k < ask) {
        printf(COL_RED "  Insufficient cap space.\n" COL_RESET);
    } else if (pt->roster_count >= ROSTER_SIZE) {
        printf(COL_RED "  Roster is full.\n" COL_RESET);
    } else {
        if (team_sign_free_agent(&gs, gs.player_team_id, pl->id, ask, yrs))
            printf(COL_GREEN "  Signed %s %s!\n" COL_RESET, pl->first_name, pl->last_name);
        else
            printf(COL_RED "  Signing failed.\n" COL_RESET);
    }
    ui_pause();
}

/* ── Scout/player detail ─────────────────────────────── */
static void menu_scout_player(void) {
    ui_clear();
    ui_header("SCOUT PLAYER");
    printf("  Enter part of player last name (blank to cancel): ");
    char name[MAX_NAME_LEN];
    ui_get_str("", name, MAX_NAME_LEN);
    if (!name[0]) return;

    int found[20]; int nf = 0;
    for (int i = 0; i < gs.num_players && nf < 20; i++) {
        Player *pl = &gs.players[i];
        if (pl->team_id == -999) continue;
        /* case-insensitive search */
        char cmp[MAX_NAME_LEN];
        strncpy(cmp, pl->last_name, MAX_NAME_LEN-1);
        for (char *c = cmp; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32;
        char srch[MAX_NAME_LEN];
        strncpy(srch, name, MAX_NAME_LEN-1);
        for (char *c = srch; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32;
        if (strstr(cmp, srch)) found[nf++] = pl->id;
    }

    if (nf == 0) { printf(COL_RED "  No players found.\n" COL_RESET); ui_pause(); return; }
    for (int i = 0; i < nf; i++) {
        Player *pl = db_get_player(&gs, found[i]);
        Team *t = pl ? db_get_team(&gs, pl->team_id) : NULL;
        printf("  %2d. %-3s %-20s  %s\n", i+1,
            pos_str(pl->position), pl->last_name,
            t ? t->abbrev : "FA");
    }
    int sel = ui_get_int("Select", 1, nf);
    print_player_detailed(db_get_player(&gs, found[sel-1]));
    ui_pause();
}

/* ── Play next game (user-controlled) ───────────────── */
static void menu_play_next_game(void) {
    ScheduleGame *g = season_next_player_game(&gs);
    if (!g) {
        printf(COL_YELLOW "  No upcoming games.\n" COL_RESET);
        ui_pause();
        return;
    }

    /* Advance to that day first (simulating AI games) */
    season_simulate_to_next_player_game(&gs);

    /* Show pre-game info */
    int is_home = (g->home_id == gs.player_team_id);
    int opp_id  = is_home ? g->away_id : g->home_id;
    Team *opp   = db_get_team(&gs, opp_id);
    Team *pt    = db_get_team(&gs, gs.player_team_id);
    char date[32];
    season_day_to_date(g->day, gs.year, date, sizeof(date));

    ui_clear();
    ui_header("NEXT GAME");
    printf("  %s\n", date);
    printf("  " COL_BWHITE "%s%s%s  vs  %s%s%s\n\n" COL_RESET,
        is_home ? "" : opp ? opp->city : "",
        is_home ? "" : " ",
        is_home ? "" : opp ? opp->name : "",
        is_home ? opp ? opp->city : "" : pt->city,
        " ",
        is_home ? opp ? opp->name : "" : pt->name);
    printf("  You are playing " COL_BWHITE "%s\n\n" COL_RESET, is_home ? "AT HOME" : "AWAY");

    if (opp) {
        printf("  Opponent record: %d-%d-%d  (%d pts)\n",
            opp->wins, opp->losses, opp->otl, opp->points);
        printf("  Opponent tactic: %s\n\n", TACTIC_NAMES[opp->tactic]);
    }

    printf("  1. Manage lines before game\n");
    printf("  2. Set tactics\n");
    printf("  3. Play game\n");
    printf("  0. Simulate this game (auto)\n\n");

    int choice = ui_get_int("Choice", 0, 3);
    switch (choice) {
        case 1: lines_menu(&gs, gs.player_team_id); break;
        case 2: tactics_menu(&gs, gs.player_team_id); break;
        case 3: break; /* fall through to play */
        case 0: {
            GameResult result;
            game_simulate(&gs, g->home_id, g->away_id, &result, 0);
            game_apply_result(&gs, &result);
            g->home_score = result.home_score;
            g->away_score = result.away_score;
            g->overtime   = result.overtime;
            g->shootout   = result.shootout;
            g->played     = 1;
            game_print_summary(&gs, &result);
            ui_pause();
            gs.season.current_day = g->day + 1;
            return;
        }
    }

    if (choice == 3 || choice == 1 || choice == 2) {
        /* Actually play */
        GameResult result;
        game_simulate(&gs, g->home_id, g->away_id, &result, 1);
        game_apply_result(&gs, &result);
        g->home_score = result.home_score;
        g->away_score = result.away_score;
        g->overtime   = result.overtime;
        g->shootout   = result.shootout;
        g->played     = 1;

        printf("\n");
        game_print_summary(&gs, &result);
        ui_pause();
        gs.season.current_day = g->day + 1;
    }
}

/* ── Save game ───────────────────────────────────────── */
static void menu_save(void) {
    ui_clear();
    ui_header("SAVE GAME");
    char name[64];
    ui_get_str("Save name (no spaces)", name, 64);
    if (!name[0]) { strncpy(name, "autosave", 64); }
    strncpy(gs.save_name, name, 64);
    save_game(&gs, name);
    ui_pause();
}

/* ── In-season main menu ─────────────────────────────── */
static void season_menu(void) {
    Team *pt = db_get_team(&gs, gs.player_team_id);
    int running = 1;
    while (running) {
        ui_clear();
        ui_header("HOCKEY MANAGER");

        /* Header info */
        char date[32];
        season_day_to_date(gs.season.current_day, gs.year, date, sizeof(date));
        printf("  Season %d  |  %s  |  Day %d/%d\n",
            gs.year, date,
            gs.season.current_day, gs.season.regular_season_days);
        if (pt) {
            printf("  " COL_BWHITE "%s %s" COL_RESET "  |  %d-%d-%d  |  %d pts  |  Cap: $%dK free\n\n",
                pt->city, pt->name,
                pt->wins, pt->losses, pt->otl, pt->points, pt->cap_space_k);
        }

        /* Check for season end */
        if (gs.season.season_over) {
            printf(COL_YELLOW "  *** REGULAR SEASON COMPLETE ***\n\n" COL_RESET);
            printf("  1. View final standings\n");
            printf("  2. View stat leaders\n");
            printf("  3. Begin Offseason\n");
            printf("  S. Save\n\n");
            char buf[8];
            ui_get_str("Choice", buf, 8);
            switch (buf[0]) {
                case '1': league_show_standings(&gs, gs.season.league_id); ui_pause(); break;
                case '2': league_show_leaders(&gs, gs.season.league_id);   ui_pause(); break;
                case '3': offseason_run(&gs);
                          season_generate_schedule(&gs, gs.season.league_id);
                          for (int i=0;i<gs.num_teams;i++) db_auto_set_lines(&gs,gs.teams[i].id);
                          break;
                case 'S': case 's': menu_save(); break;
            }
            continue;
        }

        ScheduleGame *ng = season_next_player_game(&gs);
        if (ng) {
            char ndate[32];
            season_day_to_date(ng->day, gs.year, ndate, sizeof(ndate));
            Team *opp = db_get_team(&gs, ng->home_id == gs.player_team_id ? ng->away_id : ng->home_id);
            printf("  Next game: %s vs %s\n\n", ndate, opp ? opp->name : "?");
        } else {
            printf("  No more games this season.\n\n");
        }

        printf("  1.  Play Next Game\n");
        printf("  2.  Simulate to Next Game\n");
        printf("  3.  Simulate 1 Week\n");
        printf("  4.  Simulate Rest of Season\n");
        printf("  ─────────────────────────\n");
        printf("  5.  View Roster\n");
        printf("  6.  Manage Lines\n");
        printf("  7.  Set Tactics\n");
        printf("  ─────────────────────────\n");
        printf("  8.  Standings\n");
        printf("  9.  Stat Leaders\n");
        printf("  10. Schedule\n");
        printf("  ─────────────────────────\n");
        printf("  11. Free Agents\n");
        printf("  12. Trade\n");
        printf("  13. Finances\n");
        printf("  14. Scout Player\n");
        printf("  ─────────────────────────\n");
        printf("  15. Save Game\n");
        printf("  0.  Quit\n\n");

        int choice = ui_get_int("Choice", 0, 15);
        switch (choice) {
            case 0: if (ui_confirm("Quit to main menu?")) running = 0; break;
            case 1: menu_play_next_game(); break;
            case 2:
                season_simulate_to_next_player_game(&gs);
                ui_pause();
                break;
            case 3:
                season_simulate_week(&gs);
                ui_pause();
                break;
            case 4:
                if (ui_confirm("Simulate rest of regular season?")) {
                    season_simulate_rest_of_season(&gs);
                    ui_pause();
                }
                break;
            case 5:  team_show_roster(&gs, gs.player_team_id);  ui_pause(); break;
            case 6:  lines_menu(&gs, gs.player_team_id);        break;
            case 7:  tactics_menu(&gs, gs.player_team_id);      break;
            case 8:  league_show_standings(&gs, gs.season.league_id); ui_pause(); break;
            case 9:  league_show_leaders(&gs, gs.season.league_id);   ui_pause(); break;
            case 10: season_show_schedule(&gs, gs.player_team_id, 30); ui_pause(); break;
            case 11: menu_free_agents();   break;
            case 12: menu_trade();         break;
            case 13: team_show_finances(&gs, gs.player_team_id); ui_pause(); break;
            case 14: menu_scout_player();  break;
            case 15: menu_save();          break;
        }
    }
}

/* ── New game setup ──────────────────────────────────── */
static int new_game(void) {
    if (!db_load_all(&gs, "data")) {
        fprintf(stderr, "Failed to load game data. Make sure 'data/' directory exists.\n");
        return 0;
    }
    db_fill_short_rosters(&gs);
    db_build_free_agent_list(&gs);
    for (int i = 0; i < gs.num_teams; i++)
        db_auto_set_lines(&gs, gs.teams[i].id);
    db_compute_cap_space(&gs);
    gs.year = 2025;

    /* Pick team */
    ui_clear();
    ui_header("SELECT YOUR TEAM");
    printf("  Choose a team to manage:\n\n");

    /* Show by conference/division */
    for (int ci = 0; ci < gs.num_conferences; ci++) {
        printf(COL_BWHITE "  %s Conference\n" COL_RESET, gs.conferences[ci].name);
        for (int di = 0; di < gs.num_divisions; di++) {
            if (gs.divisions[di].conference_id != gs.conferences[ci].id) continue;
            printf(COL_CYAN "    %s Division:\n" COL_RESET, gs.divisions[di].name);
            for (int ti = 0; ti < gs.num_teams; ti++) {
                if (gs.teams[ti].division_id != gs.divisions[di].id) continue;
                printf("      %2d. %s %s\n",
                    gs.teams[ti].id + 1, /* display 1-based */
                    gs.teams[ti].city,
                    gs.teams[ti].name);
            }
        }
        printf("\n");
    }

    int choice = ui_get_int("Enter team number", 1, gs.num_teams);
    gs.player_team_id = gs.teams[choice-1].id;

    Team *pt = db_get_team(&gs, gs.player_team_id);
    if (!pt) return 0;
    printf(COL_GREEN "\n  You are now managing the %s %s!\n" COL_RESET,
        pt->city, pt->name);
    ui_pause();

    /* Generate schedule */
    season_generate_schedule(&gs, gs.leagues[0].id);
    return 1;
}

/* ── Load game ───────────────────────────────────────── */
static int load_existing_game(void) {
    ui_clear();
    ui_header("LOAD GAME");
    save_list_files();
    char name[64];
    ui_get_str("\nEnter save name (blank to cancel)", name, 64);
    if (!name[0]) return 0;
    return load_game(&gs, name);
}

/* ── Title screen ────────────────────────────────────── */
static void title_screen(void) {
    ui_clear();
    printf(COL_CYAN COL_BOLD);
    printf("\n\n");
    printf("   ██╗  ██╗ ██████╗  ██████╗██╗  ██╗███████╗██╗   ██╗\n");
    printf("   ██║  ██║██╔═══██╗██╔════╝██║ ██╔╝██╔════╝╚██╗ ██╔╝\n");
    printf("   ███████║██║   ██║██║     █████╔╝ █████╗   ╚████╔╝ \n");
    printf("   ██╔══██║██║   ██║██║     ██╔═██╗ ██╔══╝    ╚██╔╝  \n");
    printf("   ██║  ██║╚██████╔╝╚██████╗██║  ██╗███████╗   ██║   \n");
    printf("   ╚═╝  ╚═╝ ╚═════╝  ╚═════╝╚═╝  ╚═╝╚══════╝   ╚═╝   \n");
    printf("\n");
    printf("           M A N A G E R   v1.0\n\n");
    printf(COL_RESET);
    printf(COL_WHITE "         The ultimate NHL management experience\n\n" COL_RESET);
}

int main(void) {
    srand((unsigned int)time(NULL));

    int running = 1;
    while (running) {
        title_screen();
        printf("  1. New Game\n");
        printf("  2. Load Game\n");
        printf("  0. Exit\n\n");

        int choice = ui_get_int("Choice", 0, 2);
        switch (choice) {
            case 0:
                printf(COL_CYAN "  Thanks for playing Hockey Manager!\n" COL_RESET);
                running = 0;
                break;
            case 1:
                if (new_game()) season_menu();
                break;
            case 2:
                if (load_existing_game()) season_menu();
                break;
        }
    }
    return 0;
}
