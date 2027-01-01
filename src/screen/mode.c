#include "screen/mode.h"

#include <drm_fourcc.h>
#include <math.h>
#include <wlr/types/wlr_output.h>
#include <wlr/util/log.h>

#include "draw/effects.h"

// Texts are about as large as on a common screen: 110 dots for each inch, or 135 on a laptop, which is nearer to the
// eyes. Some screens say nonsense about their size, such as 160 to 90 for "16 to 9".
static float first_scale(int width, int height, int across, int down) {
	if (width <= 0 || height <= 0 || across < 100 || down < 60 || (across == 160 && (down == 90 || down == 100))) {
		return 1;
	}
	const double inches = hypot(across, down) / 25.4;
	const double dots = hypot(width, height) / inches;
	double scale = round(dots / (inches < 20 ? 135 : 110) * 4) / 4;
	// Settings and dialogs need this much room.
	while (scale > 1 && (width / scale < 1024 || height / scale < 600)) {
		scale -= 0.25;
	}
	return (float)(scale < 1 ? 1 : scale > 3 ? 3 : scale);
}

struct setup mode_first(const struct wlr_output *output) {
	struct setup setup = mode_now(output);
	const struct wlr_output_mode *mode = wlr_output_preferred_mode((struct wlr_output *)output);
	if (mode != NULL) {
		setup.width = mode->width;
		setup.height = mode->height;
		setup.refresh = mode->refresh;
	}
	setup.on = true;
	setup.scale = mode_scale(output, setup.width, setup.height);
	return setup;
}

float mode_scale(const struct wlr_output *output, int width, int height) {
	return first_scale(width, height, output->phys_width, output->phys_height);
}

bool mode_same(const struct setup *one, const struct setup *other) {
	return one->on == other->on && one->width == other->width && one->height == other->height &&
		one->refresh == other->refresh && one->scale == other->scale && one->transform == other->transform &&
		one->adaptive == other->adaptive && one->adaptive_fullscreen == other->adaptive_fullscreen &&
		one->hdr == other->hdr &&
		one->placed == other->placed && one->x == other->x && one->y == other->y;
}

struct setup mode_now(const struct wlr_output *output) {
	return (struct setup){
		.on = output->enabled,
		.width = output->width,
		.height = output->height,
		.refresh = output->refresh,
		.scale = output->scale,
		.transform = output->transform,
		.adaptive = output->adaptive_sync_status == WLR_OUTPUT_ADAPTIVE_SYNC_ENABLED,
		.hdr = output->image_description != NULL,
	};
}

static bool can_hdr(const struct wlr_output *output) {
	return (output->supported_primaries & WLR_COLOR_NAMED_PRIMARIES_BT2020) != 0 &&
		(output->supported_transfer_functions & WLR_COLOR_TRANSFER_FUNCTION_ST2084_PQ) != 0 &&
		effects_colors(output->renderer);
}

// With more steps between dark and bright, or they would be seen.
static void set_hdr(struct wlr_output_state *state, bool on) {
	const struct wlr_output_image_description bright = {
		.primaries = WLR_COLOR_NAMED_PRIMARIES_BT2020,
		.transfer_function = WLR_COLOR_TRANSFER_FUNCTION_ST2084_PQ,
	};
	wlr_output_state_set_image_description(state, on ? &bright : NULL);
	wlr_output_state_set_render_format(state, on ? DRM_FORMAT_XRGB2101010 : DRM_FORMAT_XRGB8888);
}

static bool commit(struct wlr_output *output, const struct setup *setup, struct wlr_output_mode *mode, bool hdr) {
	struct wlr_output_state state;
	wlr_output_state_init(&state);
	wlr_output_state_set_enabled(&state, setup->on);
	if (setup->on) {
		if (mode != NULL) {
			wlr_output_state_set_mode(&state, mode);
		} else if (setup->width > 0 && setup->height > 0) {
			wlr_output_state_set_custom_mode(&state, setup->width, setup->height, setup->refresh);
		}
		wlr_output_state_set_scale(&state, setup->scale);
		wlr_output_state_set_transform(&state, setup->transform);
		if (output->adaptive_sync_supported || !setup->adaptive) {
			wlr_output_state_set_adaptive_sync_enabled(&state, setup->adaptive);
		}
		if (hdr != (output->image_description != NULL)) {
			set_hdr(&state, hdr);
		}
	}
	const bool done = wlr_output_commit_state(output, &state);
	wlr_output_state_finish(&state);
	return done;
}

bool mode_set(struct wlr_output *output, const struct setup *setup) {
	struct wlr_output_mode *mode, *same = NULL;
	wl_list_for_each(mode, &output->modes, link) {
		if (same == NULL && mode->width == setup->width && mode->height == setup->height &&
				mode->refresh == setup->refresh) {
			same = mode;
		}
	}
	const bool hdr = setup->on && setup->hdr && can_hdr(output);
	if (commit(output, setup, same, hdr)) {
		if (setup->on && setup->hdr && !hdr) {
			wlr_log(WLR_ERROR, "The screen %s, or the way to draw on it, has no HDR", output->name);
		}
		return true;
	}
	if (!hdr || !commit(output, setup, same, false)) {
		return false;
	}
	wlr_log(WLR_ERROR, "The screen %s does not take HDR with this size and rate", output->name);
	return true;
}
