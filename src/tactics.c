#include "tactics.h"
#include "database.h"
#include "ui.h"
#include <stdio.h>

const char *TACTIC_NAMES[TACTIC_COUNT] = {
    "Balanced","Offensive","Defensive",
    "Neutral Zone Trap","Forecheck Cycle","Dump & Chase"
};

const char *TACTIC_DESC[TACTIC_COUNT] = {
    "Balanced risk/reward",
    "+shots, -defense. High-risk, high-reward",
    "-shots, +defense. Protect the lead",
    "Collapse in neutral zone. Fewer shots both ways",
    "Sustained pressure. Better possession",
    "Physical game. More hits, board battles"
};

/* Modifiers relative to BALANCED baseline */
float tactics_shot_mod_for(Tactic t) {
    switch (t) {
        case TACTIC_OFFENSIVE:  return 1.20f;
        case TACTIC_DEFENSIVE:  return 0.85f;
        case TACTIC_TRAP:       return 0.80f;
        case TACTIC_CYCLE:      return 1.05f;
        case TACTIC_DUMP_CHASE: return 0.95f;
        default:                return 1.00f;
    }
}

float tactics_shot_mod_against(Tactic t) {
    switch (t) {
        case TACTIC_OFFENSIVE:  return 1.15f;
        case TACTIC_DEFENSIVE:  return 0.80f;
        case TACTIC_TRAP:       return 0.75f;
        case TACTIC_CYCLE:      return 0.95f;
        case TACTIC_DUMP_CHASE: return 1.05f;
        default:                return 1.00f;
    }
}

float tactics_scoring_mod(Tactic t) {
    switch (t) {
        case TACTIC_OFFENSIVE:  return 1.10f;
        case TACTIC_DEFENSIVE:  return 0.90f;
        case TACTIC_TRAP:       return 0.85f;
        case TACTIC_CYCLE:      return 1.05f;
        case TACTIC_DUMP_CHASE: return 0.95f;
        default:                return 1.00f;
    }
}

float tactics_physical_mod(Tactic t) {
    switch (t) {
        case TACTIC_DUMP_CHASE: return 1.40f;
        case TACTIC_DEFENSIVE:  return 1.10f;
        case TACTIC_OFFENSIVE:  return 0.85f;
        default:                return 1.00f;
    }
}

float tactics_penalty_mod(Tactic t) {
    switch (t) {
        case TACTIC_DUMP_CHASE: return 1.25f;
        case TACTIC_OFFENSIVE:  return 1.10f;
        default:                return 1.00f;
    }
}

void tactics_show(int team_id, const GameState *gs) {
    if (team_id < 0 || team_id >= gs->num_teams) return;
    const Team *t = &gs->teams[team_id];
    printf(COL_BWHITE "  Current Tactic: " COL_YELLOW "%s\n" COL_RESET,
        TACTIC_NAMES[t->tactic]);
    printf("  %s\n\n", TACTIC_DESC[t->tactic]);
}

void tactics_menu(GameState *gs, int team_id) {
    int running = 1;
    while (running) {
        ui_clear();
        ui_header("SET TACTICS");
        tactics_show(team_id, gs);

        printf("  Choose a tactic:\n\n");
        for (int i = 0; i < TACTIC_COUNT; i++)
            printf("  %d. %-25s - %s\n", i+1, TACTIC_NAMES[i], TACTIC_DESC[i]);
        printf("  0. Back\n\n");

        int choice = ui_get_int("Choice", 0, TACTIC_COUNT);
        if (choice == 0) { running = 0; break; }
        gs->teams[team_id].tactic = (Tactic)(choice-1);
        printf(COL_GREEN "  Tactic set to: %s\n" COL_RESET, TACTIC_NAMES[choice-1]);
        ui_pause();
        running = 0;
    }
}
