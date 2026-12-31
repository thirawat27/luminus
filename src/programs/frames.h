// How long the pictures of the screens take, as JSON for scripts, and why a window that fills a screen is drawn there and
// does not go to it directly.
#ifndef LUMINUS_FRAMES_H
#define LUMINUS_FRAMES_H

struct server;
struct text;

void frames_tell(struct text *text, struct server *server);

#endif
