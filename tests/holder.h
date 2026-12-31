// A program that holds the pointer and hears how far the hand goes, for the tests.
#ifndef LUMINUS_TEST_HOLDER_H
#define LUMINUS_TEST_HOLDER_H

#include <stdbool.h>
#include <stdint.h>

struct program;
struct wl_region;
struct wl_surface;

extern bool held; // by the program
extern unsigned begun, ended; // how often

void holder_start(struct program *program);
// It wants the pointer to stand still, or not to leave the surface or this part of it. `lasts` is for one time or more.
struct zwp_locked_pointer_v1 *lock(struct program *program, struct wl_surface *surface, uint32_t lasts);
struct zwp_confined_pointer_v1 *fence(struct program *program, struct wl_surface *surface, struct wl_region *where,
	uint32_t lasts);
void unlock(struct program *program, struct zwp_locked_pointer_v1 *lock);
void unfence(struct program *program, struct zwp_confined_pointer_v1 *fence);
// The hand moves the mouse so far.
void push(struct program *program, double x, double y);
// Whether that is how far the hand has gone since the last question.
bool went(double x, double y);

#endif
