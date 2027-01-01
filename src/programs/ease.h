// Blur is much work, and so is what moves. With "blur = auto" and "animations = auto" they are given up while pictures
// come too late because of them, and tried again later.
#ifndef LUMINUS_EASE_H
#define LUMINUS_EASE_H

struct server;

void ease_start(struct server *server);
void ease_finish(struct server *server);

#endif
