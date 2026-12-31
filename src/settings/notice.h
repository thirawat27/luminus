// Tells on the screen what is wrong with the settings: through notify-send, as Luminus itself draws no text.
#ifndef LUMINUS_NOTICE_H
#define LUMINUS_NOTICE_H

struct server;

void notices_start(struct server *server);
void notices_finish(struct server *server);

// The settings are read from here on.
void notices_reset(void);
// One thing that is wrong with them. Only the first one is told, and how many there are.
void notices_add(const char *message);
// They were read. After so many milliseconds it is told, if there is something to tell.
void notices_show(int after);

#endif
