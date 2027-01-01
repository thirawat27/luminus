#include "window/board.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wlr/types/wlr_buffer.h>
#include <wlr/types/wlr_output.h>

#include "base/hear.h"
#include "base/server.h"
#include "base/text.h"
#include "draw/effects.h"
#include "draw/letters.h"
#include "draw/scene.h"
#include "motion/act.h"
#include "screen/screen.h"
#include "settings/settings.h"
#include "window/roster.h"

enum {
	PADDING = 6, // around all of them
	SIDE = 12, // beside the names
	NARROW = 180,
	WIDE = 560,
	BESIDE = 8, // to the edge of the screen
	DOTS = 4096, // no picture is higher
};

static struct {
	struct server *server;
	struct wlr_scene_tree *tree; // NULL while there is none
	struct wlr_scene_node *shadow, *line; // NULL without effects
	struct wlr_scene_rect *ground, *light;
	struct wlr_scene_buffer *letters;
	struct wlr_buffer *picture; // that is in there, kept for those who copy it, or NULL

	struct roster roster;
	bool open; // somebody chooses here
	struct board_look look;
	int chosen, first, fit; // of the rows: the one that is lit or -1, the first one on the board, and how many it has
	int high; // each of them
	struct wlr_box box, screen;
	double scale;

	struct wl_listener settings_change, screens_change, lock_change, renewed;
} parts;

static int header(void) {
	return parts.roster.typed[0] != '\0' ? 1 : 0;
}

// Seeing it come and go

static void each_node(void *data, void (*add)(struct copy *copy, struct wlr_scene_node *node), struct copy *copy) {
	if (parts.tree != NULL) {
		add(copy, &parts.tree->node);
	}
}

static void move(enum flow flow) {
	const struct screen *screen = screens_at(parts.server, parts.box.x, parts.box.y);
	if (screen != NULL) {
		const struct subject subject = {.key = &parts, .where = where_space(screen->space), .depth = DEPTH_POPUPS,
			.here = parts.box, .corners = settings()->corners < 16 ? settings()->corners : 16,
			.down = flow == FLOW_IN ? 1 : -1, .each = each_node};
		act(parts.server, EVENT_MENU, flow, &subject);
	}
}

// Drawing

static void keep(struct wlr_buffer *picture) {
	if (parts.picture != NULL) {
		wlr_buffer_drop(parts.picture);
	}
	parts.picture = picture;
}

static void draw_row(struct canvas *canvas, int place, const char *name, bool leads, double strength) {
	const struct paint paint = {settings()->title_signs, strength};
	const double top = place * parts.high, wide = parts.box.width - 2 * SIDE, middle = top + parts.high / 2.0;
	const double end = parts.box.width - SIDE;
	letters_draw(canvas, (struct letters_place){SIDE, top, leads ? wide - 16 : wide, parts.high, 0}, name,
		settings()->font, paint);
	if (leads) {
		canvas_line(canvas, end - 7, middle - 4, end - 3, middle, 1.5, paint);
		canvas_line(canvas, end - 3, middle, end - 7, middle + 4, 1.5, paint);
	}
}

static void draw(void) {
	const int places = header() + parts.fit;
	const double scale = fmin(parts.scale, (double)DOTS / (places > 0 ? places * parts.high : 1));
	struct canvas *canvas = canvas_create(parts.box.width, places * parts.high, scale);
	if (canvas == NULL) {
		wlr_scene_buffer_set_buffer(parts.letters, NULL);
		keep(NULL);
		return;
	}
	if (header() > 0) {
		draw_row(canvas, 0, parts.roster.typed, false, 0.65);
	}
	for (int place = 0; place < parts.fit; place++) {
		char name[TEXT_SHORT];
		const struct row *row = &parts.roster.rows[parts.first + place];
		draw_row(canvas, header() + place, roster_name(row, name, sizeof(name)), row->length > 0, 1);
	}
	struct wlr_buffer *picture = canvas_finish(canvas);
	wlr_scene_buffer_set_buffer(parts.letters, picture);
	wlr_scene_buffer_set_dest_size(parts.letters, parts.box.width, places * parts.high);
	wlr_scene_node_set_position(&parts.letters->node, 0, PADDING);
	keep(picture);
}

static void light(void) {
	const int place = parts.chosen - parts.first;
	const bool seen = parts.chosen >= 0 && place >= 0 && place < parts.fit;
	wlr_scene_node_set_enabled(&parts.light->node, seen);
	wlr_scene_node_set_position(&parts.light->node, PADDING, PADDING + (header() + place) * parts.high);
	wlr_scene_rect_set_size(parts.light, parts.box.width - 2 * PADDING, parts.high);
}

// The color with its strength in it already, as the scene wants it.
static void read_color(unsigned color, float strength, float of[4]) {
	of[0] = (float)(color >> 16 & 0xff) / 255.0f * strength;
	of[1] = (float)(color >> 8 & 0xff) / 255.0f * strength;
	of[2] = (float)(color & 0xff) / 255.0f * strength;
	of[3] = strength;
}

static void dress(void) {
	const struct settings *now = settings();
	const struct wlr_box whole = {0, 0, parts.box.width, parts.box.height};
	const int round = now->corners < 16 ? now->corners : 16, inner = round > PADDING ? round - PADDING / 2 : round;
	float color[4];
	wlr_scene_rect_set_size(parts.ground, whole.width, whole.height);
	effects_round_rect(parts.ground, (struct corners){round, round, round, round});
	effects_round_rect(parts.light, (struct corners){inner, inner, inner, inner});
	if (parts.line != NULL) {
		read_color(now->line_color, 1, color);
		effects_line_place(parts.line, whole, round, 1, color);
	}
	if (parts.shadow != NULL && now->shadows && now->shadow_size > 0) {
		read_color(now->shadow_color, 1, color);
		color[3] = 0x60 / 255.0f;
		effects_shadow_place(parts.shadow, whole, round, now->shadow_size, color);
	}
}

static int within(int value, int least, int most) {
	return value > most ? (most < least ? least : most) : value < least ? least : value;
}

static void place(void) {
	const struct wlr_box *screen = &parts.screen;
	const int most = (screen->height - 2 * BESIDE - 2 * PADDING) / parts.high - header();
	parts.fit = within(parts.roster.count, 0, most > 1 ? most : 1);
	parts.first = within(parts.first, 0, parts.roster.count - parts.fit);
	if (parts.chosen >= 0) {
		parts.first = within(parts.first, parts.chosen - parts.fit + 1, parts.chosen);
	}
	const int width = parts.box.width, height = (header() + parts.fit) * parts.high + 2 * PADDING;
	const int right = screen->x + screen->width - width - BESIDE, below = screen->y + screen->height - height - BESIDE;
	const double x = parts.look.in_middle ? screen->x + (screen->width - width) / 2.0 : parts.look.x + 1;
	const double y = parts.look.in_middle ? screen->y + (screen->height - height) / 2.0 : parts.look.y + 1;
	parts.box = (struct wlr_box){within((int)x, screen->x, right), within((int)y, screen->y, below), width, height};
	wlr_scene_node_set_position(&parts.tree->node, parts.box.x, parts.box.y);
	dress();
	draw();
	light();
}

// Another menu, or other letters. With the keys there is always a line that Enter means.
static void change(bool lit) {
	parts.first = 0;
	parts.chosen = lit && parts.roster.count > 0 ? 0 : -1;
	place();
}

// Beginning and ending

static int widest(void) {
	int width = NARROW;
	for (int at = 0; at < parts.roster.all_count && width < WIDE; at++) {
		const int needed = letters_width(parts.roster.all[at].name, settings()->font) + 2 * SIDE + 16;
		width = needed > width ? needed : width;
	}
	const int most = parts.screen.width - 2 * BESIDE;
	width = width < WIDE ? width : WIDE;
	return width < most ? width : most > 1 ? most : 1;
}

bool board_is_open(void) {
	return parts.tree != NULL && parts.open;
}

void board_close(void) {
	const bool was_open = board_is_open();
	if (parts.tree != NULL) {
		move(FLOW_OUT);
		act_forget(&parts);
		wlr_scene_node_destroy(&parts.tree->node);
		parts.tree = NULL;
		keep(NULL);
	}
	roster_finish(&parts.roster);
	parts.open = false;
	if (was_open) {
		// The pointer belongs to what is below it again.
		wl_signal_emit_mutable(&parts.server->events.let_go, NULL);
	}
}

static bool begin(struct server *server, struct board_look look) {
	const struct screen *screen = look.in_middle ? NULL : screens_at(server, look.x, look.y);
	screen = screen != NULL ? screen : screens_used(server);
	board_close();
	if (screen == NULL || server->locked) {
		return false;
	}
	float ground[4], lit[4];
	read_color(settings()->title_color, 1, ground);
	read_color(settings()->title_signs, 0.18f, lit);
	parts.tree = wlr_scene_tree_create(server->depths[DEPTH_POPUPS]);
	if (parts.tree == NULL) {
		return false;
	}
	parts.shadow = effects_shadow(parts.tree);
	parts.ground = wlr_scene_rect_create(parts.tree, 0, 0, ground);
	parts.light = wlr_scene_rect_create(parts.tree, 0, 0, lit);
	parts.letters = wlr_scene_buffer_create(parts.tree, NULL);
	parts.line = effects_line(parts.tree);
	roster_read(&parts.roster, look.lines, look.nested);
	if (parts.ground == NULL || parts.light == NULL || parts.letters == NULL || parts.roster.all_count == 0) {
		board_close();
		return false;
	}
	parts.look = look;
	parts.look.lines = NULL; // They are kept in another way.
	parts.screen = screens_box(server, screen);
	parts.scale = screen->output->scale;
	parts.high = letters_height(settings()->font) + 10;
	parts.box.width = widest();
	return true;
}

void board_open(struct server *server, struct board_look look) {
	if (begin(server, look)) {
		parts.open = true;
		change(look.in_middle);
		move(FLOW_IN);
	}
}

void board_show(struct server *server, const char *lines, int chosen) {
	if (begin(server, (struct board_look){.lines = lines, .in_middle = true})) {
		parts.chosen = chosen < parts.roster.count ? chosen : -1;
		parts.first = 0;
		place();
	}
}

bool board_is_seen(void) {
	return parts.tree != NULL;
}

// Choosing

static void take(int which) {
	if (which < 0 || which >= parts.roster.count) {
		return;
	}
	const struct row row = parts.roster.rows[which];
	if (row.length > 0) {
		if (roster_enter(&parts.roster, &row)) {
			change(true);
		}
		return;
	}
	// What it does may open another one.
	char *does = strdup(row.does);
	board_close();
	if (does != NULL) {
		wl_signal_emit_mutable(&parts.server->events.asked, does);
	}
	free(does);
}

static void step(int by, bool around) {
	if (parts.roster.count == 0) {
		return;
	}
	const int last = parts.chosen;
	int next = last < 0 ? (by > 0 ? by - 1 : parts.roster.count + by) : last + by;
	next = around ? (next + parts.roster.count) % parts.roster.count : within(next, 0, parts.roster.count - 1);
	parts.chosen = within(next, 0, parts.roster.count - 1);
	const int first = within(parts.first, parts.chosen - parts.fit + 1, parts.chosen);
	if (first != parts.first) {
		parts.first = first;
		draw();
	}
	light();
}

bool board_press(xkb_keysym_t sign, const char *typed, bool with_others) {
	if (!board_is_open() || (sign >= XKB_KEY_Shift_L && sign <= XKB_KEY_Hyper_R) || sign == XKB_KEY_ISO_Level3_Shift) {
		return false;
	}
	if (with_others) {
		board_close(); // It is for something else, which begins now.
		return false;
	}
	switch (sign) {
	case XKB_KEY_Escape:
		board_close();
		break;
	case XKB_KEY_Return:
	case XKB_KEY_KP_Enter:
		take(parts.chosen);
		break;
	case XKB_KEY_Down:
	case XKB_KEY_Tab:
		step(1, true);
		break;
	case XKB_KEY_Up:
	case XKB_KEY_ISO_Left_Tab:
		step(-1, true);
		break;
	case XKB_KEY_Page_Down:
		step(parts.fit, false);
		break;
	case XKB_KEY_Page_Up:
		step(-parts.fit, false);
		break;
	case XKB_KEY_Home:
		step(-parts.roster.count, false);
		break;
	case XKB_KEY_End:
		step(parts.roster.count, false);
		break;
	case XKB_KEY_Right:
		take(parts.chosen >= 0 && parts.roster.rows[parts.chosen].length > 0 ? parts.chosen : -1);
		break;
	case XKB_KEY_Left:
		if (roster_leave(&parts.roster)) {
			change(true);
		}
		break;
	case XKB_KEY_BackSpace:
		if (roster_untype(&parts.roster) || roster_leave(&parts.roster)) {
			change(true);
		}
		break;
	default:
		if (roster_type(&parts.roster, typed)) {
			change(true);
		}
	}
	return true;
}

// The line that is here, or -1.
static int row_at(double x, double y) {
	const double down = y - parts.box.y - PADDING - header() * parts.high;
	const int place = (int)floor(down / parts.high);
	return wlr_box_contains_point(&parts.box, x, y) && down >= 0 && place < parts.fit ? parts.first + place : -1;
}

bool board_click(double x, double y) {
	if (parts.tree == NULL) {
		return false;
	}
	const bool own = parts.open || wlr_box_contains_point(&parts.box, x, y);
	if (!wlr_box_contains_point(&parts.box, x, y)) {
		board_close();
	} else {
		take(row_at(x, y));
	}
	return own;
}

void board_point(double x, double y) {
	const int row = board_is_open() ? row_at(x, y) : -1;
	if (row >= 0 && row != parts.chosen) {
		parts.chosen = row;
		light();
	}
}

void board_scroll(double x, double y, int lines) {
	const int first = within(parts.first + lines, 0, parts.roster.count - parts.fit);
	if (board_is_open() && wlr_box_contains_point(&parts.box, x, y) && first != parts.first) {
		parts.first = first;
		draw();
		light();
		board_point(x, y);
	}
}

static void on_close(struct wl_listener *listener, void *data) {
	board_close();
}

void board_start(struct server *server) {
	parts.server = server;
	hear(&server->events.settings_change, &parts.settings_change, on_close);
	hear(&server->events.screens_change, &parts.screens_change, on_close);
	hear(&server->events.lock_change, &parts.lock_change, on_close);
	hear(&server->events.renewed, &parts.renewed, on_close);
}

void board_finish(struct server *server) {
	board_close();
	letters_finish();
	wl_list_remove(&parts.settings_change.link);
	wl_list_remove(&parts.screens_change.link);
	wl_list_remove(&parts.lock_change.link);
	wl_list_remove(&parts.renewed.link);
}
