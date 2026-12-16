/* Atomix -- a little puzzle game about atoms and molecules.
 * Copyright (C) 2001 Jens Finke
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

#include "goal-view.h"
#include "canvas_helper.h"

#include <math.h>

#define SCALE_FACTOR 0.9

struct _GoalView
{
  GtkFixed *fixed;
  Theme *theme;
  Goal *goal;			/* the goal shown, if any */
  GSList *items;		/* the widgets of the atoms */
};

GoalView *goal_view_new (Theme *theme, GtkFixed *fixed)
{
  GoalView *view;

  g_return_val_if_fail (IS_THEME (theme), NULL);
  g_return_val_if_fail (GTK_IS_FIXED (fixed), NULL);

  view = g_new0 (GoalView, 1);
  view->fixed = g_object_ref (fixed);
  view->theme = g_object_ref (theme);

  return view;
}

void goal_view_free (GoalView *view)
{
  if (view == NULL)
    return;

  /* the widgets are left to the window, which may be gone already */
  g_slist_free (view->items);
  g_clear_object (&view->goal);
  g_clear_object (&view->theme);
  g_clear_object (&view->fixed);
  g_free (view);
}

static void create_small_item (GoalView *view, gdouble x, gdouble y, Tile *tile)
{
  GdkPixbuf *pixbuf;
  GdkTexture *texture;
  GtkWidget *item;
  gint tile_width, tile_height;

  theme_get_tile_size (view->theme, &tile_width, &tile_height);
  pixbuf = theme_get_tile_image (view->theme, tile);
  g_return_if_fail (pixbuf != NULL);

  texture = create_texture_from_pixbuf (pixbuf);
  item = create_picture_from_texture (texture, (gint) round (tile_width * SCALE_FACTOR));
  g_object_unref (texture);
  g_object_unref (pixbuf);

  view->items = g_slist_prepend (view->items, item);
  gtk_fixed_put (view->fixed, item, x, y);
}

static void render_view (GoalView *view)
{
  PlayField *pf;
  guint row, col;
  gint tile_width, tile_height;

  theme_get_tile_size (view->theme, &tile_width, &tile_height);

  pf = goal_get_playfield (view->goal);

  for (row = 0; row < playfield_get_n_rows (pf); row++)
    for (col = 0; col < playfield_get_n_cols (pf); col++)
      {
        Tile *tile = playfield_get_tile (pf, row, col);

        if (tile == NULL)
          continue;

        if (tile_get_tile_type (tile) == TILE_TYPE_ATOM)
          create_small_item (view,
                             col * tile_width * SCALE_FACTOR,
                             row * tile_height * SCALE_FACTOR,
                             tile);
        g_object_unref (tile);
      }

  g_object_unref (pf);
}

/* shows the goal, or nothing if it is NULL */
void goal_view_render (GoalView *view, Goal *goal)
{
  g_return_if_fail (view != NULL);
  g_return_if_fail (goal == NULL || IS_GOAL (goal));

  if (goal != NULL)
    g_object_ref (goal);
  goal_view_clear (view);
  view->goal = goal;

  if (view->goal != NULL)
    render_view (view);
}

/* draws the goal shown with another theme */
void goal_view_set_theme (GoalView *view, Theme *theme)
{
  Goal *goal;

  g_return_if_fail (view != NULL);
  g_return_if_fail (IS_THEME (theme));

  g_set_object (&view->theme, theme);

  goal = view->goal != NULL ? g_object_ref (view->goal) : NULL;
  goal_view_render (view, goal);
  g_clear_object (&goal);
}

static void remove_child (gpointer widget, gpointer data)
{
  GoalView *view = data;

  gtk_fixed_remove (view->fixed, GTK_WIDGET (widget));
}

void goal_view_clear (GoalView *view)
{
  g_return_if_fail (view != NULL);

  g_slist_foreach (view->items, remove_child, view);
  g_clear_pointer (&view->items, g_slist_free);
  g_clear_object (&view->goal);
}
