#include "screen/zoom.h"

#include <math.h>
#include <wlr/render/allocator.h>
#include <wlr/render/pass.h>
#include <wlr/render/swapchain.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/render/wlr_texture.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/util/log.h>
#include <wlr/util/transform.h>

#include "base/server.h"
#include "draw/scene.h"
#include "motion/drive.h"
#include "screen/meter.h"
#include "screen/pace.h"
#include "screen/screen.h"
#include "settings/own.h"
#include "settings/settings.h"

static const double largest = 16;

enum {
	RIM = 2, // points around the lens
	FINE = 1000, // of its parts are 1, as only a whole number goes on its way
};

static struct {
	struct server *server;
	double times; // how much larger, or 1 while it is off
	double seen; // the same as it is seen now, on the way there
	double last; // before it was turned off
	struct drive drive;
	struct wlr_output *output; // the screen with the glass, or NULL
	struct wlr_swapchain *pictures; // of that screen as it would be without the glass, or NULL
	struct wl_listener gone;
	struct wl_listener move;
	struct wl_listener renewed;
} parts = {.times = 1, .seen = 1, .last = 2};

static void let_go(void) {
	if (parts.output != NULL) {
		wl_list_remove(&parts.gone.link);
	}
	wlr_swapchain_destroy(parts.pictures);
	parts.pictures = NULL;
	parts.output = NULL;
}

static void on_gone(struct wl_listener *listener, void *data) {
	let_go();
}

// The card would draw the pointer as small as ever. And while one window fills the screen, its own picture would come in
// place of that of the screen, in a size of its own.
static void hold(struct wlr_output *output, bool on) {
	wlr_output_lock_software_cursors(output, on);
	wlr_output_lock_attach_render(output, on);
}

static void lay_down(void) {
	struct wlr_output *output = parts.output;
	if (output != NULL) {
		let_go();
		hold(output, false);
		pace_again(output);
	}
}

// To the screen where the pointer is now.
static void follow(void) {
	const struct wlr_cursor *cursor = parts.server->cursor;
	struct wlr_output *output = wlr_output_layout_output_at(parts.server->layout, cursor->x, cursor->y);
	if (output == NULL || output == parts.output) {
		return;
	}
	lay_down();
	parts.output = output;
	parts.gone.notify = on_gone;
	wl_signal_add(&output->events.destroy, &parts.gone);
	hold(output, true);
	pace_again(output);
}

bool zoom_is_on(void) {
	return parts.times > 1;
}

// Also when the pointer itself is not seen.
static void on_move(struct wl_listener *listener, void *data) {
	if (!zoom_is_on() && !drive_is_on(&parts.drive)) {
		return;
	}
	follow();
	if (parts.output != NULL) {
		pace_again(parts.output);
	}
}

static void on_show(struct drive *drive, const struct pose *pose) {
	parts.seen = fmax(1, fmin(largest, pose->parts[PART_X] / FINE));
	if (parts.output != NULL) {
		pace_again(parts.output);
	}
}

static void on_end(struct drive *drive) {
	parts.seen = parts.times;
	if (!zoom_is_on()) {
		lay_down();
	} else if (parts.output != NULL) {
		pace_again(parts.output);
	}
}

static const struct driver driver = {.show = on_show, .end = on_end};

static void go(void) {
	struct screen *screen = parts.output != NULL ? screens_of(parts.server, parts.output) : NULL;
	const struct settings *its = settings_for(where_screen(screen));
	const struct manner *manner = &its->motions[EVENT_ZOOM];
	const struct drive last = parts.drive;
	const bool goes_on = drive_is_on(&parts.drive);
	const struct stage stage = {.flow = FLOW_BETWEEN, .here = {.x = (int)lround(parts.times * FINE)},
		.before = {.x = (int)lround(parts.seen * FINE)}};
	const bool moves = screen != NULL && settings_animate(its) && manner_moves(manner) && !parts.server->locked;
	if (!moves) {
		drive_end(&parts.drive);
		on_end(NULL);
		return;
	}
	if (goes_on) {
		drive_leave(&parts.drive);
	}
	drive_begin(&parts.drive, &driver, screen, manner, its->animation_speed, &stage, goes_on ? &last : NULL);
}

static void set(double times) {
	parts.times = times < 1 ? 1 : times > largest ? largest : times;
	if (zoom_is_on()) {
		parts.last = parts.times;
		follow();
	}
	go();
}

void zoom_set(bool on) {
	set(on ? parts.last : 1);
}

void zoom_step(struct server *server, uint32_t back) {
	const double step = settings()->zoom_step / 100.0;
	const double times = back != 0 ? parts.times / step : parts.times * step;
	set(times < 1.01 ? 1 : times); // After as many steps back as there were steps nearer all is as usual.
}

// What is seen larger, and where, both in dots of the picture.
struct glass {
	struct wlr_fbox part;
	struct wlr_box place;
	int rim;
};

static double between(double value, double least, double most) {
	return value < least ? least : value > most ? most : value;
}

// The pointer stays at the same place of the screen, so that it reaches every corner.
static struct glass find_glass(struct wlr_output *output) {
	const struct wlr_cursor *cursor = parts.server->cursor;
	struct wlr_box place;
	int width, height;
	wlr_output_layout_get_box(parts.server->layout, output, &place);
	wlr_output_transformed_resolution(output, &width, &height);
	const double x = between((cursor->x - place.x) / place.width, 0, 1) * width;
	const double y = between((cursor->y - place.y) / place.height, 0, 1) * height;
	struct glass glass = {.place = {0, 0, width, height}};
	const int lens = settings()->zoom_lens;
	if (lens > 0) {
		glass.place.width = (int)between(lens * output->scale, 1, width);
		glass.place.height = (int)between(lens * output->scale * 2 / 3, 1, height);
		glass.place.x = (int)between(x - glass.place.width / 2.0, 0, width - glass.place.width);
		glass.place.y = (int)between(y - glass.place.height / 2.0, 0, height - glass.place.height);
		glass.rim = (int)(RIM * output->scale);
	}
	const double rest = 1 - 1 / parts.seen;
	glass.part = (struct wlr_fbox){
		.x = glass.place.x + (x - glass.place.x) * rest,
		.y = glass.place.y + (y - glass.place.y) * rest,
		.width = glass.place.width / parts.seen,
		.height = glass.place.height / parts.seen,
	};
	const enum wl_output_transform back = wlr_output_transform_invert(output->transform);
	wlr_fbox_transform(&glass.part, &glass.part, back, width, height);
	wlr_box_transform(&glass.place, &glass.place, back, width, height);
	return glass;
}

// Without its first picture nobody knows yet what a picture of this screen is like.
static bool find_pictures(const struct wlr_output *output) {
	if (parts.pictures != NULL &&
			(parts.pictures->width != output->width || parts.pictures->height != output->height ||
			(output->swapchain != NULL && parts.pictures->format.format != output->swapchain->format.format))) {
		wlr_swapchain_destroy(parts.pictures);
		parts.pictures = NULL;
	}
	if (parts.pictures == NULL && output->swapchain != NULL) {
		parts.pictures = wlr_swapchain_create(parts.server->allocator, output->width, output->height,
			&output->swapchain->format);
	}
	return parts.pictures != NULL;
}

// All beside the lens, and its rim. What the lens hides is left out, for a large one would be as much work as the screen.
static void draw_around(const struct wlr_output *output, struct wlr_render_pass *pass, struct wlr_render_texture_options picture, const struct glass *glass) {
	const unsigned line = settings()->line_color;
	float color[3] = {(float)(line >> 16 & 255) / 255, (float)(line >> 8 & 255) / 255, (float)(line & 255) / 255};
	pace_fit(output, color);
	const struct wlr_box *place = &glass->place;
	pixman_region32_t rest, hidden;
	pixman_region32_init_rect(&rest, 0, 0, picture.texture->width, picture.texture->height);
	pixman_region32_init_rect(&hidden, place->x, place->y, (unsigned)place->width, (unsigned)place->height);
	pixman_region32_subtract(&rest, &rest, &hidden);
	if (pixman_region32_not_empty(&rest)) {
		picture.dst_box = (struct wlr_box){0, 0, (int)picture.texture->width, (int)picture.texture->height};
		picture.clip = &rest;
		wlr_render_pass_add_texture(pass, &picture);
		wlr_render_pass_add_rect(pass, &(struct wlr_render_rect_options){
			.box = {place->x - glass->rim, place->y - glass->rim, place->width + 2 * glass->rim,
				place->height + 2 * glass->rim},
			.color = {color[0], color[1], color[2], 1},
			.clip = &rest,
			.blend_mode = WLR_RENDER_BLEND_MODE_NONE,
		});
	}
	pixman_region32_fini(&hidden);
	pixman_region32_fini(&rest);
}

static bool enlarge(struct wlr_output *output, const struct wlr_output_state *usual) {
	struct wlr_texture *texture = wlr_texture_from_buffer(output->renderer, usual->buffer);
	if (texture == NULL) {
		return false;
	}
	struct wlr_output_state state;
	wlr_output_state_init(&state);
	if (usual->committed & WLR_OUTPUT_STATE_COLOR_TRANSFORM) {
		// The light for the night has just changed.
		wlr_output_state_set_color_transform(&state, usual->color_transform);
	}
	// The picture without the glass may not be ready yet.
	const bool waits = (usual->committed & WLR_OUTPUT_STATE_WAIT_TIMELINE) != 0;
	struct wlr_render_pass *pass = wlr_output_begin_render_pass(output, &state, NULL);
	bool done = pass != NULL;
	if (done) {
		const struct glass glass = find_glass(output);
		struct wlr_render_texture_options picture = {
			.texture = texture,
			.filter_mode = settings()->zoom_smooth ? WLR_SCALE_FILTER_BILINEAR : WLR_SCALE_FILTER_NEAREST,
			.blend_mode = WLR_RENDER_BLEND_MODE_NONE,
			.wait_timeline = waits ? usual->wait_timeline : NULL,
			.wait_point = waits ? usual->wait_point : 0,
		};
		if (glass.rim > 0) {
			draw_around(output, pass, picture, &glass);
		}
		picture.src_box = glass.part;
		picture.dst_box = glass.place;
		wlr_render_pass_add_texture(pass, &picture);
		done = wlr_render_pass_submit(pass) && wlr_output_commit_state(output, &state);
	}
	wlr_output_state_finish(&state);
	wlr_texture_destroy(texture);
	return done;
}

bool zoom_draw(struct wlr_scene_output *scene_output, const struct pace *pace, struct meter *meter) {
	struct wlr_output *output = scene_output->output;
	if (parts.output == output) {
		follow(); // The pointer has left it, and that is why it is drawn.
	}
	if (parts.output != output || !find_pictures(output)) {
		return false;
	}
	if (!wlr_scene_output_needs_frame(scene_output)) {
		return true;
	}
	struct wlr_output_state state;
	wlr_output_state_init(&state);
	const struct wlr_scene_output_state_options options = {
		.swapchain = parts.pictures,
		.timer = meter_begin(meter, output),
		.color_transform = pace_colors(output, pace),
	};
	const bool done = wlr_scene_output_build_state(scene_output, &state, &options) && state.buffer != NULL &&
		enlarge(output, &state);
	meter_end(meter, output, &state, true);
	wlr_output_state_finish(&state);
	if (!done) {
		wlr_log(WLR_ERROR, "Cannot show the screen %s larger", output->name);
		parts.times = 1;
		drive_end(&parts.drive);
		lay_down();
	}
	return done;
}

static void on_renewed(struct wl_listener *listener, void *data) {
	wlr_swapchain_destroy(parts.pictures);
	parts.pictures = NULL;
}

void zoom_start(struct server *server) {
	parts.server = server;
	parts.renewed.notify = on_renewed;
	wl_signal_add(&server->events.renewed, &parts.renewed);
	parts.move.notify = on_move;
	wl_signal_add(&server->cursor->events.frame, &parts.move);
}

void zoom_finish(struct server *server) {
	wl_list_remove(&parts.renewed.link);
	wl_list_remove(&parts.move.link);
	parts.times = parts.seen = 1;
	let_go();
}
