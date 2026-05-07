#ifndef UI_H
#define UI_H

#include "types.h"

/* ANSI colours */
#define COL_RESET   "\033[0m"
#define COL_BOLD    "\033[1m"
#define COL_RED     "\033[31m"
#define COL_GREEN   "\033[32m"
#define COL_YELLOW  "\033[33m"
#define COL_BLUE    "\033[34m"
#define COL_MAGENTA "\033[35m"
#define COL_CYAN    "\033[36m"
#define COL_WHITE   "\033[37m"
#define COL_BWHITE  "\033[1;37m"

void ui_clear(void);
void ui_header(const char *title);
void ui_separator(void);
void ui_pause(void);
int  ui_get_int(const char *prompt, int lo, int hi);
void ui_get_str(const char *prompt, char *buf, int maxlen);
int  ui_confirm(const char *prompt);

/* Player display helpers */
const char *pos_str(Position p);
void print_player_row(const Player *pl, int show_contract);
void print_player_detailed(const Player *pl);

/* Team display helpers */
void print_team_record(const Team *t);
void print_standings_row(const Team *t, int rank);

#endif /* UI_H */
