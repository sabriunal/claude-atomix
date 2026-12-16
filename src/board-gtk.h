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


#ifndef _ATOMIX_BOARD_GTK_H_
#define _ATOMIX_BOARD_GTK_H_

#include <gtk/gtk.h>
#include "theme.h"
#include "playfield.h"
#include "goal.h"

G_BEGIN_DECLS

/* The board shows a level and lets the player move its atoms. */
#define ATOMIX_TYPE_BOARD (atomix_board_get_type ())
G_DECLARE_FINAL_TYPE (AtomixBoard, atomix_board, ATOMIX, BOARD, GObject)

AtomixBoard *atomix_board_new (Theme * theme, GtkFixed * canvas);

void atomix_board_set_theme (AtomixBoard * board, Theme * theme);

void atomix_board_set_playable (AtomixBoard * board, gboolean playable);

void atomix_board_init_level (AtomixBoard * board, PlayField * env,
                              PlayField * sce, Goal * goal);

void atomix_board_clear (AtomixBoard * board);

void atomix_board_print (AtomixBoard * board);

void atomix_board_hide (AtomixBoard * board);

void atomix_board_show (AtomixBoard * board);

gboolean atomix_board_can_undo (AtomixBoard * board);

gboolean atomix_board_can_redo (AtomixBoard * board);

gboolean atomix_board_undo_move (AtomixBoard * board);

gboolean atomix_board_redo_move (AtomixBoard * board);

void atomix_board_show_logo (AtomixBoard * board, gboolean visible);

gboolean atomix_board_handle_key (AtomixBoard * board, guint keyval);

gboolean atomix_board_is_busy (AtomixBoard * board);

GVariant *atomix_board_save_moves (AtomixBoard * board);

gboolean atomix_board_restore_moves (AtomixBoard * board, GVariant * moves);

G_END_DECLS

#endif /* _ATOMIX_BOARD_GTK_H_ */
