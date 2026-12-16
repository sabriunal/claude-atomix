/* Atomix -- a little puzzle game about atoms and molecules.
 * Copyright (C) 1999-2001 Jens Finke
 * Copyright (C) 2005 Guilherme de S. Pastore
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 */

#ifndef _ATOMIX_THEME_H_
#define _ATOMIX_THEME_H_

#include <glib-object.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gdk/gdk.h>
#include "tile.h"

/* Tile images are rendered at this many times their logical size, so
 * that they stay sharp when the board is shown scaled up. */
#define THEME_RENDER_SCALE 4


G_BEGIN_DECLS

#define THEME_TYPE (ATOMIX_TYPE_THEME)
#define ATOMIX_TYPE_THEME (theme_get_type ())
G_DECLARE_FINAL_TYPE (Theme, theme, ATOMIX, THEME, GObject)
#define THEME(o) ATOMIX_THEME (o)
#define IS_THEME(o) ATOMIX_IS_THEME (o)



/* This class can't be directyl instantiated. Use
 * ThemeManager to get an Theme object.
 */

GdkPixbuf *theme_get_tile_image (Theme * theme, Tile * tile);

GdkRGBA *theme_get_background_color (Theme * theme);

GdkPixbuf *theme_get_selector_image (Theme * theme);

void theme_get_selector_arrow_images (Theme * theme,
				      GdkPixbuf ** arrow_images);

void theme_get_tile_size (Theme * theme, gint * width, gint * height);
gchar *theme_get_name (Theme * theme);

gboolean theme_apply_decoration (Theme * theme, Tile * tile);

G_END_DECLS

#endif /* _ATOMIX_THEME_H_ */
