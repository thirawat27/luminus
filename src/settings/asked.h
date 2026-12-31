// Does what somebody has chosen in a menu: server.events.asked says which actions.
#ifndef LUMINUS_ASKED_H
#define LUMINUS_ASKED_H

struct server;

void asked_start(struct server *server);
void asked_finish(struct server *server);

#endif
