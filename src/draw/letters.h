// Letters, through Pango: the names of windows, and the lines of menus. The text may be in any language. It has to be
// UTF-8 without signs for orders, as text_add_plain makes it.
#ifndef LUMINUS_LETTERS_H
#define LUMINUS_LETTERS_H

#include "draw/canvas.h"

struct letters_place {
	double x, y, width, height; // The text is in the middle of this height, and loses its end when it is too wide.
	double along; // where in the room that is left: 0 is at the left, and 0.5 in the middle
};

// How much room it needs, in points. The font is a name with a size, such as "Sans Bold 10".
int letters_width(const char *text, const char *font);
int letters_height(const char *font);
void letters_draw(struct canvas *canvas, struct letters_place place, const char *text, const char *font, struct paint paint);
void letters_finish(void);

#endif
