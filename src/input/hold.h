// A program holds the pointer, as games do: it stays where it is, or within a part of the window, and the program hears
// how far the hand goes. This lasts only as long as the pointer is on that window and the window has the keyboard, so a
// person who goes to another window with a key always gets out.
#ifndef LUMINUS_HOLD_H
#define LUMINUS_HOLD_H

#include <stdbool.h>
#include <stdint.h>

struct server;

void hold_start(struct server *server);
void hold_finish(struct server *server);

bool hold_is_on(void);
// It cannot move at all, and whatever is over it now, all buttons belong to the program.
bool hold_is_still(void);
// Something may be different now, such as where the pointer is.
void hold_look(void);
// The hand has moved so far, and without the speed that depends on how fast it was. The program below hears of it.
void hold_tell(uint32_t time, double across, double down, double plain_across, double plain_down);
// The pointer wants to go there, and gets the place where it may go instead. False when it has to stay.
bool hold_allows(double *x, double *y);

#endif
