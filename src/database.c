#include "database.h"
#include "player.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ── Trim whitespace ─────────────────────────────────── */
static void trim(char *s) {
    char *p = s + strlen(s) - 1;
    while (p >= s && (*p == '\n' || *p == '\r' || *p == ' ')) *p-- = '\0';
    while (*s == ' ') memmove(s, s+1, strlen(s));
}

/* ── CSV field parser ────────────────────────────────── */
static int csv_next(const char *line, int *pos, char *field, int maxf) {
    int i = 0, p = *pos;
    if (!line[p]) return 0;
    while (line[p] && line[p] != ',' && line[p] != '\n' && line[p] != '\r') {
        if (i < maxf-1) field[i++] = line[p];
        p++;
    }
    field[i] = '\0';
    trim(field);
    *pos = (line[p] == ',') ? p+1 : p;
    return 1;
}

/* ── Load leagues.csv ───────────────────────────────── */
static int load_leagues(GameState *gs, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr,"Cannot open %s\n",path); return 0; }
    char line[256];
    fgets(line, sizeof(line), f); /* skip header */
    int count = 0;
    while (fgets(line, sizeof(line), f) && count < MAX_LEAGUES) {
        int pos = 0; char fld[64];
        League *lg = &gs->leagues[count];
        memset(lg, 0, sizeof(*lg));
        csv_next(line,&pos,fld,64); lg->id = atoi(fld);
        csv_next(line,&pos,lg->name,MAX_NAME_LEN);
        csv_next(line,&pos,lg->abbrev,MAX_ABBREV_LEN);
        csv_next(line,&pos,fld,64); lg->salary_cap_k = atoi(fld);
        count++;
    }
    fclose(f);
    gs->num_leagues = count;
    return count;
}

/* ── Load conferences.csv ───────────────────────────── */
static int load_conferences(GameState *gs, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr,"Cannot open %s\n",path); return 0; }
    char line[256];
    fgets(line, sizeof(line), f);
    int count = 0;
    while (fgets(line, sizeof(line), f) && count < MAX_CONFERENCES) {
        int pos = 0; char fld[64];
        Conference *c = &gs->conferences[count];
        csv_next(line,&pos,fld,64); c->id = atoi(fld);
        csv_next(line,&pos,c->name,MAX_NAME_LEN);
        csv_next(line,&pos,fld,64); c->league_id = atoi(fld);
        count++;
    }
    fclose(f);
    gs->num_conferences = count;
    return count;
}

/* ── Load divisions.csv ─────────────────────────────── */
static int load_divisions(GameState *gs, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr,"Cannot open %s\n",path); return 0; }
    char line[256];
    fgets(line, sizeof(line), f);
    int count = 0;
    while (fgets(line, sizeof(line), f) && count < MAX_DIVISIONS) {
        int pos = 0; char fld[64];
        Division *d = &gs->divisions[count];
        csv_next(line,&pos,fld,64); d->id = atoi(fld);
        csv_next(line,&pos,d->name,MAX_NAME_LEN);
        csv_next(line,&pos,fld,64); d->conference_id = atoi(fld);
        count++;
    }
    fclose(f);
    gs->num_divisions = count;
    return count;
}

/* ── Load teams.csv ─────────────────────────────────── */
static int load_teams(GameState *gs, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr,"Cannot open %s\n",path); return 0; }
    char line[512];
    fgets(line, sizeof(line), f);
    int count = 0;
    while (fgets(line, sizeof(line), f) && count < MAX_TEAMS) {
        int pos = 0; char fld[128];
        Team *t = &gs->teams[count];
        memset(t, 0, sizeof(*t));
        for (int r = 0; r < ROSTER_SIZE; r++) t->roster[r] = -1;
        /* init lines to -1 */
        for (int r=0;r<4;r++) for(int c=0;c<3;c++) t->lines.forward_lines[r][c]=-1;
        for (int r=0;r<3;r++) for(int c=0;c<2;c++) t->lines.defense_pairs[r][c]=-1;
        t->lines.starter = t->lines.backup = -1;
        for (int u=0;u<2;u++) { for(int x=0;x<5;x++) t->lines.pp[u][x]=-1; for(int x=0;x<4;x++) t->lines.pk[u][x]=-1; }
        t->tactic = TACTIC_BALANCED;

        csv_next(line,&pos,fld,128); t->id = atoi(fld);
        csv_next(line,&pos,t->city,MAX_CITY_LEN);
        csv_next(line,&pos,t->name,MAX_NAME_LEN);
        csv_next(line,&pos,t->abbrev,MAX_ABBREV_LEN);
        csv_next(line,&pos,t->arena,MAX_ARENA_LEN);
        csv_next(line,&pos,fld,128); t->division_id = atoi(fld);
        csv_next(line,&pos,fld,128); t->budget_m = atoi(fld);
        count++;
    }
    fclose(f);
    gs->num_teams = count;
    /* Assign teams to leagues via division->conference->league */
    for (int li = 0; li < gs->num_leagues; li++) gs->leagues[li].num_teams = 0;
    for (int ti = 0; ti < count; ti++) {
        Team *t = &gs->teams[ti];
        for (int di = 0; di < gs->num_divisions; di++) {
            if (gs->divisions[di].id == t->division_id) {
                int conf_id = gs->divisions[di].conference_id;
                for (int ci = 0; ci < gs->num_conferences; ci++) {
                    if (gs->conferences[ci].id == conf_id) {
                        int lid = gs->conferences[ci].league_id;
                        for (int li = 0; li < gs->num_leagues; li++) {
                            if (gs->leagues[li].id == lid) {
                                League *lg = &gs->leagues[li];
                                if (lg->num_teams < 32)
                                    lg->team_ids[lg->num_teams++] = t->id;
                            }
                        }
                        break;
                    }
                }
                break;
            }
        }
    }
    return count;
}

static Position parse_pos(const char *s) {
    if (!strcmp(s,"C"))  return POS_CENTER;
    if (!strcmp(s,"LW")) return POS_LEFT_WING;
    if (!strcmp(s,"RW")) return POS_RIGHT_WING;
    if (!strcmp(s,"LD")) return POS_LEFT_DEFENSE;
    if (!strcmp(s,"RD")) return POS_RIGHT_DEFENSE;
    if (!strcmp(s,"G"))  return POS_GOALIE;
    return POS_CENTER;
}

/* ── Load players.csv ───────────────────────────────── */
/* Format: id,first,last,age,pos,team_abbrev,
           skating,shooting,passing,defense,physical,endurance,
           reflexes,positioning,rebound,puck_handling,
           potential,salary_k,contract_years[,no_trade] */
static int load_players(GameState *gs, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr,"Cannot open %s\n",path); return 0; }
    char line[512];
    fgets(line, sizeof(line), f);
    int count = 0;
    while (fgets(line, sizeof(line), f) && count < MAX_PLAYERS) {
        int pos = 0; char fld[128];
        Player *pl = &gs->players[count];
        memset(pl, 0, sizeof(*pl));
        pl->morale = 80; pl->fatigue = 0; pl->injury = INJ_HEALTHY;

        csv_next(line,&pos,fld,128); pl->id = atoi(fld);
        csv_next(line,&pos,pl->first_name,MAX_NAME_LEN);
        csv_next(line,&pos,pl->last_name,MAX_NAME_LEN);
        csv_next(line,&pos,fld,128); pl->age = atoi(fld);
        csv_next(line,&pos,fld,128); pl->position = parse_pos(fld);

        /* team abbrev -> team_id */
        char abbrev[MAX_ABBREV_LEN];
        csv_next(line,&pos,abbrev,MAX_ABBREV_LEN);
        Team *t = db_get_team_by_abbrev(gs, abbrev);
        if (t) {
            pl->team_id = t->id;
            if (t->roster_count < ROSTER_SIZE) {
                t->roster[t->roster_count++] = pl->id;
            }
        } else {
            pl->team_id = -1; /* free agent */
        }

        csv_next(line,&pos,fld,128); pl->skating      = atoi(fld);
        csv_next(line,&pos,fld,128); pl->shooting      = atoi(fld);
        csv_next(line,&pos,fld,128); pl->passing       = atoi(fld);
        csv_next(line,&pos,fld,128); pl->defense       = atoi(fld);
        csv_next(line,&pos,fld,128); pl->physical      = atoi(fld);
        csv_next(line,&pos,fld,128); pl->endurance     = atoi(fld);
        csv_next(line,&pos,fld,128); pl->reflexes      = atoi(fld);
        csv_next(line,&pos,fld,128); pl->positioning_g = atoi(fld);
        csv_next(line,&pos,fld,128); pl->rebound_ctrl  = atoi(fld);
        csv_next(line,&pos,fld,128); pl->puck_handling = atoi(fld);
        csv_next(line,&pos,fld,128); pl->potential     = atoi(fld);
        csv_next(line,&pos,fld,128); pl->contract.salary_k  = atoi(fld);
        csv_next(line,&pos,fld,128); pl->contract.years     = atoi(fld);
        if (csv_next(line,&pos,fld,128)) pl->contract.no_trade = atoi(fld);
        player_update_overall(pl);

        if (pl->id >= gs->next_player_id) gs->next_player_id = pl->id + 1;
        count++;
    }
    fclose(f);
    gs->num_players = count;
    return count;
}

/* ── Public API ─────────────────────────────────────── */
int db_load_all(GameState *gs, const char *data_dir) {
    char path[256];
    memset(gs, 0, sizeof(*gs));
    gs->next_player_id = 1;
    gs->player_team_id = -1;

    snprintf(path,sizeof(path),"%s/leagues.csv",data_dir);
    if (!load_leagues(gs,path)) return 0;
    snprintf(path,sizeof(path),"%s/conferences.csv",data_dir);
    if (!load_conferences(gs,path)) return 0;
    snprintf(path,sizeof(path),"%s/divisions.csv",data_dir);
    if (!load_divisions(gs,path)) return 0;
    snprintf(path,sizeof(path),"%s/teams.csv",data_dir);
    if (!load_teams(gs,path)) return 0;
    snprintf(path,sizeof(path),"%s/players.csv",data_dir);
    if (!load_players(gs,path)) return 0;

    db_compute_all_overalls(gs);
    db_compute_cap_space(gs);
    return 1;
}

void db_compute_all_overalls(GameState *gs) {
    for (int i = 0; i < gs->num_players; i++)
        player_update_overall(&gs->players[i]);
}

void db_compute_cap_space(GameState *gs) {
    /* Zero out totals */
    for (int i = 0; i < gs->num_teams; i++) {
        gs->teams[i].salary_total_k = 0;
    }
    for (int i = 0; i < gs->num_players; i++) {
        Player *pl = &gs->players[i];
        if (pl->team_id >= 0 && pl->team_id < gs->num_teams) {
            gs->teams[pl->team_id].salary_total_k += pl->contract.salary_k;
        }
    }
    /* Find league cap */
    int cap_k = NHL_SALARY_CAP_K;
    if (gs->num_leagues > 0) cap_k = gs->leagues[0].salary_cap_k;
    for (int i = 0; i < gs->num_teams; i++) {
        gs->teams[i].cap_space_k = cap_k - gs->teams[i].salary_total_k;
    }
}

void db_build_free_agent_list(GameState *gs) {
    gs->num_free_agents = 0;
    for (int i = 0; i < gs->num_players; i++) {
        if (gs->players[i].team_id == -1 && gs->players[i].team_id != -999)
            gs->free_agents[gs->num_free_agents++] = gs->players[i].id;
    }
}

Player *db_get_player(GameState *gs, int id) {
    for (int i = 0; i < gs->num_players; i++)
        if (gs->players[i].id == id) return &gs->players[i];
    return NULL;
}

Team *db_get_team_by_abbrev(GameState *gs, const char *abbrev) {
    for (int i = 0; i < gs->num_teams; i++)
        if (!strcmp(gs->teams[i].abbrev, abbrev)) return &gs->teams[i];
    return NULL;
}

Team *db_get_team(GameState *gs, int id) {
    for (int i = 0; i < gs->num_teams; i++)
        if (gs->teams[i].id == id) return &gs->teams[i];
    return NULL;
}

int db_find_division_id(GameState *gs, const char *name) {
    for (int i = 0; i < gs->num_divisions; i++)
        if (!strcmp(gs->divisions[i].name, name)) return gs->divisions[i].id;
    return -1;
}

int db_find_conference_id(GameState *gs, const char *name) {
    for (int i = 0; i < gs->num_conferences; i++)
        if (!strcmp(gs->conferences[i].name, name)) return gs->conferences[i].id;
    return -1;
}

/* ── Fill rosters that are short with generated players ─ */
void db_fill_short_rosters(GameState *gs) {
    static const Position pos_pool[20] = {
        POS_CENTER, POS_LEFT_WING, POS_RIGHT_WING,
        POS_LEFT_WING, POS_RIGHT_WING, POS_CENTER,
        POS_LEFT_DEFENSE, POS_RIGHT_DEFENSE, POS_LEFT_DEFENSE, POS_RIGHT_DEFENSE,
        POS_CENTER, POS_LEFT_WING, POS_RIGHT_WING, POS_LEFT_DEFENSE, POS_RIGHT_DEFENSE,
        POS_LEFT_WING, POS_RIGHT_WING, POS_CENTER, POS_LEFT_DEFENSE, POS_GOALIE
    };
    for (int ti = 0; ti < gs->num_teams; ti++) {
        Team *t = &gs->teams[ti];
        /* count goalies and skaters */
        int goalies = 0, slot = 0;
        for (int r = 0; r < t->roster_count; r++) {
            Player *pl = db_get_player(gs, t->roster[r]);
            if (pl && pl->position == POS_GOALIE) goalies++;
        }
        /* Need at least 18 skaters + 2 goalies = 20 */
        while (t->roster_count < 20 && gs->num_players < MAX_PLAYERS) {
            Player *pl = &gs->players[gs->num_players];
            Position p;
            if (goalies < 2) { p = POS_GOALIE; goalies++; }
            else { p = pos_pool[slot % 18]; slot++; }
            int pot = 60 + rand() % 25;
            player_generate_rookie(pl, gs->next_player_id++, p, pot);
            /* Adjust to be a veteran-ish depth player */
            pl->age = 23 + rand() % 8;
            pl->team_id = t->id;
            /* Give reasonable salary */
            pl->contract.salary_k = 900 + rand() % 1500;
            pl->contract.years    = 1 + rand() % 2;
            if (t->roster_count < ROSTER_SIZE)
                t->roster[t->roster_count++] = pl->id;
            gs->num_players++;
        }
    }
}

/* ── Auto-set lines for a team based on ratings ─────── */
void db_auto_set_lines(GameState *gs, int team_id) {
    Team *t = db_get_team(gs, team_id);
    if (!t) return;

    /* Categorize players by position */
    int centers[16],  nc=0;
    int lwingers[16], nl=0;
    int rwingers[16], nr=0;
    int ldefense[16], nld=0;
    int rdefense[16], nrd=0;
    int goalies[4],   ng=0;

    for (int r = 0; r < t->roster_count; r++) {
        Player *pl = db_get_player(gs, t->roster[r]);
        if (!pl || pl->injury == INJ_SEASON) continue;
        switch (pl->position) {
            case POS_CENTER:        if(nc<16)  centers[nc++]  = pl->id; break;
            case POS_LEFT_WING:     if(nl<16)  lwingers[nl++] = pl->id; break;
            case POS_RIGHT_WING:    if(nr<16)  rwingers[nr++] = pl->id; break;
            case POS_LEFT_DEFENSE:  if(nld<16) ldefense[nld++]= pl->id; break;
            case POS_RIGHT_DEFENSE: if(nrd<16) rdefense[nrd++]= pl->id; break;
            case POS_GOALIE:        if(ng<4)   goalies[ng++]  = pl->id; break;
            default: break;
        }
    }

    /* Sort each group by overall (insertion sort, descending) */
#define SORT_BY_OVR(arr, n) \
    for(int _i=1;_i<(n);_i++){int _k=arr[_i],_j=_i-1; \
    Player*_pk=db_get_player(gs,_k); \
    while(_j>=0&&db_get_player(gs,arr[_j])->overall < (_pk?_pk->overall:0)){arr[_j+1]=arr[_j];_j--;} \
    arr[_j+1]=_k;}

    SORT_BY_OVR(centers,  nc);
    SORT_BY_OVR(lwingers, nl);
    SORT_BY_OVR(rwingers, nr);
    SORT_BY_OVR(ldefense, nld);
    SORT_BY_OVR(rdefense, nrd);
    SORT_BY_OVR(goalies,  ng);
#undef SORT_BY_OVR

    Lines *ln = &t->lines;
    /* Reset */
    for(int i=0;i<4;i++) for(int j=0;j<3;j++) ln->forward_lines[i][j]=-1;
    for(int i=0;i<3;i++) for(int j=0;j<2;j++) ln->defense_pairs[i][j]=-1;
    ln->starter = ln->backup = -1;
    for(int u=0;u<2;u++){for(int x=0;x<5;x++) ln->pp[u][x]=-1; for(int x=0;x<4;x++) ln->pk[u][x]=-1;}

    /* Fill 4 forward lines: LW / C / RW */
    for (int line = 0; line < 4; line++) {
        ln->forward_lines[line][1] = (line < nc)  ? centers[line]  : -1;
        ln->forward_lines[line][0] = (line < nl)  ? lwingers[line] : -1;
        ln->forward_lines[line][2] = (line < nr)  ? rwingers[line] : -1;
    }
    /* 3 defense pairs: LD / RD */
    for (int pair = 0; pair < 3; pair++) {
        ln->defense_pairs[pair][0] = (pair < nld) ? ldefense[pair] : -1;
        ln->defense_pairs[pair][1] = (pair < nrd) ? rdefense[pair] : -1;
    }
    /* Goalies */
    ln->starter = (ng > 0) ? goalies[0] : -1;
    ln->backup  = (ng > 1) ? goalies[1] : -1;

    /* PP1: best C, best LW, best RW, best LD, best RD */
    ln->pp[0][0] = (nc>0)?centers[0]:-1;
    ln->pp[0][1] = (nl>0)?lwingers[0]:-1;
    ln->pp[0][2] = (nr>0)?rwingers[0]:-1;
    ln->pp[0][3] = (nld>0)?ldefense[0]:-1;
    ln->pp[0][4] = (nrd>0)?rdefense[0]:-1;
    /* PP2: second tier */
    ln->pp[1][0] = (nc>1)?centers[1]:-1;
    ln->pp[1][1] = (nl>1)?lwingers[1]:-1;
    ln->pp[1][2] = (nr>1)?rwingers[1]:-1;
    ln->pp[1][3] = (nld>1)?ldefense[1]:-1;
    ln->pp[1][4] = (nrd>1)?rdefense[1]:-1;
    /* PK1 */
    ln->pk[0][0] = (nc>0)?centers[0]:-1;
    ln->pk[0][1] = (nc>1)?centers[1]:-1;
    ln->pk[0][2] = (nld>0)?ldefense[0]:-1;
    ln->pk[0][3] = (nrd>0)?rdefense[0]:-1;
    /* PK2 */
    ln->pk[1][0] = (nc>2)?centers[2]:-1;
    ln->pk[1][1] = (nl>2)?lwingers[2]:-1;
    ln->pk[1][2] = (nld>1)?ldefense[1]:-1;
    ln->pk[1][3] = (nrd>1)?rdefense[1]:-1;
}
