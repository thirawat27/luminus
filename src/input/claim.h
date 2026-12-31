// Programs that want all keys, also those of the window manager: one with another computer in it, such as a virtual
// machine. They get them for a window while it is used, until a person takes them back with Super+Escape or `all-keys`.
#ifndef LUMINUS_CLAIM_H
#define LUMINUS_CLAIM_H

struct server;

void claims_start(struct server *server);
void claims_finish(struct server *server);
// Somebody has given keys to a window or taken them back, and its program hears of it.
void claims_look(void);

#endif
