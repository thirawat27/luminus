#include "window/plain.h"

#include <stddef.h>
#include <string.h>

#include "base/text.h"
#include "draw/canvas.h"
#include "draw/letters.h"

enum {
	PADDING = 8, // at both ends
	BUTTON = 30,
	BETWEEN = 2,
	HOLD = 36, // beside the tabs there is always a place to hold the whole window
	TAB = 160, // none is wider, and with more of them each one gets less
	ROOM = 4096, // for the name, however wide the window is
};

static const uint32_t CLOSE = 0xe5484d, CALLS = 0x8576ea;

static bool same_end(const struct title_end *one, const struct title_end *other) {
	bool same = one->count == other->count;
	for (int at = 0; same && at < one->count; at++) {
		same = one->buttons[at] == other->buttons[at];
	}
	return same;
}

bool plain_same(const struct plain_look *one, const struct plain_look *other) {
	return one->width == other->width && one->height == other->height && one->scale == other->scale &&
		one->signs == other->signs && one->dim == other->dim && one->lit == other->lit &&
		same_end(&one->ends[0], &other->ends[0]) && same_end(&one->ends[1], &other->ends[1]) &&
		one->calls == other->calls && one->tabs == other->tabs && one->own == other->own &&
		one->calling == other->calling && one->button == other->button && one->tab == other->tab &&
		one->down == other->down && one->place == other->place;
}

static const double THICK = 1.75, HALF = 5.25; // from the middle to the end of a sign

// Two lines that meet above the middle, or with -1 below it.
static void draw_roof(struct canvas *canvas, double x, double y, double way, struct paint paint) {
	const double far = HALF - THICK / 2, high = far / 2 * way;
	canvas_line(canvas, x - far, y + high, x, y - high, THICK, paint);
	canvas_line(canvas, x, y - high, x + far, y + high, THICK, paint);
}

static void draw_fill(struct canvas *canvas, double x, double y, bool lit, struct paint paint) {
	if (!lit) {
		canvas_round(canvas, x - HALF, y - HALF, 2 * HALF, 2 * HALF, 2, THICK, paint);
		return;
	}
	// One window before another: it goes back to its own size.
	const double size = 2 * HALF - 2, left = x - 1.25 - size / 2, top = y - HALF + 0.75, right = x + HALF - 0.75;
	canvas_round(canvas, left, y + 1.25 - size / 2, size, size, 2, THICK, paint);
	canvas_line(canvas, left + 3.5, top, right, top, THICK - 0.25, paint);
	canvas_line(canvas, right, top, right, y + 1.25 + size / 2 - 3.5, THICK - 0.25, paint);
}

static void draw_sign(struct canvas *canvas, enum title_button button, double x, double y, bool lit, struct paint paint) {
	const double far = HALF - THICK / 2;
	switch (button) {
	case TITLE_HIDE:
		canvas_line(canvas, x - far, y, x + far, y, THICK, paint);
		break;
	case TITLE_FILL:
		draw_fill(canvas, x, y, lit, paint);
		break;
	case TITLE_MENU:
		for (int line = -1; line <= 1; line++) {
			canvas_line(canvas, x - far, y + 4 * line, x + far, y + 4 * line, THICK, paint);
		}
		break;
	case TITLE_ROLL:
		draw_roof(canvas, x, y, lit ? -1 : 1, paint);
		break;
	case TITLE_EVERYWHERE:
		canvas_round(canvas, x - HALF, y - HALF, 2 * HALF, 2 * HALF, HALF, THICK, paint);
		if (lit) {
			canvas_round(canvas, x - 2, y - 2, 4, 4, 2, 0, paint);
		}
		break;
	case TITLE_ON_TOP:
		// It goes up to a line, which is a whole bar while it is on.
		canvas_line(canvas, x - far, y - far, x + far, y - far, lit ? 2 * THICK : THICK, paint);
		draw_roof(canvas, x, y + far / 2, 1, paint);
		break;
	default:
		canvas_line(canvas, x - far, y - far, x + far, y + far, THICK, paint);
		canvas_line(canvas, x + far, y - far, x - far, y + far, THICK, paint);
	}
}

// The gaps belong to them, and so does the end of the window.
static struct strip_place place_of(int x, bool first, bool last) {
	const int from = first ? x - PADDING : x;
	return (struct strip_place){from, x + BUTTON + BETWEEN + (last ? PADDING : 0) - from};
}

static void draw_buttons(struct canvas *canvas, const struct plain_look *look, bool right, struct plain_picture *picture) {
	const int high = look->height - 10, begin = right ? picture->left + picture->name : PADDING;
	const struct paint sign = {look->signs, look->dim ? 0.65 : 1};
	const struct title_end *end = &look->ends[right ? 1 : 0];
	for (int at = 0; at < end->count; at++) {
		const enum title_button button = end->buttons[at];
		const int x = begin + at * (BUTTON + BETWEEN);
		picture->buttons[button] = place_of(x, !right && at == 0, right && at == end->count - 1);
		const bool pointed = look->button == (int)button, closes = pointed && button == TITLE_CLOSE;
		if (pointed) {
			const double strength = closes ? (look->down ? 0.8 : 1) : (look->down ? 0.2 : 0.12);
			canvas_round(canvas, x, 5, BUTTON, high, 8, 0, (struct paint){closes ? CLOSE : look->signs, strength});
		}
		draw_sign(canvas, button, x + BUTTON / 2.0, look->height / 2.0, (look->lit >> button & 1) != 0,
			closes ? (struct paint){0xffffff, 1} : sign);
	}
}

static void draw_tabs(struct canvas *canvas, const struct plain_look *look, const struct plain_picture *picture) {
	const double middle = look->height / 2.0;
	for (int tab = 0; tab < look->tabs; tab++) {
		const bool own = tab == look->own, pointed = tab + 1 == look->tab;
		const double x = picture->left + tab * picture->tab, wide = picture->tab - BETWEEN;
		const struct paint paint = {look->signs, own ? 0.3 : pointed ? 0.2 : 0.1};
		if (wide > 0) {
			canvas_round(canvas, x, 5, wide, look->height - 10, wide < 16 ? wide / 2 : 8, 0, paint);
		}
		if ((look->calling >> tab & 1) != 0) {
			canvas_round(canvas, x + wide / 2 - 4, middle - 4, 8, 8, 4, 0, (struct paint){CALLS, 1});
		}
	}
}

// The next one of the names, up to the end of its line.
static const char *next_words(const char **words, char name[], size_t size) {
	const size_t length = strcspn(*words, "\n"), taken = length < size ? length : size - 1;
	memcpy(name, *words, taken);
	name[taken] = '\0';
	*words += length + ((*words)[length] == '\n' ? 1 : 0);
	return name;
}

static void draw_words(struct canvas *canvas, const struct plain_look *look, const struct plain_picture *picture) {
	const struct paint paint = {look->signs, look->dim ? 0.65 : 1};
	const char *words = look->words;
	char name[TEXT_SHORT + 1];
	struct letters_place place = {picture->left + PADDING, 0, picture->name - 2 * PADDING, look->height, 0};
	if (look->tabs == 0 && look->place == TITLE_TEXT_MIDDLE) {
		// In the middle of the window, as long as the buttons leave it there.
		const double room = place.width - letters_width(next_words(&words, name, sizeof(name)), look->font);
		const double wanted = look->width / 2.0 - picture->left - picture->name / 2.0;
		place.along = room <= 0 ? 0 : wanted > room / 2 ? 1 : wanted < -room / 2 ? 0 : 0.5 + wanted / room;
		words = look->words;
	}
	for (int at = 0; at < (look->tabs > 0 ? look->tabs : 1); at++) {
		if (look->tabs > 0) {
			// The sign of one that calls lies in the middle, so its name is before it.
			place.x = picture->left + at * picture->tab + PADDING;
			place.width = (look->calling >> at & 1) != 0 ? picture->tab / 2.0 - 2 * PADDING :
				picture->tab - BETWEEN - 2 * PADDING;
		}
		letters_draw(canvas, place, next_words(&words, name, sizeof(name)), look->font, paint);
	}
}

struct plain_picture plain_draw(const struct plain_look *look) {
	const int ends[2] = {look->ends[0].count * (BUTTON + BETWEEN), look->ends[1].count * (BUTTON + BETWEEN)};
	const int mark = PADDING + ends[0]; // where something can be seen of a window that calls
	struct plain_picture picture = {.left = mark, .right = ends[1] > 0 ? ends[1] + PADDING : 0};
	if (look->tabs > 0) {
		const int room = look->width - picture.left - HOLD - picture.right, each = room / look->tabs;
		picture.tab = each > TAB ? TAB : each > 0 ? each : 0;
		picture.name = picture.tab * look->tabs;
	} else if (look->calls) {
		picture.left += PADDING;
	}
	if (look->tabs == 0 && look->place != TITLE_TEXT_NO && look->words[0] != '\0') {
		const int room = look->width - picture.left - picture.right;
		picture.name = room > ROOM ? ROOM : room > 2 * PADDING ? room : 0;
	}
	struct canvas *canvas = canvas_create(picture.left + picture.name + picture.right, look->height, look->scale);
	if (canvas == NULL) {
		return picture;
	}
	if (look->tabs == 0 && look->calls) {
		canvas_round(canvas, mark, look->height / 2.0 - 4, 8, 8, 4, 0, (struct paint){CALLS, 1});
	}
	draw_tabs(canvas, look, &picture);
	if (look->place != TITLE_TEXT_NO && picture.name > 0) {
		draw_words(canvas, look, &picture);
	}
	draw_buttons(canvas, look, false, &picture);
	draw_buttons(canvas, look, true, &picture);
	picture.buffer = canvas_finish(canvas);
	return picture;
}
