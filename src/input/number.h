// Mouse keys: the keys with the numbers at the right side of the keyboard move the pointer and click.
#ifndef LUMINUS_NUMBER_H
#define LUMINUS_NUMBER_H

#include <stdbool.h>
#include <stdint.h>

struct server;
struct wlr_keyboard;

void numbers_start(struct server *server);
void numbers_finish(struct server *server);
// Whether this key of Linux went to the pointer.
bool numbers_take(struct wlr_keyboard *keyboard, uint32_t key, bool down, uint32_t time);
// enum change
void numbers_use(struct server *server, uint32_t change);

#endif
