// Blur is much work. With "blur = auto" it is given up while pictures come too late because of it, and tried again later.
#ifndef LUMINUS_EASE_H
#define LUMINUS_EASE_H

struct server;

void ease_start(struct server *server);
void ease_finish(struct server *server);

#endif
