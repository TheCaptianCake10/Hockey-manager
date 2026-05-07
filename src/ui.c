#include "ui.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

const char *POS_NAMES[POS_COUNT] = { "C","LW","RW","LD","RD","G" };

void ui_clear(void) {
    printf("\033[2J\033[H");
    fflush(stdout);
}

void ui_header(const char *title) {
    int len = (int)strlen(title);
    int total = 60;
    int pad = (total - len - 2) / 2;
    printf(COL_CYAN COL_BOLD);
    for (int i = 0; i < total; i++) printf("=");
    printf("\n");
    for (int i = 0; i < pad; i++) printf(" ");
    printf(" %s\n", title);
    for (int i = 0; i < total; i++) printf("=");
    printf(COL_RESET "\n\n");
}

void ui_separator(void) {
    printf(COL_CYAN);
    for (int i = 0; i < 60; i++) printf("-");
    printf(COL_RESET "\n");
}

void ui_pause(void) {
    printf("\n" COL_YELLOW "Press ENTER to continue..." COL_RESET);
    fflush(stdout);
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

int ui_get_int(const char *prompt, int lo, int hi) {
    char buf[32];
    int val;
    while (1) {
        printf(COL_YELLOW "%s [%d-%d]: " COL_RESET, prompt, lo, hi);
        fflush(stdout);
        if (!fgets(buf, sizeof(buf), stdin)) return lo;
        if (sscanf(buf, "%d", &val) == 1 && val >= lo && val <= hi)
            return val;
        printf(COL_RED "  Invalid – enter a number between %d and %d.\n" COL_RESET, lo, hi);
    }
}

void ui_get_str(const char *prompt, char *buf, int maxlen) {
    printf(COL_YELLOW "%s: " COL_RESET, prompt);
    fflush(stdout);
    if (fgets(buf, maxlen, stdin)) {
        buf[strcspn(buf, "\n")] = '\0';
    }
}

int ui_confirm(const char *prompt) {
    char buf[8];
    printf(COL_YELLOW "%s [y/N]: " COL_RESET, prompt);
    fflush(stdout);
    if (!fgets(buf, sizeof(buf), stdin)) return 0;
    return (buf[0] == 'y' || buf[0] == 'Y');
}

const char *pos_str(Position p) {
    if (p >= 0 && p < POS_COUNT) return POS_NAMES[p];
    return "??";
}

void print_player_row(const Player *pl, int show_contract) {
    if (!pl) return;
    char inj[8] = "";
    if (pl->injury != INJ_HEALTHY) {
        switch (pl->injury) {
            case INJ_DAY_TO_DAY: snprintf(inj,sizeof(inj),"DTD"); break;
            case INJ_WEEK:       snprintf(inj,sizeof(inj),"1WK"); break;
            case INJ_MONTH:      snprintf(inj,sizeof(inj),"1MO"); break;
            case INJ_SEASON:     snprintf(inj,sizeof(inj),"IR"); break;
            default: break;
        }
    }

    if (pl->position == POS_GOALIE) {
        printf("  %-3s  %-20s  OVR:%2d  Age:%2d  GAA:%.2f  SV%%:.%03d",
            pos_str(pl->position),
            pl->last_name,
            pl->overall, pl->age,
            pl->g_gaa,
            (int)(pl->g_sv_pct * 1000));
    } else {
        printf("  %-3s  %-20s  OVR:%2d  Age:%2d  G:%3d  A:%3d  Pts:%3d  +/-:%+3d",
            pos_str(pl->position),
            pl->last_name,
            pl->overall, pl->age,
            pl->goals, pl->assists, pl->goals + pl->assists,
            pl->plus_minus);
    }
    if (inj[0])
        printf(COL_RED "  [%s]" COL_RESET, inj);
    if (show_contract)
        printf("  $%dK x%dy", pl->contract.salary_k, pl->contract.years);
    printf("\n");
}

void print_player_detailed(const Player *pl) {
    if (!pl) return;
    ui_separator();
    printf(COL_BWHITE "  %s %s" COL_RESET "  |  %s  |  Age %d  |  OVR %d\n",
        pl->first_name, pl->last_name,
        pos_str(pl->position), pl->age, pl->overall);
    ui_separator();

    if (pl->position == POS_GOALIE) {
        printf("  Reflexes:    %2d    Positioning: %2d\n", pl->reflexes, pl->positioning_g);
        printf("  Rebound Ctl: %2d    Puck Hdl:    %2d\n", pl->rebound_ctrl, pl->puck_handling);
        printf("  Skating:     %2d    Endurance:   %2d\n", pl->skating, pl->endurance);
        printf("\n");
        printf("  GP:%3d  W:%3d  L:%3d  OTL:%3d  GAA:%.2f  SV%%.%03d\n",
            pl->g_gp, pl->g_wins, pl->g_losses, pl->g_otl,
            pl->g_gaa, (int)(pl->g_sv_pct*1000));
    } else {
        printf("  Skating:  %2d    Shooting: %2d    Passing:  %2d\n",
            pl->skating, pl->shooting, pl->passing);
        printf("  Defense:  %2d    Physical: %2d    Endurance:%2d\n",
            pl->defense, pl->physical, pl->endurance);
        printf("\n");
        printf("  GP:%3d  G:%3d  A:%3d  Pts:%3d  +/-:%+3d  PIM:%3d  SOG:%3d\n",
            pl->gp, pl->goals, pl->assists, pl->goals+pl->assists,
            pl->plus_minus, pl->pim, pl->shots);
    }
    printf("  Contract: $%dK x%d years", pl->contract.salary_k, pl->contract.years);
    if (pl->contract.no_trade) printf(" (NTC)");
    printf("\n");
    if (pl->injury != INJ_HEALTHY) {
        printf(COL_RED "  INJURED: ");
        switch (pl->injury) {
            case INJ_DAY_TO_DAY: printf("Day-to-Day"); break;
            case INJ_WEEK:       printf("~1 week (%d days)", pl->injury_days); break;
            case INJ_MONTH:      printf("~1 month (%d days)", pl->injury_days); break;
            case INJ_SEASON:     printf("Season-ending"); break;
            default: break;
        }
        printf(COL_RESET "\n");
    }
    printf("  Morale: %d/100    Fatigue: %d/100\n", pl->morale, pl->fatigue);
    ui_separator();
}

void print_team_record(const Team *t) {
    printf(COL_BWHITE "  %s %s (%s)" COL_RESET "  |  %d-%d-%d  |  %d pts  |  GF:%d  GA:%d\n",
        t->city, t->name, t->abbrev,
        t->wins, t->losses, t->otl,
        t->points, t->goals_for, t->goals_against);
}

void print_standings_row(const Team *t, int rank) {
    printf("  %2d. %-25s %3d-%3d-%3d  %3d pts  GF:%3d  GA:%3d  DIFF:%+3d\n",
        rank,
        t->name,
        t->wins, t->losses, t->otl,
        t->points,
        t->goals_for, t->goals_against,
        t->goals_for - t->goals_against);
}
