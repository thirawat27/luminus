// Does what somebody has chosen in a menu, as server.events.asked says, or what a desktop wants: server.events.wished.
#ifndef LUMINUS_ASKED_H
#define LUMINUS_ASKED_H

struct server;

void asked_start(struct server *server);
void asked_finish(struct server *server);

#endif
