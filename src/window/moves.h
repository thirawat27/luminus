// What is seen when a window comes, goes, or gets another place. Its place is the new one from the beginning, and this is
// only to look at. Which motion it is and whether there is any stands in the settings, as "animation open" and so on.
#ifndef LUMINUS_MOVES_H
#define LUMINUS_MOVES_H

#include <stdbool.h>

#include "motion/events.h"

struct server;
struct window;

void moves_start(struct server *server);
void moves_finish(struct server *server);

// Right before it gets another place. It is seen to go there as soon as it has it.
void move_begin(struct window *window, enum event event);
// Right before it is hidden, with all of its dialogs. `across` is the way that it goes as usual, such as 1 to the right.
void move_out(struct window *window, enum event event, int across);
// Right before it is gone for good.
void move_close(struct window *window);
// Right after it is seen, with its dialogs.
void move_in(struct window *window, enum event event);
// Only its content and not its title: before it is rolled up, or after it is rolled down.
void move_roll(struct window *window, bool up);
// Shows what would be seen, and does nothing else.
void move_preview(struct window *window, enum event event);

#endif
