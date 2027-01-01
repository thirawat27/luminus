#include "motion/pose.h"

struct pose pose_here(const struct stage *stage) {
	return (struct pose){.parts = {
		[PART_X] = stage->here.x + stage->here.width / 2.0,
		[PART_Y] = stage->here.y + stage->here.height / 2.0,
		[PART_WIDTH] = stage->here.width,
		[PART_HEIGHT] = stage->here.height,
		[PART_CORNERS] = stage->corners,
		[PART_SHADOW] = 1,
	}};
}

static unsigned mix_color(unsigned from, unsigned to, double part) {
	unsigned mixed = 0;
	for (int shift = 0; shift < 24; shift += 8) {
		const double one = from >> shift & 0xff, other = to >> shift & 0xff, color = one + (other - one) * part;
		mixed |= (unsigned)(color < 0 ? 0 : color > 255 ? 255 : color) << shift;
	}
	return mixed;
}

void pose_mix(struct pose *pose, const struct pose *to, double part) {
	for (int at = 0; at < PARTS; at++) {
		pose->parts[at] += (to->parts[at] - pose->parts[at]) * part;
	}
	pose->color = mix_color(pose->color, to->color, part);
}
