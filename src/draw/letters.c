#include "draw/letters.h"

#include <math.h>
#include <pango/pangocairo.h>
#include <stdbool.h>

enum {
	LEAST = 4, // points of a font
	USUAL = 10,
	MOST = 40,
};

static PangoFontMap *fonts; // NULL as long as nobody has needed letters
static PangoContext *context;

static bool begin(void) {
	if (context != NULL) {
		return true;
	}
	fonts = pango_cairo_font_map_new();
	context = fonts != NULL ? pango_font_map_create_context(fonts) : NULL;
	cairo_font_options_t *options = cairo_font_options_create();
	if (context != NULL) {
		// The same on every screen, and so that a text does not get wider or narrower with the scale.
		cairo_font_options_set_antialias(options, CAIRO_ANTIALIAS_GRAY);
		cairo_font_options_set_hint_style(options, CAIRO_HINT_STYLE_SLIGHT);
		cairo_font_options_set_hint_metrics(options, CAIRO_HINT_METRICS_OFF);
		pango_cairo_context_set_font_options(context, options);
	}
	cairo_font_options_destroy(options);
	return context != NULL;
}

static PangoLayout *lay(const char *text, const char *font) {
	PangoLayout *layout = pango_layout_new(context);
	PangoFontDescription *wanted = pango_font_description_from_string(font);
	const int size = pango_font_description_get_size(wanted) / PANGO_SCALE;
	pango_font_description_set_size(wanted, (size < 1 ? USUAL : size < LEAST ? LEAST : size > MOST ? MOST : size) * PANGO_SCALE);
	pango_layout_set_font_description(layout, wanted);
	pango_font_description_free(wanted);
	pango_layout_set_single_paragraph_mode(layout, TRUE);
	pango_layout_set_text(layout, text, -1);
	return layout;
}

static PangoRectangle room_of(PangoLayout *layout) {
	PangoRectangle room;
	pango_layout_get_extents(layout, NULL, &room);
	return room;
}

int letters_width(const char *text, const char *font) {
	if (text[0] == '\0' || !begin()) {
		return 0;
	}
	PangoLayout *layout = lay(text, font);
	const int width = (int)ceil((double)room_of(layout).width / PANGO_SCALE);
	g_object_unref(layout);
	return width;
}

int letters_height(const char *font) {
	if (!begin()) {
		return 0;
	}
	PangoLayout *layout = lay("Ag", font);
	const int height = (int)ceil((double)room_of(layout).height / PANGO_SCALE);
	g_object_unref(layout);
	return height;
}

void letters_draw(struct canvas *canvas, struct letters_place place, const char *text, const char *font, struct paint paint) {
	const struct canvas_dots dots = canvas_dots(canvas);
	if (text[0] == '\0' || place.width < 1 || !begin()) {
		return;
	}
	cairo_surface_t *surface = cairo_image_surface_create_for_data((unsigned char *)dots.pixels, CAIRO_FORMAT_ARGB32,
		dots.width, dots.height, dots.width * (int)sizeof(dots.pixels[0]));
	cairo_t *pen = cairo_create(surface);
	cairo_scale(pen, dots.scale, dots.scale);
	cairo_rectangle(pen, place.x, place.y, place.width, place.height);
	cairo_clip(pen);
	cairo_set_source_rgba(pen, (paint.color >> 16 & 0xff) / 255.0, (paint.color >> 8 & 0xff) / 255.0,
		(paint.color & 0xff) / 255.0, paint.strength);
	pango_cairo_update_context(pen, context);
	PangoLayout *layout = lay(text, font);
	PangoRectangle room = room_of(layout);
	if (room.width > place.width * PANGO_SCALE) {
		pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
		pango_layout_set_width(layout, (int)(place.width * PANGO_SCALE));
		room = room_of(layout);
	}
	const double left = place.width - (double)room.width / PANGO_SCALE;
	const double above = place.height - (double)room.height / PANGO_SCALE;
	cairo_move_to(pen, place.x + left * place.along - (double)room.x / PANGO_SCALE, place.y + above / 2);
	pango_cairo_show_layout(pen, layout);
	g_object_unref(layout);
	cairo_destroy(pen);
	cairo_surface_destroy(surface);
}

void letters_finish(void) {
	if (context != NULL) {
		g_object_unref(context);
		context = NULL;
	}
	if (fonts != NULL) {
		g_object_unref(fonts);
		fonts = NULL;
	}
	pango_cairo_font_map_set_default(NULL);
}
