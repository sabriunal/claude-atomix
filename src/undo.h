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

#ifndef _ATOMIX_UNDO_H_
#define _ATOMIX_UNDO_H_

#include <glib.h>

G_BEGIN_DECLS

typedef struct
{
  gpointer item;
  gint src_row;
  gint src_col;
  gint dest_row;
  gint dest_col;
} UndoMove;

/* the moves made on a level, which can be undone, and the moves undone,
 * which can be made again */
typedef struct _UndoHistory UndoHistory;

UndoHistory *undo_history_new (void);

void undo_history_free (UndoHistory *history);

void undo_history_clear (UndoHistory *history);

gboolean undo_history_can_undo (UndoHistory *history);

gboolean undo_history_can_redo (UndoHistory *history);

void undo_history_push (UndoHistory *history, gpointer item,
                        gint src_row, gint src_col,
                        gint dest_row, gint dest_col);

UndoMove *undo_history_undo (UndoHistory *history);

UndoMove *undo_history_redo (UndoHistory *history);

GList *undo_history_get_moves (UndoHistory *history);

G_DEFINE_AUTOPTR_CLEANUP_FUNC (UndoHistory, undo_history_free)

G_END_DECLS

#endif /* _ATOMIX_UNDO_H_ */
