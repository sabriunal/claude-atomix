/* Atomix -- a little puzzle game about atoms and molecules.
 * Copyright (C) 1999 Jens Finke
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

/* The board in motion: atoms slide to their place, and the atoms of a
 * built molecule bounce before the level is finished. */

#include "config.h"

#include <math.h>

#include "board-private.h"
#include "canvas_helper.h"

/* how long an atom takes to slide: a fixed part plus a part for each
 * tile it passes, so that even a short move gets enough frames to look
 * smooth, and long moves do not drag on */
#define ANIM_BASE_TIME      80    /* milliseconds */
#define ANIM_TIME_PER_TILE  22    /* milliseconds */
#define ANIM_MAX_TIME      400    /* milliseconds */

/* when the molecule is built, its atoms bounce one after the other */
#define CELEBRATION_BOUNCE_TIME  420    /* milliseconds, for each atom */
#define CELEBRATION_DELAY         70    /* milliseconds between the atoms */
#define CELEBRATION_REST         250    /* milliseconds after the last atom */
#define CELEBRATION_SCALE       0.3     /* how much an atom grows */

/* Moves the atom one frame further. The position follows the time that
 * has passed, so the speed does not depend on the frame rate. */
static gboolean move_item_anim (GtkWidget     *widget,
                                GdkFrameClock *frame_clock,
                                gpointer       data)
{
  AtomixBoard *board = ATOMIX_BOARD (data);
  AnimData *anim = &board->anim;
  gint64 now = gdk_frame_clock_get_frame_time (frame_clock);
  gdouble progress;

  if (anim->start_time == 0)
    anim->start_time = now;

  progress = (gdouble) (now - anim->start_time) / anim->duration;
  if (progress < 1.0) {
    /* ease in and out, so the atom neither jumps off nor stops abruptly */
    progress = (1.0 - cos (G_PI * progress)) / 2.0;
    board_place_item (board, anim->item,
                round (anim->start_x + (anim->end_x - anim->start_x) * progress),
                round (anim->start_y + (anim->end_y - anim->start_y) * progress));
    return G_SOURCE_CONTINUE;
  }

  board_place_item (board, anim->item, anim->end_x, anim->end_y);
  anim->tick_id = 0;
  anim->item = NULL;
  board_selector_move_to (board, anim->dest_row, anim->dest_col);

  if (goal_reached (board->goal, board->sce, anim->dest_row, anim->dest_col))
    {
      g_signal_emit (board, board_signals[MOLECULE_BUILT], 0);
      board_start_celebration (board);
    }
  else if (board->selector.selected)
    board_selector_select (board, board->selector.sel_item);

  return G_SOURCE_REMOVE;
}

void board_start_item_anim (AtomixBoard *board, GtkWidget *item,
                             gint start_x, gint start_y,
                             guint dest_row, guint dest_col)
{
  AnimData *anim = &board->anim;
  gint tw, th, distance, tiles;

  theme_get_tile_size (board->theme, &tw, &th);

  anim->item = item;
  anim->dest_row = dest_row;
  anim->dest_col = dest_col;
  anim->start_x = start_x;
  anim->start_y = start_y;
  convert_to_canvas (board->theme, board->env, dest_row, dest_col,
                     &anim->end_x, &anim->end_y);

  distance = MAX (ABS (anim->end_x - start_x), ABS (anim->end_y - start_y));
  tiles = (distance + tw - 1) / tw;
  anim->duration = MIN (ANIM_BASE_TIME + tiles * ANIM_TIME_PER_TILE, ANIM_MAX_TIME) * 1000;

  /* without animations, the atom is at its place in the first frame */
  if (!board_animations_enabled (board))
    anim->duration = 1;
  anim->start_time = 0;

  anim->tick_id = gtk_widget_add_tick_callback (GTK_WIDGET (board->canvas),
                                                move_item_anim, board, NULL);
}

/* whether an atom moves, or the molecule is celebrated: the player has
 * to wait */
gboolean atomix_board_is_busy (AtomixBoard *board)
{
  g_return_val_if_fail (ATOMIX_IS_BOARD (board), FALSE);

  return board->anim.tick_id != 0 || board->celebration_id != 0;
}

/* whether the system lets applications animate; it does not when motion
 * is to be reduced */
gboolean board_animations_enabled (AtomixBoard *board)
{
  gboolean enabled = TRUE;

  g_object_get (gtk_widget_get_settings (GTK_WIDGET (board->canvas)),
                "gtk-enable-animations", &enabled, NULL);

  return enabled;
}

static gint compare_positions (gconstpointer a, gconstpointer b, gpointer data)
{
  AtomixBoard *board = data;
  gint ax, ay, bx, by;

  board_get_item_position (board, (GtkWidget *) a, &ax, &ay);
  board_get_item_position (board, (GtkWidget *) b, &bx, &by);

  return ay != by ? ay - by : ax - bx;
}

/* grows and shrinks an atom around its centre; scale 1 leaves it as it is */
static void scale_item (AtomixBoard *board, GtkWidget *item, gdouble scale)
{
  GskTransform *transform = NULL;
  gint x, y, tw, th;

  board_get_item_position (board, item, &x, &y);
  theme_get_tile_size (board->theme, &tw, &th);

  transform = gsk_transform_translate (transform, &GRAPHENE_POINT_INIT (x + tw / 2.0, y + th / 2.0));
  transform = gsk_transform_scale (transform, scale, scale);
  transform = gsk_transform_translate (transform, &GRAPHENE_POINT_INIT (-tw / 2.0, -th / 2.0));
  gtk_fixed_set_child_transform (board->canvas, item, transform);
  gsk_transform_unref (transform);
}

static gboolean celebrate (GtkWidget *widget, GdkFrameClock *frame_clock, gpointer data)
{
  AtomixBoard *board = ATOMIX_BOARD (data);
  gint64 now = gdk_frame_clock_get_frame_time (frame_clock);
  gint64 elapsed, total;
  GSList *l;
  gint i;

  if (board->celebration_start == 0)
    board->celebration_start = now;
  elapsed = (now - board->celebration_start) / 1000;

  for (l = board->celebrated, i = 0; l != NULL; l = l->next, i++)
    {
      gdouble t = (gdouble) (elapsed - i * CELEBRATION_DELAY) / CELEBRATION_BOUNCE_TIME;

      if (t > 0.0 && t < 1.0)
        scale_item (board, l->data, 1.0 + CELEBRATION_SCALE * sin (G_PI * t));
      else
        scale_item (board, l->data, 1.0);
    }

  total = CELEBRATION_BOUNCE_TIME + CELEBRATION_REST +
          (gint64) MAX ((gint) g_slist_length (board->celebrated) - 1, 0) * CELEBRATION_DELAY;
  if (elapsed < total)
    return G_SOURCE_CONTINUE;

  board->celebration_id = 0;
  g_clear_pointer (&board->celebrated, g_slist_free);
  g_signal_emit (board, board_signals[LEVEL_FINISHED], 0);

  return G_SOURCE_REMOVE;
}

/* the atoms of the molecule bounce, then the level is finished */
void board_start_celebration (AtomixBoard *board)
{
  board_stop_celebration (board);
  board_selector_hide (board);

  if (!board_animations_enabled (board))
    {
      g_signal_emit (board, board_signals[LEVEL_FINISHED], 0);
      return;
    }

  board->celebrated = g_slist_sort_with_data (g_slist_copy (board->moveables),
                                              compare_positions, board);
  board->celebration_start = 0;
  board->celebration_id = gtk_widget_add_tick_callback (GTK_WIDGET (board->canvas),
                                                        celebrate, board, NULL);
}

void board_stop_celebration (AtomixBoard *board)
{
  GSList *l;

  if (board->celebration_id != 0 && board->canvas != NULL)
    gtk_widget_remove_tick_callback (GTK_WIDGET (board->canvas), board->celebration_id);
  board->celebration_id = 0;

  for (l = board->celebrated; l != NULL; l = l->next)
    scale_item (board, l->data, 1.0);
  g_clear_pointer (&board->celebrated, g_slist_free);
}

void board_stop_item_anim (AtomixBoard *board)
{
  if (board->anim.tick_id != 0 && board->canvas != NULL)
    gtk_widget_remove_tick_callback (GTK_WIDGET (board->canvas), board->anim.tick_id);

  board->anim.tick_id = 0;
  board->anim.item = NULL;
}
