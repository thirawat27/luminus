// What programs can do together with the graphics card. None of it is offered where the card cannot do it.
#ifndef LUMINUS_CARD_H
#define LUMINUS_CARD_H

#include <stdbool.h>

struct server;
struct wlr_output;

void cards_start(struct server *server);
void cards_finish(struct server *server);
// Offers what is no screen for windows, such as glasses for games, to the programs. False if it is a usual screen.
bool cards_offer(struct wlr_output *output);

#endif
