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

#include "theme.h"
#include "theme-private.h"

#include <math.h>
#include <cairo.h>
#include <librsvg/rsvg.h>

/*=================================================================
 
  Declaration of internal functions

  ---------------------------------------------------------------*/

static void theme_finalize (GObject *object);
static void destroy_theme_image (gpointer data);

G_DEFINE_FINAL_TYPE (Theme, theme, G_TYPE_OBJECT)

/*=================================================================
 
  Theme creation, initialisation and clean up

  ---------------------------------------------------------------*/

static void theme_class_init (ThemeClass *klass)
{
  G_OBJECT_CLASS (klass)->finalize = theme_finalize;
}

static void theme_init (Theme *theme)
{
  g_datalist_init (&theme->images);
}

static void theme_finalize (GObject *object)
{
  Theme *theme = THEME (object);

  g_return_if_fail (theme != NULL);

#ifdef DEBUG
  g_message ("Finalize theme");
#endif

  if (theme->name)
    g_free (theme->name);
  theme->name = NULL;

  if (theme->path)
    g_free (theme->path);
  theme->path = NULL;

  if (theme->images)
    g_datalist_clear (&theme->images);

  G_OBJECT_CLASS (theme_parent_class)->finalize (object);
}

Theme *theme_new (void)
{
  Theme *theme;
  theme = THEME (g_object_new (THEME_TYPE, NULL));
  return theme;
}

/*=================================================================
 
  Theme functions

  ---------------------------------------------------------------*/

gchar *theme_get_name (Theme *theme)
{
  g_return_val_if_fail (IS_THEME (theme), NULL);

  return theme->name;
}

static void destroy_theme_image (gpointer data)
{
  ThemeImage *ti;

  ti = (ThemeImage *) data;

  if (ti == NULL)
    return;

  if (ti->file)
    g_free (ti->file);

  if (ti->image)
    cairo_surface_destroy (ti->image);

  if (ti->decorations)
    g_slist_free (ti->decorations);

  g_free (ti);
}

/* Makes a texture from a cairo image surface; both keep their pixels
 * premultiplied, in the same order. */
static GdkTexture *texture_from_surface (cairo_surface_t *surface)
{
  g_autoptr (GBytes) bytes = NULL;
  gint height, stride;

  cairo_surface_flush (surface);

  height = cairo_image_surface_get_height (surface);
  stride = cairo_image_surface_get_stride (surface);
  bytes = g_bytes_new (cairo_image_surface_get_data (surface), (gsize) height * stride);

  return gdk_memory_texture_new (cairo_image_surface_get_width (surface), height,
                                 GDK_MEMORY_DEFAULT, bytes, stride);
}

static cairo_surface_t *create_surface (gint width, gint height)
{
  return cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);
}

/* draws an image that is not SVG, scaled to the size of the surface */
static gboolean draw_bitmap (GFile *file, cairo_surface_t *surface, GError **error)
{
  g_autoptr (GdkTexture) texture = NULL;
  g_autofree guchar *data = NULL;
  cairo_surface_t *image;
  cairo_t *cr;
  gint width, height, stride;

  texture = gdk_texture_new_from_file (file, error);
  if (texture == NULL)
    return FALSE;

  /* textures download in the format of cairo image surfaces */
  width = gdk_texture_get_width (texture);
  height = gdk_texture_get_height (texture);
  stride = cairo_format_stride_for_width (CAIRO_FORMAT_ARGB32, width);
  data = g_malloc ((gsize) height * stride);
  gdk_texture_download (texture, data, stride);
  image = cairo_image_surface_create_for_data (data, CAIRO_FORMAT_ARGB32, width, height, stride);

  cr = cairo_create (surface);
  cairo_scale (cr, (gdouble) cairo_image_surface_get_width (surface) / width,
               (gdouble) cairo_image_surface_get_height (surface) / height);
  cairo_set_source_surface (cr, image, 0, 0);
  cairo_paint (cr);
  cairo_destroy (cr);
  cairo_surface_destroy (image);

  return TRUE;
}

/* the size of an image that is not SVG */
static gboolean get_bitmap_size (GFile *file, gint *width, gint *height, GError **error)
{
  g_autoptr (GdkTexture) texture = gdk_texture_new_from_file (file, error);

  if (texture == NULL)
    return FALSE;

  *width = gdk_texture_get_width (texture);
  *height = gdk_texture_get_height (texture);
  return TRUE;
}

/* Loads the image with the given URI at the given size; a size of 0
 * means the image's own size. SVG images are rendered at that size,
 * others are scaled. */
cairo_surface_t *theme_load_image_file (const gchar *uri, gint width, gint height)
{
  g_autoptr (GFile) file = NULL;
  g_autoptr (GError) error = NULL;
  RsvgHandle *handle = NULL;
  cairo_surface_t *surface = NULL;
  gboolean is_svg;

  g_return_val_if_fail (uri != NULL, NULL);

  file = g_file_new_for_uri (uri);
  is_svg = g_str_has_suffix (uri, ".svg");

  if (is_svg)
    {
      handle = rsvg_handle_new_from_gfile_sync (file, RSVG_HANDLE_FLAGS_NONE, NULL, &error);
      if (handle == NULL)
	goto out;
    }

  if (width <= 0 || height <= 0)
    {
      if (is_svg)
	{
	  gdouble w, h;

	  if (!rsvg_handle_get_intrinsic_size_in_pixels (handle, &w, &h))
	    {
	      g_set_error (&error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
			   "image has no size of its own");
	      goto out;
	    }
	  width = (gint) ceil (w);
	  height = (gint) ceil (h);
	}
      else if (!get_bitmap_size (file, &width, &height, &error))
	goto out;
    }

  surface = create_surface (width, height);

  if (is_svg)
    {
      RsvgRectangle viewport = { 0, 0, width, height };
      cairo_t *cr = cairo_create (surface);
      gboolean drawn = rsvg_handle_render_document (handle, cr, &viewport, &error);

      cairo_destroy (cr);
      if (!drawn)
	g_clear_pointer (&surface, cairo_surface_destroy);
    }
  else if (!draw_bitmap (file, surface, &error))
    g_clear_pointer (&surface, cairo_surface_destroy);

out:
  g_clear_object (&handle);
  if (error != NULL)
    g_warning ("Couldn’t load image %s: %s", uri, error->message);

  return surface;
}

/* the image, loaded at the size the theme renders its tiles, and with
 * its alpha value applied; NULL if it cannot be loaded */
static cairo_surface_t *get_theme_image (Theme *theme, ThemeImage *ti)
{
  gint tw, th;

  if (ti == NULL || ti->loading_failed)
    return NULL;

  if (ti->image == NULL)
    {
      theme_get_tile_size (theme, &tw, &th);
      ti->image = theme_load_image_file (ti->file,
                                         tw * THEME_RENDER_SCALE,
                                         th * THEME_RENDER_SCALE);
      if (ti->image == NULL)
	ti->loading_failed = TRUE;
      else if (ti->alpha < 255)
	{
	  cairo_surface_t *faded = create_surface (cairo_image_surface_get_width (ti->image),
						   cairo_image_surface_get_height (ti->image));
	  cairo_t *cr = cairo_create (faded);

	  cairo_set_source_surface (cr, ti->image, 0, 0);
	  cairo_paint_with_alpha (cr, ti->alpha / 255.0);
	  cairo_destroy (cr);
	  cairo_surface_destroy (ti->image);
	  ti->image = faded;
	}
    }

  return ti->image;
}

/* draws the images of the tile of the given kind, one over the other */
static void draw_sub_images (Theme *theme, Tile *tile, TileSubType sub_type, cairo_t *cr)
{
  GSList *elem;

  for (elem = tile_get_sub_ids (tile, sub_type); elem != NULL; elem = elem->next)
    {
      ThemeImage *ti = g_datalist_id_get_data (&theme->images, GPOINTER_TO_QUARK (elem->data));
      cairo_surface_t *image = get_theme_image (theme, ti);

      if (image == NULL)
	continue;

      cairo_set_source_surface (cr, image, 0, 0);
      cairo_paint (cr);
    }
}

gboolean theme_apply_decoration (Theme *theme, Tile *tile)
{
  static int counter = 0;
  ThemeImage *ti;
  gint n_decorations;
  GQuark decor_id;

  if (tile == NULL)
    return FALSE;

  g_return_val_if_fail (IS_THEME (theme), FALSE);
  g_return_val_if_fail (IS_TILE (tile), FALSE);

  ti = g_datalist_id_get_data (&theme->images, tile_get_base_id (tile));
  if (ti->decorations == NULL)
    return FALSE;

  n_decorations = g_slist_length (ti->decorations);
  decor_id = GPOINTER_TO_QUARK (g_slist_nth_data (ti->decorations,
					counter++ % n_decorations));
  tile_add_sub_id (tile, decor_id, TILE_SUB_OVERLAY);

  return TRUE;
}

/* The image of a tile: its underlays, its own image and its overlays,
 * drawn one over the other. */
GdkTexture *theme_get_tile_texture (Theme *theme, Tile *tile)
{
  ThemeImage *ti;
  cairo_surface_t *base, *surface;
  GdkTexture *texture;
  cairo_t *cr;
  gint tw, th;

  g_return_val_if_fail (IS_THEME (theme), NULL);
  g_return_val_if_fail (IS_TILE (tile), NULL);

  theme_get_tile_size (theme, &tw, &th);
  surface = create_surface (tw * THEME_RENDER_SCALE, th * THEME_RENDER_SCALE);
  cr = cairo_create (surface);

  draw_sub_images (theme, tile, TILE_SUB_UNDERLAY, cr);

  ti = g_datalist_id_get_data (&theme->images, tile_get_base_id (tile));
  base = get_theme_image (theme, ti);
  if (base != NULL)
    {
      cairo_set_source_surface (cr, base, 0, 0);
      cairo_paint (cr);
    }

  draw_sub_images (theme, tile, TILE_SUB_OVERLAY, cr);

  cairo_destroy (cr);
  texture = texture_from_surface (surface);
  cairo_surface_destroy (surface);

  return texture;
}

/* the texture of one image of the theme, or NULL */
static GdkTexture *get_image_texture (Theme *theme, const gchar *name)
{
  ThemeImage *ti = g_datalist_get_data (&theme->images, name);
  cairo_surface_t *image = get_theme_image (theme, ti);

  return image != NULL ? texture_from_surface (image) : NULL;
}

GdkTexture *theme_get_selector_texture (Theme *theme)
{
  g_return_val_if_fail (IS_THEME (theme), NULL);

  return get_image_texture (theme, "cursor");
}

/* the arrows of the selector: top, right, bottom and left */
void theme_get_selector_arrow_textures (Theme *theme, GdkTexture **arrows)
{
  const gchar *names[4] = { "arrow-top", "arrow-right", "arrow-bottom", "arrow-left" };
  gint i;

  g_return_if_fail (IS_THEME (theme));

  for (i = 0; i < 4; i++)
    arrows[i] = get_image_texture (theme, names[i]);
}

void theme_get_tile_size (Theme *theme, gint *width, gint *height)
{
  *width = *height = 0;

  g_return_if_fail (IS_THEME (theme));

  *width = theme->tile_width;
  *height = theme->tile_height;
}

GdkRGBA *theme_get_background_color (Theme *theme)
{
  return &(theme->bg_color);
}

GQuark theme_add_image (Theme *theme, const gchar *src, gint alpha)
{
  ThemeImage *ti;
  gchar *filename;
  gchar *suffix;

  g_return_val_if_fail (IS_THEME (theme), 0);
  g_return_val_if_fail (src != NULL, 0);
  g_return_val_if_fail (0 <= alpha && alpha <= 255, 0);

  ti = g_new0 (ThemeImage, 1);
  ti->file = g_strdup (src);
  ti->loading_failed = FALSE;
  ti->image = NULL;
  ti->alpha = alpha;
  ti->decorations = NULL;

  filename = g_path_get_basename (src);
  suffix = g_strrstr (filename, ".");
  if (suffix != NULL)
    *suffix = '\0';

  ti->id = g_quark_from_string (filename);

  g_datalist_id_set_data_full (&theme->images,
			       ti->id, ti, destroy_theme_image);

  g_free (filename);

  return ti->id;
}

void theme_add_image_decoration (Theme *theme, GQuark base, GQuark decor)
{
  ThemeImage *ti;

  g_return_if_fail (IS_THEME (theme));

  ti = g_datalist_id_get_data (&theme->images, base);
  if (ti == NULL)
    return;

  ti->decorations = g_slist_append (ti->decorations, GQUARK_TO_POINTER (decor));
}
