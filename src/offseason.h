#ifndef OFFSEASON_H
#define OFFSEASON_H

#include "types.h"

void offseason_run(GameState *gs);

/* Called by offseason_run but also individually */
void offseason_resign_players(GameState *gs);
void offseason_free_agency(GameState *gs);
void offseason_entry_draft(GameState *gs);
void offseason_player_development(GameState *gs);
void offseason_generate_rookies(GameState *gs, int count);
void offseason_award_summary(GameState *gs);

#endif /* OFFSEASON_H */
