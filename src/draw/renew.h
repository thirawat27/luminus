// Goes on to draw after the graphics card was reset: all that lay in it is lost, so everything is made anew.
#ifndef LUMINUS_RENEW_H
#define LUMINUS_RENEW_H

struct server;

void renew_start(struct server *server);
void renew_finish(struct server *server);

#endif
