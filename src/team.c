#include "team.h"
#include "database.h"
#include "ui.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int team_add_player(GameState *gs, int team_id, int player_id) {
    Team *t = db_get_team(gs, team_id);
    if (!t || t->roster_count >= ROSTER_SIZE) return 0;
    for (int r = 0; r < t->roster_count; r++)
        if (t->roster[r] == player_id) return 1; /* already on team */
    t->roster[t->roster_count++] = player_id;
    return 1;
}

int team_remove_player(GameState *gs, int team_id, int player_id) {
    Team *t = db_get_team(gs, team_id);
    if (!t) return 0;
    for (int r = 0; r < t->roster_count; r++) {
        if (t->roster[r] == player_id) {
            t->roster[r] = t->roster[--t->roster_count];
            t->roster[t->roster_count] = -1;
            return 1;
        }
    }
    return 0;
}

int team_can_afford(const GameState *gs, int team_id, int salary_k) {
    if (team_id < 0 || team_id >= gs->num_teams) return 0;
    return gs->teams[team_id].cap_space_k >= salary_k;
}

int team_sign_free_agent(GameState *gs, int team_id, int player_id,
                         int salary_k, int years) {
    Player *pl = db_get_player(gs, player_id);
    Team   *t  = db_get_team(gs, team_id);
    if (!pl || !t) return 0;
    if (pl->team_id != -1) return 0;            /* not a free agent */
    if (!team_can_afford(gs, team_id, salary_k)) return 0;
    if (!team_add_player(gs, team_id, player_id)) return 0;

    pl->team_id          = team_id;
    pl->contract.salary_k = salary_k;
    pl->contract.years    = years;
    pl->contract.no_trade = 0;

    /* Update cap */
    t->salary_total_k += salary_k;
    t->cap_space_k    -= salary_k;

    /* Remove from free agent list */
    for (int i = 0; i < gs->num_free_agents; i++) {
        if (gs->free_agents[i] == player_id) {
            gs->free_agents[i] = gs->free_agents[--gs->num_free_agents];
            break;
        }
    }
    return 1;
}

void team_release_player(GameState *gs, int team_id, int player_id) {
    Player *pl = db_get_player(gs, player_id);
    Team   *t  = db_get_team(gs, team_id);
    if (!pl || !t) return;
    if (pl->contract.no_trade) return; /* can't release NTC */

    team_remove_player(gs, team_id, player_id);

    /* Cap hit stays but player becomes free agent */
    /* (simplified: just remove from cap) */
    t->salary_total_k -= pl->contract.salary_k;
    t->cap_space_k    += pl->contract.salary_k;

    pl->team_id = -1;

    /* Add to free agent list */
    if (gs->num_free_agents < MAX_PLAYERS)
        gs->free_agents[gs->num_free_agents++] = player_id;
}

int team_trade_player(GameState *gs, int from_team, int to_team, int player_id) {
    Player *pl = db_get_player(gs, player_id);
    if (!pl || pl->contract.no_trade) return 0;
    if (!team_can_afford(gs, to_team, pl->contract.salary_k)) return 0;

    team_remove_player(gs, from_team, player_id);
    Team *ft = db_get_team(gs, from_team);
    if (ft) { ft->salary_total_k -= pl->contract.salary_k; ft->cap_space_k += pl->contract.salary_k; }

    team_add_player(gs, to_team, player_id);
    Team *tt = db_get_team(gs, to_team);
    if (tt) { tt->salary_total_k += pl->contract.salary_k; tt->cap_space_k -= pl->contract.salary_k; }

    pl->team_id = to_team;
    return 1;
}

void team_expire_contracts(GameState *gs) {
    for (int i = 0; i < gs->num_players; i++) {
        Player *pl = &gs->players[i];
        if (pl->team_id == -999) continue;
        if (pl->contract.years > 0) pl->contract.years--;
        if (pl->contract.years == 0 && pl->team_id >= 0) {
            /* Becomes a free agent */
            int tid = pl->team_id;
            team_release_player(gs, tid, pl->id);
        }
    }
}

void team_update_points(Team *t) {
    t->points = t->wins * 2 + t->otl;
}

void team_show_roster(GameState *gs, int team_id) {
    Team *t = db_get_team(gs, team_id);
    if (!t) return;
    ui_header("ROSTER");
    printf(COL_BWHITE "  %s %s  |  Cap: $%dK / $%dK  |  Space: $%dK\n\n" COL_RESET,
        t->city, t->name,
        t->salary_total_k,
        gs->num_leagues > 0 ? gs->leagues[0].salary_cap_k : NHL_SALARY_CAP_K,
        t->cap_space_k);

    const char *sections[] = {"CENTERS","LEFT WINGS","RIGHT WINGS","LEFT DEFENSE","RIGHT DEFENSE","GOALIES"};
    for (int pos = 0; pos < POS_COUNT; pos++) {
        printf(COL_CYAN "  -- %s --\n" COL_RESET, sections[pos]);
        for (int r = 0; r < t->roster_count; r++) {
            Player *pl = db_get_player(gs, t->roster[r]);
            if (pl && pl->position == (Position)pos)
                print_player_row(pl, 1);
        }
        printf("\n");
    }
}

void team_show_finances(const GameState *gs, int team_id) {
    if (team_id < 0 || team_id >= gs->num_teams) return;
    const Team *t = &gs->teams[team_id];
    int cap = gs->num_leagues > 0 ? gs->leagues[0].salary_cap_k : NHL_SALARY_CAP_K;
    ui_header("TEAM FINANCES");
    printf("  %-28s  %s\n", "Salary Cap:", "");
    printf("  %-28s  $%dK ($%.1fM)\n", "Cap Ceiling:", cap, cap/1000.0f);
    printf("  %-28s  $%dK ($%.1fM)\n", "Current Payroll:", t->salary_total_k, t->salary_total_k/1000.0f);
    printf("  %-28s  $%dK ($%.1fM)\n\n", "Cap Space:",  t->cap_space_k, t->cap_space_k/1000.0f);
    printf("  %-28s  $%dM\n", "Team Budget:", t->budget_m);

    printf("\n  %s  %-20s  %-5s  %s\n","POS","PLAYER","OVR","CONTRACT");
    ui_separator();

    /* Sort by salary descending */
    int sorted[ROSTER_SIZE], sc = 0;
    for (int r = 0; r < t->roster_count; r++)
        sorted[sc++] = t->roster[r];
    for (int i = 1; i < sc; i++) {
        int key = sorted[i], j = i-1;
        Player *kp = db_get_player((GameState*)gs, key);
        while (j >= 0) {
            Player *jp = db_get_player((GameState*)gs, sorted[j]);
            if (jp && kp && jp->contract.salary_k < kp->contract.salary_k) {
                sorted[j+1] = sorted[j]; j--;
            } else break;
        }
        sorted[j+1] = key;
    }

    for (int i = 0; i < sc; i++) {
        Player *pl = db_get_player((GameState*)gs, sorted[i]);
        if (!pl) continue;
        printf("  %-3s  %-20s  %2d     $%dK x%d yr%s\n",
            pos_str(pl->position),
            pl->last_name, pl->overall,
            pl->contract.salary_k, pl->contract.years,
            pl->contract.years > 1 ? "s" : "");
    }
}
