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

#ifndef _ATOMIX_TILE_PICTURE_H_
#define _ATOMIX_TILE_PICTURE_H_

#include <gtk/gtk.h>

G_BEGIN_DECLS

GtkWidget *tile_picture_new (GdkTexture * texture, gint size);

GtkWidget *tile_picture_new_for_theme_texture (GdkTexture * texture);

G_END_DECLS

#endif /* _ATOMIX_TILE_PICTURE_H_ */
