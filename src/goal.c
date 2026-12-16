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
#include "theme.h"
#include "goal.h"
#include "canvas_helper.h"

static void goal_finalize (GObject * object);

struct _Goal
{
  GObject parent_instance;

  PlayField *pf;
  GSList *index;
};

void goal_print_offset (gpointer ptr, gpointer data);
GtkImage *create_small_item (gdouble x, gdouble y, Tile *tile);
static gboolean compare_playfield_with_goal (Goal *goal, PlayField *pf,
					     guint start_row,
					     guint start_col);

typedef struct
{
  Tile *tile;
  GSList *position;
} TileData;

typedef struct
{
  gint horiz;
  gint vert;
} PositionOffset;

G_DEFINE_FINAL_TYPE (Goal, goal, G_TYPE_OBJECT)

static void goal_class_init (GoalClass *klass)
{
  G_OBJECT_CLASS (klass)->finalize = goal_finalize;
}

static void goal_init (Goal *goal)
{
}

static void goal_finalize (GObject *object)
{
  GSList *td_it;
  GSList *pos_it;
  TileData *td;
  Goal *goal = GOAL (object);

#ifdef DEBUG
  g_message ("Finalize Goal");
#endif

  if (goal->pf)
    g_object_unref (goal->pf);

  for (td_it = goal->index; td_it != NULL; td_it = td_it->next)
    {
      td = (TileData *) td_it->data;
      g_object_unref (td->tile);

      for (pos_it = td->position; pos_it != NULL; pos_it = pos_it->next)
	g_free (pos_it->data);

      g_slist_free (td->position);
    }
  g_slist_free (goal->index);

  G_OBJECT_CLASS (goal_parent_class)->finalize (object);
}

static int find_tile (gconstpointer p1, gconstpointer p2)
{
  TileData *td1;
  TileData *td2;

  td1 = (TileData *) p1;
  td2 = (TileData *) p2;

  g_return_val_if_fail (IS_TILE (td1->tile), 1);
  g_return_val_if_fail (IS_TILE (td2->tile), 1);

  if (tile_is_equal (td1->tile, td2->tile))
    return 0;
  else
    return 1;
}

Goal *goal_new (PlayField *pf)
{
  Goal *goal;
  guint row, col;
  Tile *tile;

  goal = GOAL (g_object_new (GOAL_TYPE, NULL));

  goal->pf = g_object_ref (pf);

  /* initialise index */
  goal->index = NULL;

  for (row = 0; row < playfield_get_n_rows (pf); row++)
    {
      for (col = 0; col < playfield_get_n_cols (pf); col++)
	{
	  tile = playfield_get_tile (pf, row, col);

	  if (tile && tile_get_tile_type (tile) == TILE_TYPE_ATOM)
	    {
	      TileData pattern;
	      TileData *td;
	      PositionOffset *po;
	      GSList *result = NULL;

	      po = g_new0 (PositionOffset, 1);
	      po->horiz = col;
	      po->vert = row;

	      pattern.tile = tile;
	      pattern.position = NULL;
	      result = g_slist_find_custom (goal->index,
					    &pattern,
					    (GCompareFunc) find_tile);
	      if (result == NULL)
		{
		  td = g_new0 (TileData, 1);
		  td->tile = g_object_ref (tile);
		  td->position = NULL;
		  goal->index = g_slist_append (goal->index, td);
		}
	      else
		{
		  td = (TileData *) result->data;
		}

	      td->position = g_slist_append (td->position, po);
	    }

	  if (tile)
	    g_object_unref (tile);
	}
    }

  return goal;
}

PlayField *goal_get_playfield (Goal *goal)
{
  g_return_val_if_fail (IS_GOAL (goal), NULL);
  g_object_ref (goal->pf);

  return goal->pf;
}

gboolean goal_reached (Goal *goal, PlayField *pf,
		       guint row_anchor, guint col_anchor)
{
  GSList *result;
  GSList *it;
  gboolean comp_res = FALSE;
  Tile *tile;
  TileData *td;
  TileData pattern;
  PositionOffset *po;
  guint start_row;
  guint start_col;

  g_return_val_if_fail (IS_GOAL (goal), FALSE);
  g_return_val_if_fail (goal->index != NULL, FALSE);
  g_return_val_if_fail (IS_PLAYFIELD (goal->pf), FALSE);
  g_return_val_if_fail (IS_PLAYFIELD (pf), FALSE);

  tile = playfield_get_tile (pf, row_anchor, col_anchor);
  if (tile == NULL)
    return FALSE;

  pattern.tile = tile;
  pattern.position = NULL;
  result = g_slist_find_custom (goal->index, &pattern,
				(GCompareFunc) find_tile);

  if (result == NULL)
    return FALSE;
  td = (TileData *) result->data;

  for (it = td->position; it != NULL && !comp_res; it = it->next)
    {
      po = (PositionOffset *) it->data;
      start_row = row_anchor - po->vert;
      start_col = col_anchor - po->horiz;

      if (start_row < playfield_get_n_rows (pf) &&
	  start_col < playfield_get_n_cols (pf))
	{
	  comp_res =
	    compare_playfield_with_goal (goal, pf, start_row, start_col);
	}
    }

  return comp_res;
}

static gboolean compare_playfield_with_goal (Goal *goal, PlayField *pf,
					     guint start_row, guint start_col)
{
  Tile *pf_tile;
  Tile *goal_tile;
  gint pf_row;
  gint pf_col;
  gint goal_row;
  gint goal_col;
  gint end_row;
  gint end_col;
  gboolean result;

  end_row =
    MIN (start_row + playfield_get_n_rows (goal->pf),
	 playfield_get_n_rows (pf));
  end_col =
    MIN (start_col + playfield_get_n_cols (goal->pf),
	 playfield_get_n_cols (pf));
  result = TRUE;

  for (pf_row = start_row, goal_row = 0; pf_row < end_row && result;
       pf_row++, goal_row++)
    {
      for (pf_col = start_col, goal_col = 0; pf_col < end_col && result;
	   pf_col++, goal_col++)
	{
	  goal_tile = playfield_get_tile (goal->pf, goal_row, goal_col);
	  pf_tile = playfield_get_tile (pf, pf_row, pf_col);

	  if (goal_tile)
	    {
	      if (tile_get_tile_type (goal_tile) == TILE_TYPE_ATOM)
		{
		  if (!pf_tile)
		    result = FALSE;
		  else if (!tile_is_equal (goal_tile, pf_tile))
		    result = FALSE;
		}
	      g_object_unref (goal_tile);
	    }

	  if (pf_tile)
	    g_object_unref (pf_tile);
	}
    }

  return result;
}
