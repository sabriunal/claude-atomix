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
#include "undo.h"

struct _UndoHistory
{
  GSList *done;			/* the moves made, the last one first */
  GSList *undone;		/* the moves undone, the last one first */
};

UndoHistory *undo_history_new (void)
{
  return g_new0 (UndoHistory, 1);
}

void undo_history_free (UndoHistory *history)
{
  if (history == NULL)
    return;

  undo_history_clear (history);
  g_free (history);
}

void undo_history_clear (UndoHistory *history)
{
  g_return_if_fail (history != NULL);

  g_slist_free_full (history->done, g_free);
  history->done = NULL;
  g_slist_free_full (history->undone, g_free);
  history->undone = NULL;
}

gboolean undo_history_can_undo (UndoHistory *history)
{
  g_return_val_if_fail (history != NULL, FALSE);

  return history->done != NULL;
}

gboolean undo_history_can_redo (UndoHistory *history)
{
  g_return_val_if_fail (history != NULL, FALSE);

  return history->undone != NULL;
}

/* records a move made; the undone moves can no longer be made again */
void undo_history_push (UndoHistory *history, gpointer item,
                        gint src_row, gint src_col,
                        gint dest_row, gint dest_col)
{
  UndoMove *move;

  g_return_if_fail (history != NULL);

  move = g_new0 (UndoMove, 1);
  move->item = item;
  move->src_row = src_row;
  move->src_col = src_col;
  move->dest_row = dest_row;
  move->dest_col = dest_col;

  g_slist_free_full (history->undone, g_free);
  history->undone = NULL;

  history->done = g_slist_prepend (history->done, move);
}

/* Moves the last move made to the undone ones, and returns a copy of it,
 * which the caller frees; NULL if no move was made. */
UndoMove *undo_history_undo (UndoHistory *history)
{
  UndoMove *move;

  g_return_val_if_fail (history != NULL, NULL);

  if (history->done == NULL)
    return NULL;

  move = history->done->data;
  history->done = g_slist_delete_link (history->done, history->done);
  history->undone = g_slist_prepend (history->undone, move);

  return g_memdup2 (move, sizeof (UndoMove));
}

/* Returns the moves made, the first one first. The list is to be freed
 * with g_list_free(); the moves belong to the history. */
GList *undo_history_get_moves (UndoHistory *history)
{
  GList *moves = NULL;
  GSList *l;

  g_return_val_if_fail (history != NULL, NULL);

  /* the history keeps the last move first */
  for (l = history->done; l != NULL; l = l->next)
    moves = g_list_prepend (moves, l->data);

  return moves;
}

/* Moves the last undone move back to the moves made, and returns a copy
 * of it, which the caller frees; NULL if no move was undone. */
UndoMove *undo_history_redo (UndoHistory *history)
{
  UndoMove *move;

  g_return_val_if_fail (history != NULL, NULL);

  if (history->undone == NULL)
    return NULL;

  move = history->undone->data;
  history->undone = g_slist_delete_link (history->undone, history->undone);
  history->done = g_slist_prepend (history->done, move);

  return g_memdup2 (move, sizeof (UndoMove));
}
