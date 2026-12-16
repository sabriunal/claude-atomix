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

/* What the parts of the board share: board-gtk.c draws the level and
 * keeps the moves, board-animation.c moves the atoms and celebrates the
 * molecule, and board-selector.c lets the player choose and push atoms. */

#ifndef _ATOMIX_BOARD_PRIVATE_H_
#define _ATOMIX_BOARD_PRIVATE_H_

#include "board-gtk.h"
#include "undo.h"

G_BEGIN_DECLS

/* the size of the floor, in tiles; a level is shown in its middle */
#define BOARD_FLOOR_ROWS 15
#define BOARD_FLOOR_COLS 15

typedef struct
{
  guint tick_id;		/* non-zero while an atom is moving */
  GtkWidget *item;		/* the moving atom */
  gint dest_row;
  gint dest_col;
  gint start_x, start_y;	/* positions on the canvas */
  gint end_x, end_y;
  gint64 start_time;		/* frame time of the first frame, 0 before it */
  gint64 duration;		/* in microseconds */
} AnimData;

typedef struct
{
  guint row;
  guint col;
  gboolean selected;
  gboolean mouse_steering;
  GtkWidget *sel_item;
  GtkWidget *selector;
  GSList *arrows;
  GtkWidget *arrow_left;
  GtkWidget *arrow_right;
  GtkWidget *arrow_top;
  GtkWidget *arrow_bottom;
} SelectorData;

typedef enum
{
  UP,
  DOWN,
  LEFT,
  RIGHT
} ItemDirection;

struct _AtomixBoard
{
  GObject parent_instance;

  GtkFixed *canvas;
  Theme *theme;
  PlayField *env;		/* the walls and the floor */
  PlayField *sce;		/* the atoms, and the walls they stop at */
  PlayField *shadow;		/* the shadows of the walls */
  Goal *goal;			/* the molecule to build */
  gboolean playable;		/* whether the player may move atoms */

  AnimData anim;
  guint celebration_id;		/* non-zero while the molecule is celebrated */
  gint64 celebration_start;	/* frame time of its first frame */
  GSList *celebrated;		/* its atoms, in the order they bounce */
  SelectorData selector;
  GSList *moveables;		/* the widgets of the atoms */
  GSList *items;		/* the widgets of the level */
  GtkWidget *logo;
  GtkEventController *key_controller;
  UndoHistory *history;
};

enum
{
  MOVES_CHANGED,
  MOLECULE_BUILT,
  LEVEL_FINISHED,
  N_SIGNALS
};

extern guint board_signals[N_SIGNALS];

/* board-gtk.c */
void board_tile_to_canvas (AtomixBoard *board, guint row, guint col, gint *x, gint *y);
void board_canvas_to_tile (AtomixBoard *board, gint x, gint y, guint *row, guint *col);
void board_get_item_position (AtomixBoard *board, GtkWidget *item, gint *x, gint *y);
void board_place_item (AtomixBoard *board, GtkWidget *item, gint x, gint y);
GtkWidget *board_get_item_at (AtomixBoard *board, guint row, guint col);
void board_get_item_row_col (AtomixBoard *board, GtkWidget *item, guint *row, guint *col);
void board_move_item (AtomixBoard *board, GtkWidget *item, ItemDirection direc);
void board_hide_widget (gpointer widget, gpointer data);

/* board-animation.c */
void board_start_item_anim (AtomixBoard *board, GtkWidget *item,
                            gint start_x, gint start_y,
                            guint dest_row, guint dest_col);
void board_stop_item_anim (AtomixBoard *board);
gboolean board_animations_enabled (AtomixBoard *board);
void board_start_celebration (AtomixBoard *board);
void board_stop_celebration (AtomixBoard *board);

/* board-selector.c */
void board_selector_create (AtomixBoard *board);
void board_selector_move_to (AtomixBoard *board, guint row, guint col);
void board_selector_select (AtomixBoard *board, GtkWidget *item);
void board_selector_unselect (AtomixBoard *board);
void board_selector_show (AtomixBoard *board);
void board_selector_hide (AtomixBoard *board);
void board_selector_arrows_show (AtomixBoard *board);
void board_selector_arrows_hide (AtomixBoard *board);
void board_on_atom_pressed (GtkGestureClick *gesture, gint n_press,
                            gdouble x, gdouble y, AtomixBoard *board);
gboolean board_on_key_pressed (GtkEventControllerKey *controller, guint keyval,
                               guint keycode, GdkModifierType state, AtomixBoard *board);

G_END_DECLS

#endif /* _ATOMIX_BOARD_PRIVATE_H_ */
