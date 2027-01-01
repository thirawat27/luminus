#include "screen/pace.h"

#include <wlr/types/wlr_output.h>
#include <wlr/util/log.h>

#include "draw/scene.h"
#include "screen/meter.h"

struct wlr_color_transform *pace_colors(const struct wlr_output *output, const struct pace *pace) {
	return output->image_description == NULL ? pace->profile : NULL;
}

void pace_fit(const struct wlr_output *output, float color[3]) {
	const float white = 0.58f; // What HDR calls the white of a usual window. It has room for much brighter ones.
	for (int part = 0; part < 3 && output->image_description != NULL; part++) {
		color[part] *= white;
	}
}

static bool commit(struct wlr_scene_output *scene_output, struct pace *pace, struct meter *meter, bool changes) {
	struct wlr_output *output = scene_output->output;
	struct wlr_output_state state;
	wlr_output_state_init(&state);
	if (changes) {
		wlr_output_state_set_adaptive_sync_enabled(&state, pace->adapts);
	}
	const struct wlr_scene_output_state_options options = {
		.timer = meter_begin(meter, output),
		.color_transform = pace_colors(output, pace),
	};
	bool done = wlr_scene_output_build_state(scene_output, &state, &options);
	if (done) {
		meter_end(meter, output, &state, false);
		if (pace->whole) {
			state.committed &= ~(uint32_t)WLR_OUTPUT_STATE_DAMAGE;
		}
		state.tearing_page_flip = pace->tears && (state.committed & WLR_OUTPUT_STATE_BUFFER) != 0;
		if (state.tearing_page_flip && !wlr_output_test_state(output, &state)) {
			// Such as when the size or the light for the night changes together with it.
			state.tearing_page_flip = false;
		}
		done = wlr_output_commit_state(output, &state);
		pace->whole = pace->whole && !done;
		pace->torn = done && state.tearing_page_flip;
	}
	wlr_output_state_finish(&state);
	return done;
}

void pace_again(struct wlr_output *output) {
	pixman_region32_t all;
	pixman_region32_init_rect(&all, 0, 0, (unsigned)output->width, (unsigned)output->height);
	struct wlr_output_event_damage event = {.output = output, .damage = &all};
	wl_signal_emit_mutable(&output->events.damage, &event);
	pixman_region32_fini(&all);
}

void pace_draw(struct wlr_scene_output *scene_output, struct pace *pace, struct meter *meter) {
	const struct wlr_output *output = scene_output->output;
	const bool adapts = output->adaptive_sync_status == WLR_OUTPUT_ADAPTIVE_SYNC_ENABLED;
	pace->refused = pace->refused && pace->minds;
	const bool changes = pace->minds && pace->adapts != adapts && output->adaptive_sync_supported && !pace->refused;
	if (!changes && !wlr_scene_output_needs_frame(scene_output)) {
		return;
	}
	if (!commit(scene_output, pace, meter, changes) && changes) {
		wlr_log(WLR_ERROR, "The screen %s cannot change to \"adaptive %s\" now", output->name, pace->adapts ? "on" : "off");
		pace->refused = true;
		commit(scene_output, pace, meter, false);
	}
}
