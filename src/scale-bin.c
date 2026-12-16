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


#include "scale-bin.h"

/* the smallest scale the child may be shrunk to */
#define MIN_SCALE 0.5

struct _AtomixScaleBin
{
  GtkWidget parent_instance;
  GtkWidget *child;
};

G_DEFINE_FINAL_TYPE (AtomixScaleBin, atomix_scale_bin, GTK_TYPE_WIDGET)

enum
{
  PROP_0,
  PROP_CHILD,
  N_PROPS
};

static GParamSpec *properties[N_PROPS];

static void
atomix_scale_bin_measure (GtkWidget      *widget,
                          GtkOrientation  orientation,
                          int             for_size,
                          int            *minimum,
                          int            *natural,
                          int            *minimum_baseline,
                          int            *natural_baseline)
{
  AtomixScaleBin *self = ATOMIX_SCALE_BIN (widget);
  int child_natural = 0;

  if (self->child != NULL && gtk_widget_should_layout (self->child))
    gtk_widget_measure (self->child, orientation, -1,
                        NULL, &child_natural, NULL, NULL);

  *minimum = (int) (child_natural * MIN_SCALE);
  *natural = child_natural;
}

static void
atomix_scale_bin_size_allocate (GtkWidget *widget,
                                int        width,
                                int        height,
                                int        baseline)
{
  AtomixScaleBin *self = ATOMIX_SCALE_BIN (widget);
  GtkRequisition natural;
  GskTransform *transform;
  float scale;

  if (self->child == NULL || !gtk_widget_should_layout (self->child))
    return;

  gtk_widget_get_preferred_size (self->child, NULL, &natural);
  if (natural.width <= 0 || natural.height <= 0)
    {
      gtk_widget_allocate (self->child, width, height, -1, NULL);
      return;
    }

  scale = MIN ((float) width / natural.width, (float) height / natural.height);

  transform = gsk_transform_translate (NULL,
                                       &GRAPHENE_POINT_INIT ((width - natural.width * scale) / 2,
                                                             (height - natural.height * scale) / 2));
  transform = gsk_transform_scale (transform, scale, scale);

  gtk_widget_allocate (self->child, natural.width, natural.height, -1, transform);
}

static GtkSizeRequestMode
atomix_scale_bin_get_request_mode (GtkWidget *widget)
{
  return GTK_SIZE_REQUEST_CONSTANT_SIZE;
}

static void
atomix_scale_bin_get_property (GObject    *object,
                               guint       prop_id,
                               GValue     *value,
                               GParamSpec *pspec)
{
  AtomixScaleBin *self = ATOMIX_SCALE_BIN (object);

  switch (prop_id)
    {
    case PROP_CHILD:
      g_value_set_object (value, self->child);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
atomix_scale_bin_set_property (GObject      *object,
                               guint         prop_id,
                               const GValue *value,
                               GParamSpec   *pspec)
{
  AtomixScaleBin *self = ATOMIX_SCALE_BIN (object);

  switch (prop_id)
    {
    case PROP_CHILD:
      atomix_scale_bin_set_child (self, g_value_get_object (value));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
atomix_scale_bin_dispose (GObject *object)
{
  AtomixScaleBin *self = ATOMIX_SCALE_BIN (object);

  g_clear_pointer (&self->child, gtk_widget_unparent);

  G_OBJECT_CLASS (atomix_scale_bin_parent_class)->dispose (object);
}

static void
atomix_scale_bin_class_init (AtomixScaleBinClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->get_property = atomix_scale_bin_get_property;
  object_class->set_property = atomix_scale_bin_set_property;
  object_class->dispose = atomix_scale_bin_dispose;

  widget_class->measure = atomix_scale_bin_measure;
  widget_class->size_allocate = atomix_scale_bin_size_allocate;
  widget_class->get_request_mode = atomix_scale_bin_get_request_mode;

  properties[PROP_CHILD] =
    g_param_spec_object ("child", NULL, NULL,
                         GTK_TYPE_WIDGET,
                         G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS | G_PARAM_EXPLICIT_NOTIFY);

  g_object_class_install_properties (object_class, N_PROPS, properties);
}

static void
atomix_scale_bin_init (AtomixScaleBin *self)
{
}

GtkWidget *
atomix_scale_bin_new (void)
{
  return g_object_new (ATOMIX_TYPE_SCALE_BIN, NULL);
}

GtkWidget *
atomix_scale_bin_get_child (AtomixScaleBin *self)
{
  g_return_val_if_fail (ATOMIX_IS_SCALE_BIN (self), NULL);

  return self->child;
}

void
atomix_scale_bin_set_child (AtomixScaleBin *self,
                            GtkWidget      *child)
{
  g_return_if_fail (ATOMIX_IS_SCALE_BIN (self));
  g_return_if_fail (child == NULL || GTK_IS_WIDGET (child));

  if (self->child == child)
    return;

  g_clear_pointer (&self->child, gtk_widget_unparent);

  if (child != NULL)
    {
      self->child = child;
      gtk_widget_set_parent (child, GTK_WIDGET (self));
    }

  g_object_notify_by_pspec (G_OBJECT (self), properties[PROP_CHILD]);
}
