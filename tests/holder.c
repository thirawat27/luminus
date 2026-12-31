#define _GNU_SOURCE
#include "holder.h"

#include <string.h>

#include "pointer-constraints-unstable-v1-client.h"
#include "program.h"
#include "relative-pointer-unstable-v1-client.h"
#include "wlr-virtual-pointer-unstable-v1-client.h"

static struct zwp_pointer_constraints_v1 *holds;
static struct zwp_relative_pointer_manager_v1 *ways;

bool held;
unsigned begun, ended;
static double across, down, plain_across, plain_down; // that the hand has gone

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
	if (strcmp(interface, zwp_pointer_constraints_v1_interface.name) == 0) {
		holds = wl_registry_bind(registry, name, &zwp_pointer_constraints_v1_interface, 1);
	} else if (strcmp(interface, zwp_relative_pointer_manager_v1_interface.name) == 0) {
		ways = wl_registry_bind(registry, name, &zwp_relative_pointer_manager_v1_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {.global = on_global, .global_remove = on_global_remove};

static void on_begin(void) {
	held = true;
	begun++;
}
static void on_end(void) {
	held = false;
	ended++;
}
static void on_locked(void *data, struct zwp_locked_pointer_v1 *lock) {
	on_begin();
}
static void on_unlocked(void *data, struct zwp_locked_pointer_v1 *lock) {
	on_end();
}
static const struct zwp_locked_pointer_v1_listener lock_listener = {.locked = on_locked, .unlocked = on_unlocked};
static void on_confined(void *data, struct zwp_confined_pointer_v1 *fence) {
	on_begin();
}
static void on_unconfined(void *data, struct zwp_confined_pointer_v1 *fence) {
	on_end();
}
static const struct zwp_confined_pointer_v1_listener fence_listener = {
	.confined = on_confined,
	.unconfined = on_unconfined,
};

static void on_way(void *data, struct zwp_relative_pointer_v1 *way, uint32_t high, uint32_t low, wl_fixed_t x,
		wl_fixed_t y, wl_fixed_t plain_x, wl_fixed_t plain_y) {
	across += wl_fixed_to_double(x);
	down += wl_fixed_to_double(y);
	plain_across += wl_fixed_to_double(plain_x);
	plain_down += wl_fixed_to_double(plain_y);
}
static const struct zwp_relative_pointer_v1_listener way_listener = {.relative_motion = on_way};

void holder_start(struct program *program) {
	wl_registry_add_listener(wl_display_get_registry(program->display), &registry_listener, NULL);
	program_settle(program);
	CHECK(holds != NULL && ways != NULL);
	zwp_relative_pointer_v1_add_listener(
		zwp_relative_pointer_manager_v1_get_relative_pointer(ways, program->pointer), &way_listener, NULL);
}

struct zwp_locked_pointer_v1 *lock(struct program *program, struct wl_surface *surface, uint32_t lasts) {
	struct zwp_locked_pointer_v1 *lock =
		zwp_pointer_constraints_v1_lock_pointer(holds, surface, program->pointer, NULL, lasts);
	zwp_locked_pointer_v1_add_listener(lock, &lock_listener, NULL);
	program_settle(program);
	return lock;
}

struct zwp_confined_pointer_v1 *fence(struct program *program, struct wl_surface *surface,
		struct wl_region *where, uint32_t lasts) {
	struct zwp_confined_pointer_v1 *fence =
		zwp_pointer_constraints_v1_confine_pointer(holds, surface, program->pointer, where, lasts);
	zwp_confined_pointer_v1_add_listener(fence, &fence_listener, NULL);
	program_settle(program);
	return fence;
}

void unlock(struct program *program, struct zwp_locked_pointer_v1 *lock) {
	zwp_locked_pointer_v1_destroy(lock);
	held = false;
	program_settle(program);
}

void unfence(struct program *program, struct zwp_confined_pointer_v1 *fence) {
	zwp_confined_pointer_v1_destroy(fence);
	held = false;
	program_settle(program);
}

void push(struct program *program, double x, double y) {
	zwlr_virtual_pointer_v1_motion(program->hand, 0, wl_fixed_from_double(x), wl_fixed_from_double(y));
	zwlr_virtual_pointer_v1_frame(program->hand);
	program_settle(program);
}

bool went(double x, double y) {
	const bool right = across == x && down == y && plain_across == x && plain_down == y;
	if (!right) {
		fprintf(stderr, "it went %g,%g and %g,%g\n", across, down, plain_across, plain_down);
	}
	across = down = plain_across = plain_down = 0;
	return right;
}
