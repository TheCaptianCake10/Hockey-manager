#include "player.h"
#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* First/last name pools for procedural generation */
static const char *FIRST_NAMES[] = {
    "Alex","Eric","Ryan","Tyler","Jake","Cole","Kyle","Matt","Nick","Luke",
    "Josh","Adam","Mark","Jake","Cody","Sean","Brad","Jeff","Tim","Derek",
    "Pavel","Nikita","Andrei","Ivan","Sergei","Dmitri","Evgeni","Ilya","Anton","Viktor",
    "Nathan","Connor","Auston","Mitch","William","Brayden","Jason","Travis","Brady","Tim",
    "Erik","Jonas","Fredrik","Lars","Henrik","Marcus","Andreas","Stefan","Mikael","Karl",
    "Logan","Dylan","Owen","Carter","Mason","Ethan","Jacob","Liam","Noah","James",
    "Nico","Leon","Moritz","Philipp","Marc","Felix","Lukas","Max","Thomas","Julian",
    "Elias","Patrik","Rasmus","Mikko","Jesperi","Juuse","Jesse","Roope","Kaapo","Eeli",
    "Sebastian","Andrei","Juraj","Martin","Tomas","Peter","Marek","Lukas","Marian","Richard",
    "Matthew","Michael","Brandon","Brendan","Brett","Bryce","Blake","Brent","Barry","Ben"
};
static const int NUM_FIRST = (int)(sizeof(FIRST_NAMES)/sizeof(FIRST_NAMES[0]));

static const char *LAST_NAMES[] = {
    "Smith","Johnson","Brown","Davis","Wilson","Anderson","Taylor","Thomas","Jackson","White",
    "Harris","Martin","Thompson","Garcia","Martinez","Robinson","Clark","Rodriguez","Lewis","Lee",
    "Walker","Hall","Allen","Young","Hernandez","King","Wright","Lopez","Hill","Scott",
    "Green","Adams","Baker","Gonzalez","Nelson","Carter","Mitchell","Perez","Roberts","Turner",
    "Phillips","Campbell","Parker","Evans","Edwards","Collins","Stewart","Sanchez","Morris","Rogers",
    "Pastrnak","Marchand","Matthews","Marner","MacKinnon","McDavid","Draisaitl","Crosby","Ovechkin","Kucherov",
    "Hedman","Fox","Makar","Josi","Chabot","Ekblad","Pietrangelo","Karlsson","Burns","Doughty",
    "Andersen","Vasilevskiy","Shesterkin","Hellebuyck","Saros","Sorokin","Fleury","Gibson","Talbot","Binnington",
    "Barkov","Rantanen","Tkachuk","Robertson","Girard","Pettersson","Boeser","Scheifele","Connor","Aho",
    "Svechnikov","Hughes","Hischier","Couturier","Bergeron","Backstrom","Eller","Toews","Kane","Kopitar"
};
static const int NUM_LAST = (int)(sizeof(LAST_NAMES)/sizeof(LAST_NAMES[0]));

int player_calc_overall(const Player *pl) {
    if (pl->position == POS_GOALIE) {
        return (int)(pl->reflexes * 0.35 +
                     pl->positioning_g * 0.30 +
                     pl->rebound_ctrl  * 0.20 +
                     pl->puck_handling * 0.05 +
                     pl->skating       * 0.05 +
                     pl->endurance     * 0.05);
    }
    /* Weights differ by position */
    float w_sk, w_sh, w_pa, w_de, w_ph, w_en;
    switch (pl->position) {
        case POS_CENTER:
            w_sk=0.20f; w_sh=0.20f; w_pa=0.25f; w_de=0.20f; w_ph=0.05f; w_en=0.10f; break;
        case POS_LEFT_WING: case POS_RIGHT_WING:
            w_sk=0.20f; w_sh=0.30f; w_pa=0.20f; w_de=0.15f; w_ph=0.05f; w_en=0.10f; break;
        case POS_LEFT_DEFENSE: case POS_RIGHT_DEFENSE:
            w_sk=0.20f; w_sh=0.10f; w_pa=0.15f; w_de=0.35f; w_ph=0.10f; w_en=0.10f; break;
        default:
            w_sk=w_sh=w_pa=w_de=w_ph=w_en = 1.0f/6.0f;
    }
    return (int)(pl->skating   * w_sk +
                 pl->shooting  * w_sh +
                 pl->passing   * w_pa +
                 pl->defense   * w_de +
                 pl->physical  * w_ph +
                 pl->endurance * w_en);
}

void player_update_overall(Player *pl) {
    pl->overall = player_calc_overall(pl);
}

void player_calc_goalie_stats(Player *pl) {
    if (pl->g_gp == 0) { pl->g_gaa = 0.0f; pl->g_sv_pct = 0.0f; return; }
    int total_shots = pl->g_saves + pl->g_ga;
    pl->g_gaa    = (total_shots == 0) ? 0.0f : (float)pl->g_ga / pl->g_gp * 60.0f / 60.0f;
    /* simplified – just use raw per-game */
    pl->g_gaa    = (float)pl->g_ga / (float)pl->g_gp;
    pl->g_sv_pct = (total_shots == 0) ? 0.0f : (float)pl->g_saves / (float)total_shots;
}

void player_reset_season_stats(Player *pl) {
    pl->gp = pl->goals = pl->assists = pl->plus_minus = 0;
    pl->pim = pl->shots = pl->hits = pl->blocks = 0;
    pl->g_gp = pl->g_wins = pl->g_losses = pl->g_otl = 0;
    pl->g_saves = pl->g_ga = 0;
    pl->g_gaa = 0.0f; pl->g_sv_pct = 0.0f;
    pl->fatigue = 0;
}

static int rand_range(int lo, int hi) {
    if (lo >= hi) return lo;
    return lo + rand() % (hi - lo + 1);
}

void player_end_of_season_dev(Player *pl, int gp) {
    if (pl->age < 18 || pl->age > 40) return;

    /* Young players develop, veterans decline */
    int dev_mod = 0;
    if (pl->age <= 22)      dev_mod = rand_range(0, 3);
    else if (pl->age <= 27) dev_mod = rand_range(-1, 2);
    else if (pl->age <= 32) dev_mod = rand_range(-2, 1);
    else if (pl->age <= 36) dev_mod = rand_range(-3, 0);
    else                     dev_mod = rand_range(-4, -1);

    /* Only develop if played enough games */
    if (gp < 40) dev_mod -= 1;

    if (dev_mod == 0) return;

    /* Spread across attributes */
    if (pl->position == POS_GOALIE) {
        pl->reflexes      = CLAMP(pl->reflexes      + dev_mod, 40, 99);
        pl->positioning_g = CLAMP(pl->positioning_g + dev_mod, 40, 99);
        pl->rebound_ctrl  = CLAMP(pl->rebound_ctrl  + dev_mod, 40, 99);
    } else {
        if (pl->age <= 26) {
            /* Young: grow the weaker attributes toward potential */
            int growth = CLAMP(dev_mod, 0, pl->potential - pl->overall);
            pl->skating  = CLAMP(pl->skating  + (growth > 0 ? rand_range(0,1) : dev_mod), 40, 99);
            pl->shooting = CLAMP(pl->shooting + (growth > 0 ? rand_range(0,1) : dev_mod), 40, 99);
            pl->passing  = CLAMP(pl->passing  + (growth > 0 ? rand_range(0,1) : dev_mod), 40, 99);
            pl->defense  = CLAMP(pl->defense  + (growth > 0 ? rand_range(0,1) : dev_mod), 40, 99);
        } else {
            /* Older: one random attribute changes */
            int *attrs[6] = {
                &pl->skating,&pl->shooting,&pl->passing,
                &pl->defense,&pl->physical,&pl->endurance
            };
            int idx = rand() % 6;
            *attrs[idx] = CLAMP(*attrs[idx] + dev_mod, 40, 99);
        }
    }
    player_update_overall(pl);
}

void player_age_and_retire(GameState *gs, int *retired_ids, int *num_retired) {
    *num_retired = 0;
    for (int i = 0; i < gs->num_players; i++) {
        Player *pl = &gs->players[i];
        if (pl->team_id == -999) continue; /* already gone */
        pl->age++;
        pl->car_gp     += pl->gp;
        pl->car_goals  += pl->goals;
        pl->car_assists += pl->assists;
        pl->car_g_wins += pl->g_wins;

        /* Retirement check */
        int retire = 0;
        if (pl->age >= 42) retire = 1;
        else if (pl->age >= 38) retire = (rand() % 100 < 40);
        else if (pl->age >= 36) retire = (rand() % 100 < 15);
        else if (pl->age >= 34) retire = (rand() % 100 < 5);

        /* Poor players retire earlier if below 60 overall */
        if (!retire && pl->age >= 30 && pl->overall < 60) {
            retire = (rand() % 100 < 10);
        }

        if (retire) {
            if (retired_ids && *num_retired < 64)
                retired_ids[(*num_retired)++] = pl->id;
            /* Remove from team roster */
            if (pl->team_id >= 0 && pl->team_id < gs->num_teams) {
                Team *t = &gs->teams[pl->team_id];
                for (int r = 0; r < t->roster_count; r++) {
                    if (t->roster[r] == pl->id) {
                        t->roster[r] = t->roster[--t->roster_count];
                        t->roster[t->roster_count] = -1;
                        break;
                    }
                }
            }
            pl->team_id = -999; /* sentinel for "retired" */
        }
    }
}

void player_generate_rookie(Player *pl, int id, Position pos, int potential) {
    memset(pl, 0, sizeof(*pl));
    pl->id       = id;
    pl->age      = rand_range(18, 21);
    pl->position = pos;
    pl->team_id  = -1;
    pl->potential = potential;
    pl->morale    = rand_range(70, 90);
    pl->fatigue   = 0;
    pl->injury    = INJ_HEALTHY;

    strncpy(pl->first_name, FIRST_NAMES[rand() % NUM_FIRST], MAX_NAME_LEN-1);
    strncpy(pl->last_name,  LAST_NAMES[rand() % NUM_LAST],   MAX_NAME_LEN-1);

    /* Base ratings scaled to potential */
    int base_lo = CLAMP(potential - 25, 40, 65);
    int base_hi = CLAMP(potential - 10, 50, 75);

    if (pos == POS_GOALIE) {
        pl->reflexes      = rand_range(base_lo, base_hi);
        pl->positioning_g = rand_range(base_lo, base_hi);
        pl->rebound_ctrl  = rand_range(base_lo, base_hi);
        pl->puck_handling = rand_range(base_lo-10, base_hi-5);
        pl->skating       = rand_range(55, 70);
        pl->endurance     = rand_range(55, 75);
    } else {
        pl->skating  = rand_range(base_lo, base_hi);
        pl->shooting = rand_range(base_lo, base_hi);
        pl->passing  = rand_range(base_lo, base_hi);
        pl->defense  = rand_range(base_lo, base_hi);
        pl->physical = rand_range(base_lo, base_hi);
        pl->endurance= rand_range(55, 80);

        /* Tweak by position */
        if (pos == POS_LEFT_WING || pos == POS_RIGHT_WING)
            pl->shooting = CLAMP(pl->shooting + 5, 40, 99);
        if (pos == POS_CENTER)
            pl->passing  = CLAMP(pl->passing  + 5, 40, 99);
        if (pos == POS_LEFT_DEFENSE || pos == POS_RIGHT_DEFENSE)
            pl->defense  = CLAMP(pl->defense  + 8, 40, 99);
    }
    player_update_overall(pl);

    /* Entry-level contract */
    pl->contract.salary_k = NHL_MIN_SALARY_K + rand_range(0, 700);
    pl->contract.years    = rand_range(2, 3);
}

void player_generate_fa_pool(GameState *gs) {
    /* Walk all players, add free agents to the fa list */
    gs->num_free_agents = 0;
    for (int i = 0; i < gs->num_players; i++) {
        Player *pl = &gs->players[i];
        if (pl->team_id == -1) {
            gs->free_agents[gs->num_free_agents++] = pl->id;
        }
    }
}

void player_add_injury(Player *pl, int roll) {
    if (pl->injury != INJ_HEALTHY) return;
    if (roll < 60)      { pl->injury = INJ_DAY_TO_DAY; pl->injury_days = rand_range(1,3); }
    else if (roll < 80) { pl->injury = INJ_WEEK;        pl->injury_days = rand_range(5,10); }
    else if (roll < 93) { pl->injury = INJ_MONTH;       pl->injury_days = rand_range(20,40); }
    else                { pl->injury = INJ_SEASON;      pl->injury_days = 99; }
}
