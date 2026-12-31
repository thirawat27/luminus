// A window that goes to a half, fills the screen or comes back moves there within a moment instead of jumping. This is
// only to look at: its place is the new one from the beginning.
#ifndef LUMINUS_GLIDE_H
#define LUMINUS_GLIDE_H

struct server;
struct window;

void glides_start(struct server *server);
void glides_finish(struct server *server);

// Before it gets another place. Nothing happens when the settings want no animations.
void glide_begin(struct window *window);
// All of them are where they belong, at once, such as for somebody who clicks.
void glides_stop(void);

#endif
