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
#include "main.h"
#include "undo.h"

extern AtomixApp *app;
static GSList *undo_stack = NULL;
/* the moves undone, the last one first; a new move forgets them */
static GSList *redo_stack = NULL;

gboolean undo_exists (void)
{
  return ((undo_stack == NULL) ? FALSE : TRUE);
}

gboolean redo_exists (void)
{
  return redo_stack != NULL;
}

static void clear_stack (GSList **stack)
{
  g_slist_free_full (*stack, g_free);
  *stack = NULL;
}

void undo_clear (void)
{
  clear_stack (&undo_stack);
  clear_stack (&redo_stack);
}

static void push_move (UndoMove *move)
{
  undo_stack = g_slist_prepend (undo_stack, move);
}

void undo_push_move (gpointer item, gint src_row, gint src_col,
		     gint dest_row, gint dest_col)
{
  UndoMove *move = g_new0 (UndoMove, 1);

  /* a new move makes the undone ones impossible to repeat */
  clear_stack (&redo_stack);

  move->item = item;
  move->src_row = src_row;
  move->src_col = src_col;
  move->dest_row = dest_row;
  move->dest_col = dest_col;

  push_move (move);
}

UndoMove *undo_pop_move (void)
{
  UndoMove *move;

  if (undo_stack == NULL)
    return NULL;

  move = (UndoMove *) undo_stack->data;
  undo_stack = g_slist_delete_link (undo_stack, undo_stack);

  /* keep a copy, so that the move can be made again */
  redo_stack = g_slist_prepend (redo_stack, g_memdup2 (move, sizeof (UndoMove)));

  if (undo_stack == NULL)
    app->state = GAME_STATE_RUNNING_UNMOVED;
  update_menu_item_state ();

  return move;
}

/* Takes the last undone move, which is to be made again; it counts as
 * done from now on. The caller frees it. */
UndoMove *redo_pop_move (void)
{
  UndoMove *move;

  if (redo_stack == NULL)
    return NULL;

  move = (UndoMove *) redo_stack->data;
  redo_stack = g_slist_delete_link (redo_stack, redo_stack);

  push_move (g_memdup2 (move, sizeof (UndoMove)));

  app->state = GAME_STATE_RUNNING;
  update_menu_item_state ();

  return move;
}
