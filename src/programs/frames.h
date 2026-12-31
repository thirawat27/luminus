// How long the pictures of the screens take, as JSON for scripts, and why a window that fills a screen is drawn there and
// does not go to it directly.
#ifndef LUMINUS_FRAMES_H
#define LUMINUS_FRAMES_H

struct screen;
struct server;
struct text;
struct window;

void frames_tell(struct text *text, struct server *server);
// The window that is seen on all of this screen, with "fullscreen", or NULL.
const struct window *frames_filling(const struct server *server, const struct screen *screen);

#endif
