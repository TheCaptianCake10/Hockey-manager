#ifndef TYPES_H
#define TYPES_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>

/* ── Limits ─────────────────────────────────────────── */
#define MAX_LEAGUES       8
#define MAX_CONFERENCES   16
#define MAX_DIVISIONS     32
#define MAX_TEAMS         64
#define MAX_PLAYERS       2000
#define MAX_SCHEDULE      1400   /* 32*82/2 = 1312 + buffer */
#define ROSTER_SIZE       25
#define MAX_NAME_LEN      48
#define MAX_CITY_LEN      48
#define MAX_ABBREV_LEN    8
#define MAX_ARENA_LEN     64

#define NHL_SALARY_CAP_K  88000  /* $88M in thousands */
#define NHL_MIN_SALARY_K  775    /* $775K minimum      */

/* ── Positions ──────────────────────────────────────── */
typedef enum {
    POS_CENTER        = 0,
    POS_LEFT_WING     = 1,
    POS_RIGHT_WING    = 2,
    POS_LEFT_DEFENSE  = 3,
    POS_RIGHT_DEFENSE = 4,
    POS_GOALIE        = 5,
    POS_COUNT         = 6
} Position;

extern const char *POS_NAMES[POS_COUNT];

/* ── Contract ───────────────────────────────────────── */
typedef struct {
    int salary_k;      /* salary in $thousands          */
    int years;         /* years remaining               */
    int no_trade;      /* no-trade clause               */
} Contract;

/* ── Player ─────────────────────────────────────────── */
typedef enum {
    INJ_HEALTHY   = 0,
    INJ_DAY_TO_DAY,
    INJ_WEEK,
    INJ_MONTH,
    INJ_SEASON
} InjuryStatus;

typedef struct {
    int  id;
    char first_name[MAX_NAME_LEN];
    char last_name[MAX_NAME_LEN];
    int  age;
    Position position;
    int  team_id;          /* -1 = free agent              */

    /* Skater attributes 1-99 */
    int  skating;
    int  shooting;
    int  passing;
    int  defense;
    int  physical;
    int  endurance;

    /* Goalie-specific 1-99 */
    int  reflexes;
    int  positioning_g;
    int  rebound_ctrl;
    int  puck_handling;

    int  overall;           /* computed on load/update      */
    int  potential;         /* hidden growth ceiling 1-99   */

    Contract contract;

    /* Status */
    InjuryStatus injury;
    int  injury_days;
    int  morale;            /* 1-100                        */
    int  fatigue;           /* 0-100 (100 = exhausted)      */

    /* Season skater stats */
    int  gp;
    int  goals;
    int  assists;
    int  plus_minus;
    int  pim;
    int  shots;
    int  hits;
    int  blocks;

    /* Season goalie stats */
    int  g_gp;
    int  g_wins;
    int  g_losses;
    int  g_otl;
    int  g_saves;
    int  g_ga;
    float g_gaa;
    float g_sv_pct;

    /* Career */
    int  car_gp;
    int  car_goals;
    int  car_assists;
    int  car_g_wins;
} Player;

/* ── Lines ──────────────────────────────────────────── */
typedef struct {
    /* [line 0-3][0=LW,1=C,2=RW] = player_id or -1 */
    int forward_lines[4][3];
    /* [pair 0-2][0=LD,1=RD] = player_id or -1      */
    int defense_pairs[3][2];
    int starter;           /* goalie player_id or -1       */
    int backup;
    /* Power play: 2 units of 5 skaters each         */
    int pp[2][5];
    /* Penalty kill: 2 units of 4 skaters each       */
    int pk[2][4];
} Lines;

/* ── Tactics ────────────────────────────────────────── */
typedef enum {
    TACTIC_BALANCED    = 0,
    TACTIC_OFFENSIVE   = 1,
    TACTIC_DEFENSIVE   = 2,
    TACTIC_TRAP        = 3,
    TACTIC_CYCLE       = 4,
    TACTIC_DUMP_CHASE  = 5,
    TACTIC_COUNT       = 6
} Tactic;

extern const char *TACTIC_NAMES[TACTIC_COUNT];
extern const char *TACTIC_DESC[TACTIC_COUNT];

/* ── Team ───────────────────────────────────────────── */
typedef struct {
    int  id;
    char city[MAX_CITY_LEN];
    char name[MAX_NAME_LEN];
    char abbrev[MAX_ABBREV_LEN];
    char arena[MAX_ARENA_LEN];
    int  division_id;
    int  budget_m;           /* spending budget millions     */
    int  roster[ROSTER_SIZE];/* player_ids (-1 = empty)      */
    int  roster_count;
    Lines lines;
    Tactic tactic;

    /* Season record */
    int  wins;
    int  losses;
    int  otl;                /* overtime/shootout losses     */
    int  goals_for;
    int  goals_against;
    int  points;             /* 2*W + OTL                    */

    /* Finances (thousands) */
    int  salary_total_k;
    int  cap_space_k;
} Team;

/* ── Org structure ──────────────────────────────────── */
typedef struct {
    int  id;
    char name[MAX_NAME_LEN];
    int  conference_id;
} Division;

typedef struct {
    int  id;
    char name[MAX_NAME_LEN];
    int  league_id;
} Conference;

typedef struct {
    int  id;
    char name[MAX_NAME_LEN];
    char abbrev[MAX_ABBREV_LEN];
    int  salary_cap_k;
    int  num_teams;
    int  team_ids[32];
} League;

/* ── Schedule ───────────────────────────────────────── */
typedef struct {
    int  home_id;
    int  away_id;
    int  home_score;
    int  away_score;
    int  played;
    int  day;                /* season day 1..186            */
    int  overtime;
    int  shootout;
} ScheduleGame;

typedef struct {
    int          season_year;
    int          league_id;
    ScheduleGame games[MAX_SCHEDULE];
    int          num_games;
    int          current_day;
    int          regular_season_days;
    int          playoffs_started;
    int          season_over;
    int          champion_id;        /* -1 = none yet          */
} Season;

/* ── Draft prospect ─────────────────────────────────── */
typedef struct {
    char first_name[MAX_NAME_LEN];
    char last_name[MAX_NAME_LEN];
    Position position;
    int  overall;
    int  potential;
} Prospect;

/* ── Master game state ──────────────────────────────── */
typedef struct {
    League      leagues[MAX_LEAGUES];
    int         num_leagues;
    Conference  conferences[MAX_CONFERENCES];
    int         num_conferences;
    Division    divisions[MAX_DIVISIONS];
    int         num_divisions;
    Team        teams[MAX_TEAMS];
    int         num_teams;
    Player      players[MAX_PLAYERS];
    int         num_players;

    int  player_team_id;     /* human-controlled team        */
    Season season;
    int  year;
    int  next_player_id;
    char save_name[64];

    /* Draft board */
    Prospect draft_class[64];
    int      draft_count;
    int      draft_order[32];/* team ids in draft order      */
    int      draft_pick;     /* current pick 0-based         */

    /* Free agent pool: player IDs */
    int  free_agents[MAX_PLAYERS];
    int  num_free_agents;
} GameState;

/* ── Helper macros ──────────────────────────────────── */
#define CLAMP(v,lo,hi) ((v)<(lo)?(lo):(v)>(hi)?(hi):(v))
#define ARRAY_LEN(a)   (sizeof(a)/sizeof(a[0]))

#endif /* TYPES_H */
