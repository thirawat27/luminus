// Something has happened, and is seen as a motion. What really happens is done by then or is done right after: this is only
// to look at, and clicks and keys never wait for it. Nobody here knows which motion it is, or what a window is.
#ifndef LUMINUS_ACT_H
#define LUMINUS_ACT_H

#include <stdbool.h>

#include "draw/copy.h"
#include "motion/events.h"
#include "motion/pose.h"
#include "settings/own.h"

struct server;

// What it is that moves. Without anything in `each` and `shift` nothing can be seen of it.
struct subject {
	// By this it is known: a new motion for the same one goes on where the last one is seen. NULL is none that comes back.
	const void *key;
	struct where where; // for its settings, with the screen on which it moves
	enum depth depth;
	struct wlr_box here; // where it belongs
	struct wlr_box before; // with FLOW_BETWEEN
	struct wlr_box goal; // without any width it is the middle of the lower edge of the screen
	double corners;
	bool plain; // nothing big, as others are beside it
	int across, down; // the way that it goes as usual: see struct stage
	copy_each each;
	// Shows it so many points from its place, without any copy, or NULL when that cannot be done.
	void (*shift)(void *data, int x, int y);
	void (*lands)(void *data); // on its goal, or NULL
	void *data;
};

// Before the thing is gone, with FLOW_OUT, and otherwise after it is there. A copy of what goes is made at once, and what
// comes afterwards is not asked for. False when nothing moves.
bool act(struct server *server, enum event event, enum flow flow, const struct subject *subject);
// Only to look at how it is: what goes comes back at the end.
bool act_preview(struct server *server, enum event event, enum flow flow, const struct subject *subject);
// At once, such as when the thing is gone.
void act_end(const void *key);
// The thing itself is gone, and nobody knows its motion by it any more. What goes is still seen to go.
void act_forget(const void *key);
// It belongs somewhere else now. While it comes it goes there, and when it was on its way to its place it is there at once.
void act_follow(const void *key, struct wlr_box here);
bool act_is_on(const void *key);
// Everything is where it belongs, at once, such as for somebody who clicks.
void acts_stop(void);

#endif
