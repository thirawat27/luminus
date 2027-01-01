// What is seen of a window at one moment of its way, and what there is on its way.
#ifndef LUMINUS_POSE_H
#define LUMINUS_POSE_H

#include <stdint.h>
#include <wlr/util/box.h>

// Everything that can move. What is added here goes on its way smoothly by itself.
enum part {
	PART_X, // its middle, in points of all screens together
	PART_Y,
	PART_WIDTH,
	PART_HEIGHT,
	PART_CLEAR, // from 0, when it is seen as usual, to 1, when nothing of it is seen
	PART_CORNERS, // how round they are, in points
	PART_SHADOW, // how much of its usual shadow is there, from 0 to 1
	PART_TINT, // how much of it has the color, from 0 to 1
	PARTS,
};

struct pose {
	double parts[PARTS];
	unsigned color; // of the tint, 0xrrggbb
};

// What happens to it, which says where the way begins and where it ends.
enum flow {
	FLOW_IN = 1, // it comes
	FLOW_OUT = 2, // it goes
	FLOW_BETWEEN = 4, // it is there all the time, and goes from one place to another
	FLOW_VALUE = 8, // only a number goes there, such as how large a magnifier shows everything
};

struct stage {
	enum flow flow;
	struct wlr_box here; // where it belongs
	struct wlr_box before; // where it was, with FLOW_BETWEEN
	struct wlr_box goal; // the button that stands for it on a bar, or where that would be
	struct wlr_box screen;
	double pointer_x, pointer_y;
	double corners;
	int across, down; // the way that it goes when nobody has said another one: 1 is to the right or down
};

// Where it belongs, seen as a whole.
struct pose pose_here(const struct stage *stage);
// So much of the way from one to the other, where 0 is none of it and 1 all of it.
void pose_mix(struct pose *pose, const struct pose *to, double part);

#endif
