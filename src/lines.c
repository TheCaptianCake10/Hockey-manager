#include "lines.h"
#include "database.h"
#include "ui.h"
#include <stdio.h>
#include <string.h>


static void print_lines_summary(GameState *gs, int team_id) {
    Team *t = db_get_team(gs, team_id);
    if (!t) return;
    Lines *ln = &t->lines;

    printf(COL_CYAN "  FORWARD LINES\n" COL_RESET);
    printf("  %-4s  %-22s  %-22s  %-22s\n","Line","LW","C","RW");
    ui_separator();
    for (int line = 0; line < 4; line++) {
        printf("  L%d    ", line+1);
        for (int s = 0; s < 3; s++) {
            int pid = ln->forward_lines[line][s];
            Player *pl = db_get_player(gs, pid);
            if (pl) printf("%-22s", pl->last_name);
            else    printf("%-22s","(empty)");
        }
        printf("\n");
    }

    printf("\n" COL_CYAN "  DEFENSE PAIRS\n" COL_RESET);
    printf("  %-4s  %-22s  %-22s\n","Pair","LD","RD");
    ui_separator();
    for (int pair = 0; pair < 3; pair++) {
        printf("  D%d    ", pair+1);
        for (int s = 0; s < 2; s++) {
            int pid = ln->defense_pairs[pair][s];
            Player *pl = db_get_player(gs, pid);
            if (pl) printf("%-22s", pl->last_name);
            else    printf("%-22s","(empty)");
        }
        printf("\n");
    }

    printf("\n" COL_CYAN "  GOALIES\n" COL_RESET);
    Player *starter = db_get_player(gs, ln->starter);
    Player *backup  = db_get_player(gs, ln->backup);
    printf("  Starter: %-22s\n", starter ? starter->last_name : "(none)");
    printf("  Backup:  %-22s\n", backup  ? backup->last_name  : "(none)");

    printf("\n" COL_CYAN "  POWER PLAY\n" COL_RESET);
    for (int u = 0; u < 2; u++) {
        printf("  PP%d: ", u+1);
        for (int s = 0; s < 5; s++) {
            Player *pl = db_get_player(gs, ln->pp[u][s]);
            printf("%-14s", pl ? pl->last_name : "(empty)");
        }
        printf("\n");
    }

    printf("\n" COL_CYAN "  PENALTY KILL\n" COL_RESET);
    for (int u = 0; u < 2; u++) {
        printf("  PK%d: ", u+1);
        for (int s = 0; s < 4; s++) {
            Player *pl = db_get_player(gs, ln->pk[u][s]);
            printf("%-14s", pl ? pl->last_name : "(empty)");
        }
        printf("\n");
    }
    printf("\n");
}

/* List all available players of a given position group */
static void list_available(GameState *gs, Team *t, Position pos_filter, int allow_pos2 __attribute__((unused))) {
    printf("\n  Available %s:\n", pos_str(pos_filter));
    printf("  %-3s  %-4s  %-20s  OVR  Salary\n","#","POS","NAME");
    int idx = 1;
    for (int r = 0; r < t->roster_count; r++) {
        Player *pl = db_get_player(gs, t->roster[r]);
        if (!pl) continue;
        if (pl->injury == INJ_SEASON) continue;
        if (pl->position == pos_filter || (allow_pos2 && pl->position == (Position)allow_pos2))
            printf("  %-3d  %-4s  %-20s  %2d   $%dK\n",
                idx++, pos_str(pl->position), pl->last_name, pl->overall, pl->contract.salary_k);
    }
}


/* Edit a specific forward line */
static void edit_forward_line(GameState *gs, Team *t, int line_idx) {
    Lines *ln = &t->lines;
    printf(COL_BWHITE "\n  Editing Forward Line %d\n" COL_RESET, line_idx+1);

    const char *slot_desc[] = {"Left Wing (LW)","Center (C)","Right Wing (RW)"};
    Position slot_pos[] = {POS_LEFT_WING, POS_CENTER, POS_RIGHT_WING};

    for (int s = 0; s < 3; s++) {
        int cur = ln->forward_lines[line_idx][s];
        Player *cp = db_get_player(gs, cur);
        printf("  Current %-20s: %s\n", slot_desc[s], cp ? cp->last_name : "(empty)");
        list_available(gs, t, slot_pos[s], -1);
        printf("  0  (keep current)\n");

        /* Also show all forwards */
        printf("  Or pick any forward by roster number:\n");
        int all_fwd[16]; int nf = 0;
        for (int r = 0; r < t->roster_count; r++) {
            Player *pl = db_get_player(gs, t->roster[r]);
            if (!pl || pl->injury == INJ_SEASON) continue;
            if (pl->position == POS_CENTER || pl->position == POS_LEFT_WING || pl->position == POS_RIGHT_WING)
                all_fwd[nf++] = pl->id;
        }
        printf("  %-3s  %-4s  %-20s  OVR\n","#","POS","NAME");
        for (int i = 0; i < nf; i++) {
            Player *pl = db_get_player(gs, all_fwd[i]);
            printf("  %-3d  %-4s  %-20s  %2d\n", i+1, pos_str(pl->position), pl->last_name, pl->overall);
        }
        printf("  0  (keep current / empty)\n");
        int choice = ui_get_int("Select", 0, nf);
        if (choice > 0 && choice <= nf)
            ln->forward_lines[line_idx][s] = all_fwd[choice-1];
        else if (choice == 0 && cur == -1)
            ln->forward_lines[line_idx][s] = -1;
    }
}

static void edit_defense_pair(GameState *gs, Team *t, int pair_idx) {
    Lines *ln = &t->lines;
    printf(COL_BWHITE "\n  Editing Defense Pair %d\n" COL_RESET, pair_idx+1);

    int all_def[12]; int nd = 0;
    for (int r = 0; r < t->roster_count; r++) {
        Player *pl = db_get_player(gs, t->roster[r]);
        if (!pl || pl->injury == INJ_SEASON) continue;
        if (pl->position == POS_LEFT_DEFENSE || pl->position == POS_RIGHT_DEFENSE)
            all_def[nd++] = pl->id;
    }

    const char *slot_desc[] = {"Left Defense (LD)","Right Defense (RD)"};
    for (int s = 0; s < 2; s++) {
        int cur = ln->defense_pairs[pair_idx][s];
        Player *cp = db_get_player(gs, cur);
        printf("  Current %-20s: %s\n", slot_desc[s], cp ? cp->last_name : "(empty)");
        printf("  %-3s  %-4s  %-20s  OVR\n","#","POS","NAME");
        for (int i = 0; i < nd; i++) {
            Player *pl = db_get_player(gs, all_def[i]);
            printf("  %-3d  %-4s  %-20s  %2d\n", i+1, pos_str(pl->position), pl->last_name, pl->overall);
        }
        printf("  0  (keep current / empty)\n");
        int choice = ui_get_int("Select", 0, nd);
        if (choice > 0 && choice <= nd)
            ln->defense_pairs[pair_idx][s] = all_def[choice-1];
    }
}

static void edit_goalies(GameState *gs, Team *t) {
    Lines *ln = &t->lines;
    int all_g[4]; int ng = 0;
    for (int r = 0; r < t->roster_count; r++) {
        Player *pl = db_get_player(gs, t->roster[r]);
        if (!pl || pl->injury == INJ_SEASON) continue;
        if (pl->position == POS_GOALIE) all_g[ng++] = pl->id;
    }
    if (ng == 0) { printf(COL_RED "  No goalies available.\n" COL_RESET); return; }

    printf("  %-3s  %-20s  OVR  GAA   SV%%\n","#","NAME");
    for (int i = 0; i < ng; i++) {
        Player *pl = db_get_player(gs, all_g[i]);
        printf("  %-3d  %-20s  %2d   %.2f  .%03d\n",
            i+1, pl->last_name, pl->overall, pl->g_gaa, (int)(pl->g_sv_pct*1000));
    }

    printf("\n  Current starter: %s\n",
        db_get_player(gs, ln->starter) ? db_get_player(gs, ln->starter)->last_name : "(none)");
    int choice = ui_get_int("Select starter", 1, ng);
    ln->starter = all_g[choice-1];

    if (ng > 1) {
        printf("  Current backup: %s\n",
            db_get_player(gs, ln->backup) ? db_get_player(gs, ln->backup)->last_name : "(none)");
        choice = ui_get_int("Select backup", 1, ng);
        ln->backup = all_g[choice-1];
    }
}

void lines_show(GameState *gs, int team_id) {
    ui_clear();
    ui_header("LINES & TACTICS");
    Team *t = db_get_team(gs, team_id);
    if (!t) return;
    printf("  Team: " COL_BWHITE "%s %s" COL_RESET "  |  Tactic: " COL_YELLOW "%s\n\n" COL_RESET,
        t->city, t->name, TACTIC_NAMES[t->tactic]);
    print_lines_summary(gs, team_id);
}

void lines_menu(GameState *gs, int team_id) {
    int running = 1;
    while (running) {
        ui_clear();
        ui_header("MANAGE LINES");
        Team *t = db_get_team(gs, team_id);
        if (!t) return;
        print_lines_summary(gs, team_id);

        printf("  1. Edit Forward Line 1\n");
        printf("  2. Edit Forward Line 2\n");
        printf("  3. Edit Forward Line 3\n");
        printf("  4. Edit Forward Line 4\n");
        printf("  5. Edit Defense Pair 1\n");
        printf("  6. Edit Defense Pair 2\n");
        printf("  7. Edit Defense Pair 3\n");
        printf("  8. Edit Goalies\n");
        printf("  9. Auto-Set All Lines\n");
        printf("  0. Back\n\n");

        int choice = ui_get_int("Choice", 0, 9);
        switch (choice) {
            case 0: running = 0; break;
            case 1: case 2: case 3: case 4:
                edit_forward_line(gs, t, choice-1); break;
            case 5: case 6: case 7:
                edit_defense_pair(gs, t, choice-5); break;
            case 8: edit_goalies(gs, t); break;
            case 9:
                db_auto_set_lines(gs, team_id);
                printf(COL_GREEN "  Lines auto-set.\n" COL_RESET);
                ui_pause();
                break;
        }
    }
}
