#include "screen/zoom.h"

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
#include "screen/meter.h"
#include "settings/settings.h"

static const double largest = 16;

enum { RIM = 2 }; // points around the lens

static struct {
	struct server *server;
	double times; // how much larger, or 1 while it is off
	double last; // before it was turned off
	struct wlr_output *output; // the screen with the glass, or NULL
	struct wlr_swapchain *pictures; // of that screen as it would be without the glass, or NULL
	struct wl_listener gone;
	struct wl_listener move;
	struct wl_listener renewed;
} parts = {.times = 1, .last = 2};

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

// Every dot of it changes, and whoever takes pictures of this screen hears of it.
static void draw_again(struct wlr_output *output) {
	pixman_region32_t all;
	pixman_region32_init_rect(&all, 0, 0, (unsigned)output->width, (unsigned)output->height);
	struct wlr_output_event_damage event = {.output = output, .damage = &all};
	wl_signal_emit_mutable(&output->events.damage, &event);
	pixman_region32_fini(&all);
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
		draw_again(output);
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
	draw_again(output);
}

bool zoom_is_on(void) {
	return parts.times > 1;
}

// Also when the pointer itself is not seen.
static void on_move(struct wl_listener *listener, void *data) {
	if (!zoom_is_on()) {
		return;
	}
	follow();
	if (parts.output != NULL) {
		draw_again(parts.output);
	}
}

static void set(double times) {
	parts.times = times < 1 ? 1 : times > largest ? largest : times;
	if (!zoom_is_on()) {
		lay_down();
		return;
	}
	parts.last = parts.times;
	on_move(NULL, NULL);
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
	const double rest = 1 - 1 / parts.times;
	glass.part = (struct wlr_fbox){
		.x = glass.place.x + (x - glass.place.x) * rest,
		.y = glass.place.y + (y - glass.place.y) * rest,
		.width = glass.place.width / parts.times,
		.height = glass.place.height / parts.times,
	};
	const enum wl_output_transform back = wlr_output_transform_invert(output->transform);
	wlr_fbox_transform(&glass.part, &glass.part, back, width, height);
	wlr_box_transform(&glass.place, &glass.place, back, width, height);
	return glass;
}

// Without its first picture nobody knows yet what a picture of this screen is like.
static bool find_pictures(const struct wlr_output *output) {
	if (parts.pictures != NULL &&
			(parts.pictures->width != output->width || parts.pictures->height != output->height)) {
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
static void draw_around(struct wlr_render_pass *pass, struct wlr_render_texture_options picture, const struct glass *glass) {
	const unsigned color = settings()->line_color;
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
			.color = {(float)(color >> 16 & 255) / 255, (float)(color >> 8 & 255) / 255, (float)(color & 255) / 255, 1},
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
			draw_around(pass, picture, &glass);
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

bool zoom_draw(struct wlr_scene_output *scene_output, struct meter *meter) {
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
	const struct wlr_scene_output_state_options options = {.swapchain = parts.pictures, .timer = &meter->timer};
	meter_begin(meter, output);
	const bool done = wlr_scene_output_build_state(scene_output, &state, &options) && state.buffer != NULL &&
		enlarge(output, &state);
	meter_end(meter, output, &state, true);
	wlr_output_state_finish(&state);
	if (!done) {
		wlr_log(WLR_ERROR, "Cannot show the screen %s larger", output->name);
		parts.times = 1;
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
	parts.times = 1;
	let_go();
}
