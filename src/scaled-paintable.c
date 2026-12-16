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


#include "scaled-paintable.h"

#include <math.h>
#include <librsvg/rsvg.h>

struct _AtomixScaledPaintable
{
  GObject parent_instance;
  GdkTexture *texture;
  int width;
  int height;
};

static void atomix_scaled_paintable_iface_init (GdkPaintableInterface *iface);

G_DEFINE_FINAL_TYPE_WITH_CODE (AtomixScaledPaintable, atomix_scaled_paintable, G_TYPE_OBJECT,
                               G_IMPLEMENT_INTERFACE (GDK_TYPE_PAINTABLE,
                                                      atomix_scaled_paintable_iface_init))

static void
atomix_scaled_paintable_snapshot (GdkPaintable *paintable,
                                  GdkSnapshot  *snapshot,
                                  double        width,
                                  double        height)
{
  AtomixScaledPaintable *self = ATOMIX_SCALED_PAINTABLE (paintable);

  gdk_paintable_snapshot (GDK_PAINTABLE (self->texture), snapshot, width, height);
}

static int
atomix_scaled_paintable_get_intrinsic_width (GdkPaintable *paintable)
{
  return ATOMIX_SCALED_PAINTABLE (paintable)->width;
}

static int
atomix_scaled_paintable_get_intrinsic_height (GdkPaintable *paintable)
{
  return ATOMIX_SCALED_PAINTABLE (paintable)->height;
}

static GdkPaintableFlags
atomix_scaled_paintable_get_flags (GdkPaintable *paintable)
{
  return GDK_PAINTABLE_STATIC_SIZE | GDK_PAINTABLE_STATIC_CONTENTS;
}

static void
atomix_scaled_paintable_iface_init (GdkPaintableInterface *iface)
{
  iface->snapshot = atomix_scaled_paintable_snapshot;
  iface->get_intrinsic_width = atomix_scaled_paintable_get_intrinsic_width;
  iface->get_intrinsic_height = atomix_scaled_paintable_get_intrinsic_height;
  iface->get_flags = atomix_scaled_paintable_get_flags;
}

static void
atomix_scaled_paintable_dispose (GObject *object)
{
  AtomixScaledPaintable *self = ATOMIX_SCALED_PAINTABLE (object);

  g_clear_object (&self->texture);

  G_OBJECT_CLASS (atomix_scaled_paintable_parent_class)->dispose (object);
}

static void
atomix_scaled_paintable_class_init (AtomixScaledPaintableClass *klass)
{
  G_OBJECT_CLASS (klass)->dispose = atomix_scaled_paintable_dispose;
}

static void
atomix_scaled_paintable_init (AtomixScaledPaintable *self)
{
}

GdkPaintable *
atomix_scaled_paintable_new (GdkTexture *texture,
                             int         width,
                             int         height)
{
  AtomixScaledPaintable *self;

  g_return_val_if_fail (GDK_IS_TEXTURE (texture), NULL);

  self = g_object_new (ATOMIX_TYPE_SCALED_PAINTABLE, NULL);
  self->texture = g_object_ref (texture);
  self->width = width;
  self->height = height;

  return GDK_PAINTABLE (self);
}

/* Renders an SVG image from the resources at scale times its own size,
 * and returns a paintable showing it at its own size. */
GdkPaintable *
atomix_scaled_paintable_new_for_svg_resource (const char *path,
                                              int         scale)
{
  GdkPaintable *paintable = NULL;
  GdkTexture *texture;
  RsvgHandle *handle;
  RsvgRectangle viewport;
  cairo_surface_t *surface;
  cairo_t *cr;
  GFile *file;
  GBytes *bytes;
  GError *error = NULL;
  gchar *uri;
  double w, h;
  int width, height;

  g_return_val_if_fail (path != NULL, NULL);
  g_return_val_if_fail (scale > 0, NULL);

  uri = g_strconcat ("resource://", path, NULL);
  file = g_file_new_for_uri (uri);
  g_free (uri);

  handle = rsvg_handle_new_from_gfile_sync (file, RSVG_HANDLE_FLAGS_NONE, NULL, &error);
  g_object_unref (file);
  if (handle == NULL)
    goto out;

  if (!rsvg_handle_get_intrinsic_size_in_pixels (handle, &w, &h))
    {
      g_set_error (&error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "image has no size of its own");
      g_object_unref (handle);
      goto out;
    }
  width = (int) ceil (w);
  height = (int) ceil (h);

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width * scale, height * scale);
  cr = cairo_create (surface);
  viewport.x = 0;
  viewport.y = 0;
  viewport.width = width * scale;
  viewport.height = height * scale;

  if (rsvg_handle_render_document (handle, cr, &viewport, &error))
    {
      cairo_surface_flush (surface);
      /* cairo's ARGB32 is the default memory format of GDK */
      bytes = g_bytes_new (cairo_image_surface_get_data (surface),
                           (gsize) cairo_image_surface_get_stride (surface) * height * scale);
      texture = gdk_memory_texture_new (width * scale, height * scale,
                                        GDK_MEMORY_DEFAULT, bytes,
                                        cairo_image_surface_get_stride (surface));
      g_bytes_unref (bytes);

      paintable = atomix_scaled_paintable_new (texture, width, height);
      g_object_unref (texture);
    }

  cairo_destroy (cr);
  cairo_surface_destroy (surface);
  g_object_unref (handle);

out:
  if (error != NULL)
    {
      g_warning ("Couldn’t load image %s: %s", path, error->message);
      g_error_free (error);
    }

  return paintable;
}
