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
#include <glib/gi18n.h>
#include "math.h"
#include "canvas_helper.h"

void convert_to_playfield (Theme *theme, PlayField * playfield, gint x, gint y,
			   guint *row, guint *col)
{
  guint int_y, int_x;
  gint tile_width, tile_height;
  gint row_offset, col_offset;

  row_offset = BGR_FLOOR_ROWS / 2 - playfield_get_n_rows (playfield) / 2;
  col_offset = BGR_FLOOR_COLS / 2 - playfield_get_n_cols (playfield) / 2;
  theme_get_tile_size (theme, &tile_width, &tile_height);

  int_y = (guint) ceil (y);
  *row = (int_y / tile_height) - row_offset;

  int_x = (guint) ceil (x);
  *col = (int_x / tile_width) - col_offset;

}

void convert_to_canvas (Theme *theme, PlayField * playfield,guint row, guint col,
			gint *x, gint *y)
{
  gint tile_width, tile_height;
  gint row_offset, col_offset;

  row_offset = BGR_FLOOR_ROWS / 2 - playfield_get_n_rows (playfield) / 2;
  col_offset = BGR_FLOOR_COLS / 2 - playfield_get_n_cols (playfield) / 2;
  theme_get_tile_size (theme, &tile_width, &tile_height);

  *x = (col + col_offset) * tile_width;
  *y = (row + row_offset) * tile_height;
}

GdkTexture *create_texture_from_pixbuf (GdkPixbuf *pixbuf)
{
  GdkTexture *texture;
  GBytes *bytes;
  GdkMemoryFormat format;

  g_return_val_if_fail (GDK_IS_PIXBUF (pixbuf), NULL);

  format = gdk_pixbuf_get_has_alpha (pixbuf) ? GDK_MEMORY_R8G8B8A8 : GDK_MEMORY_R8G8B8;
  bytes = gdk_pixbuf_read_pixel_bytes (pixbuf);
  texture = gdk_memory_texture_new (gdk_pixbuf_get_width (pixbuf),
                                    gdk_pixbuf_get_height (pixbuf),
                                    format,
                                    bytes,
                                    gdk_pixbuf_get_rowstride (pixbuf));
  g_bytes_unref (bytes);

  return texture;
}

/* Creates a widget showing the texture as a square of size x size; the
 * texture may have a higher resolution, to stay sharp when scaled up. */
GtkWidget *create_picture_from_texture (GdkTexture *texture, gint size)
{
  GtkWidget *image;

  g_return_val_if_fail (GDK_IS_TEXTURE (texture), NULL);

  image = gtk_image_new_from_paintable (GDK_PAINTABLE (texture));
  gtk_image_set_pixel_size (GTK_IMAGE (image), size);

  return image;
}

/* Creates a widget showing a theme image at its logical size */
GtkWidget *create_picture_from_pixbuf (GdkPixbuf *pixbuf)
{
  GtkWidget *picture;
  GdkTexture *texture;

  g_return_val_if_fail (GDK_IS_PIXBUF (pixbuf), NULL);

  texture = create_texture_from_pixbuf (pixbuf);
  picture = create_picture_from_texture (texture,
                                         gdk_pixbuf_get_width (pixbuf) / THEME_RENDER_SCALE);
  g_object_unref (texture);

  return picture;
}
