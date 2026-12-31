#include "screen/meter.h"

#include <time.h>
#include <wlr/render/swapchain.h>
#include <wlr/types/wlr_output.h>

enum { REST = 100000000 }; // nanoseconds without a picture, after which a card may sleep

static int64_t now(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (int64_t)time.tv_sec * 1000000000 + time.tv_nsec;
}

struct wlr_scene_timer *meter_begin(struct meter *meter, const struct wlr_output *output) {
	const struct wlr_output_cursor *cursor;
	meter->needs = output->attach_render_locks > 0 ? METER_PICTURES : 0;
	wl_list_for_each(cursor, &output->cursors, link) {
		if (cursor->enabled && cursor->visible && cursor != output->hardware_cursor) {
			meter->needs |= METER_POINTER;
		}
	}
	const int64_t begins = now();
	meter->rested = begins - meter->began - meter->took > REST;
	meter->began = begins;
	return meter->blind ? NULL : &meter->timer;
}

void meter_end(struct meter *meter, const struct wlr_output *output, const struct wlr_output_state *state, bool zoomed) {
	meter->took = now() - meter->began;
	meter->waits = true;
	meter->needs |= zoomed ? METER_ZOOM : 0;
	// What we draw goes into one of our own pictures.
	meter->direct = !zoomed && state->buffer != NULL &&
		(output->swapchain == NULL || !wlr_swapchain_has_buffer(output->swapchain, state->buffer));
	// Some drivers would write a complaint for each picture.
	meter->blind = meter->blind || (!meter->direct && meter->timer.render_timer == NULL);
}

bool meter_read(struct meter *meter) {
	if (!meter->waits) {
		return false;
	}
	meter->waits = false;
	int64_t took = meter->took;
	if (meter->timer.render_timer != NULL) {
		// Without the card the processor alone is better than nothing.
		const int64_t all = wlr_scene_timer_get_duration_ns(&meter->timer);
		took = all > took ? all : took;
		meter_forget(meter);
	}
	meter->last = (float)((double)took / 1e6) + meter->slower;
	meter->times[meter->count++ % METER_KEEPS] = meter->last;
	return true;
}

void meter_forget(struct meter *meter) {
	wlr_scene_timer_finish(&meter->timer);
	meter->timer = (struct wlr_scene_timer){0};
}

float meter_room(const struct wlr_output *output) {
	// A screen that nobody sees may not say how fast it is.
	return 1e6f / (float)(output->refresh > 0 ? output->refresh : 60000);
}

struct meter_sum meter_sum(const struct meter *meter, const struct wlr_output *output) {
	struct meter_sum sum = {.room = meter_room(output)};
	sum.pictures = meter->count < METER_KEEPS ? (unsigned)meter->count : METER_KEEPS;
	for (unsigned at = 0; at < sum.pictures; at++) {
		const float time = meter->times[at];
		sum.mean += time / (float)sum.pictures;
		sum.longest = time > sum.longest ? time : sum.longest;
		sum.late += time > sum.room;
	}
	return sum;
}
