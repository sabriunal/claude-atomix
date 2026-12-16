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

/* Widgets that show the images of a theme. The images have a higher
 * resolution than they are shown at, to stay sharp when the board is
 * shown scaled up. */

#include "tile-picture.h"
#include "theme.h"

/* Creates a widget showing the texture as a square of size x size */
GtkWidget *tile_picture_new (GdkTexture *texture, gint size)
{
  GtkWidget *image;

  g_return_val_if_fail (GDK_IS_TEXTURE (texture), NULL);

  image = gtk_image_new_from_paintable (GDK_PAINTABLE (texture));
  gtk_image_set_pixel_size (GTK_IMAGE (image), size);

  return image;
}

/* Creates a widget showing a theme image at its logical size, and takes
 * the texture */
GtkWidget *tile_picture_new_for_theme_texture (GdkTexture *texture)
{
  GtkWidget *picture;

  g_return_val_if_fail (GDK_IS_TEXTURE (texture), NULL);

  picture = tile_picture_new (texture, gdk_texture_get_width (texture) / THEME_RENDER_SCALE);
  g_object_unref (texture);

  return picture;
}
