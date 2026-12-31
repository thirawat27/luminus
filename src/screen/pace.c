#include "screen/pace.h"

#include <wlr/types/wlr_output.h>
#include <wlr/util/log.h>

#include "draw/scene.h"
#include "screen/meter.h"

static bool commit(struct wlr_scene_output *scene_output, struct pace *pace, struct meter *meter, bool changes) {
	struct wlr_output *output = scene_output->output;
	struct wlr_output_state state;
	wlr_output_state_init(&state);
	if (changes) {
		wlr_output_state_set_adaptive_sync_enabled(&state, pace->adapts);
	}
	const struct wlr_scene_output_state_options options = {.timer = meter_begin(meter, output)};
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
