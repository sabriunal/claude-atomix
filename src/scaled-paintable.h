/* Atomix -- a little puzzle game about atoms and molecules.
 * Copyright (C) 2026 Sabri Ünal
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

#ifndef _ATOMIX_SCALED_PAINTABLE_H_
#define _ATOMIX_SCALED_PAINTABLE_H_

#include <gtk/gtk.h>

G_BEGIN_DECLS

/* A paintable that shows a texture at a given size. The texture may have
 * a higher resolution than that size, so it stays sharp when scaled up. */
#define ATOMIX_TYPE_SCALED_PAINTABLE (atomix_scaled_paintable_get_type ())
G_DECLARE_FINAL_TYPE (AtomixScaledPaintable, atomix_scaled_paintable, ATOMIX, SCALED_PAINTABLE, GObject)

GdkPaintable *atomix_scaled_paintable_new (GdkTexture *texture, int width, int height);

GdkPaintable *atomix_scaled_paintable_new_for_svg_resource (const char *path, int scale);

G_END_DECLS

#endif /* _ATOMIX_SCALED_PAINTABLE_H_ */
