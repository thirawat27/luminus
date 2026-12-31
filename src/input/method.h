// Input methods, with which somebody writes Chinese, Japanese and much else: a program gets the keys, and what it makes of
// them goes to the text that is written, in another program. It also shows a list of words beside that text.
#ifndef LUMINUS_METHOD_H
#define LUMINUS_METHOD_H

#include <stdbool.h>
#include <stdint.h>

struct server;
struct wlr_keyboard;

void methods_start(struct server *server);
void methods_finish(struct server *server);

// Whether the input method types on this keyboard itself: with what it did not want of the keys that it got.
bool method_owns(struct wlr_keyboard *keyboard);
// Whether the input method takes this key, so that no other program gets it.
bool method_takes_key(struct wlr_keyboard *keyboard, uint32_t time, uint32_t key, bool down);
bool method_takes_modifiers(struct wlr_keyboard *keyboard);

#endif
