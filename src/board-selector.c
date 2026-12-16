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

/* Choosing an atom and pushing it: the selector, its arrows, and the
 * mouse and keyboard controls of the board. */

#include "config.h"

#include "board-private.h"
#include "canvas_helper.h"

static void on_arrow_pressed (GtkGestureClick *gesture,
                              gint             n_press,
                              gdouble          x,
                              gdouble          y,
                              AtomixBoard     *board)
{
  GtkWidget *arrow = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (gesture));

  gtk_widget_grab_focus (GTK_WIDGET (board->canvas));
  /* is currently an object moved? */
  if (atomix_board_is_busy (board) || !board->playable)
    return;

  if (board->selector.selected) {
    board->selector.mouse_steering = TRUE;
    board_move_item (board, board->selector.sel_item,
               GPOINTER_TO_INT (g_object_get_data (G_OBJECT (arrow), "direction")));
    gtk_gesture_set_state (GTK_GESTURE (gesture), GTK_EVENT_SEQUENCE_CLAIMED);
  }
}

static GtkWidget *create_arrow (AtomixBoard *board, GdkPixbuf *pixbuf, ItemDirection direction)
{
  GtkGesture *click;
  GtkWidget *arrow = create_picture_from_pixbuf (pixbuf);

  g_object_set_data (G_OBJECT (arrow), "direction", GINT_TO_POINTER (direction));

  click = gtk_gesture_click_new ();
  g_signal_connect_object (click, "pressed", G_CALLBACK (on_arrow_pressed), board, 0);
  gtk_widget_add_controller (arrow, GTK_EVENT_CONTROLLER (click));
  gtk_widget_set_cursor_from_name (arrow, "pointer");
  gtk_widget_set_visible (arrow, FALSE);

  board->selector.arrows = g_slist_prepend (board->selector.arrows, arrow);
  gtk_fixed_put (board->canvas, arrow, 0, 0);
  g_object_unref (pixbuf);
  return arrow;
}

void board_selector_create (AtomixBoard *board)
{
  SelectorData *data = &board->selector;
  GdkPixbuf *pixbuf;
  GdkPixbuf *sel_arrows[4];

  pixbuf = theme_get_selector_image (board->theme);
  g_return_if_fail (pixbuf != NULL);
  theme_get_selector_arrow_images (board->theme, &sel_arrows[0]);

  data->row = 0;
  data->col = 0;
  data->sel_item = NULL;
  data->selected = FALSE;
  data->mouse_steering = FALSE;

  data->selector = create_picture_from_pixbuf (pixbuf);
  gtk_widget_set_can_target (data->selector, FALSE);
  gtk_widget_set_visible (data->selector, FALSE);
  gtk_fixed_put (board->canvas, data->selector, 0, 0);
  g_object_unref (pixbuf);

  data->arrow_top = create_arrow (board, sel_arrows[0], UP);
  data->arrow_right = create_arrow (board, sel_arrows[1], RIGHT);
  data->arrow_bottom = create_arrow (board, sel_arrows[2], DOWN);
  data->arrow_left = create_arrow (board, sel_arrows[3], LEFT);
}

void board_on_atom_pressed (GtkGestureClick *gesture,
                             gint             n_press,
                             gdouble          x,
                             gdouble          y,
                             AtomixBoard     *board)
{
  SelectorData *selector = &board->selector;
  GtkWidget *item = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (gesture));
  gboolean just_unselect;
  guint new_row, new_col;

  gtk_widget_grab_focus (GTK_WIDGET (board->canvas));
  /* is currently an object moved? */
  if (atomix_board_is_busy (board) || !board->playable)
    return;

  selector->mouse_steering = TRUE;
  just_unselect = (item == selector->sel_item);

  if (selector->selected)
    /* unselect item, show selector image */
    board_selector_unselect (board);

  if (!just_unselect) {
    board_get_item_row_col (board, item, &new_row, &new_col);
    board_selector_move_to (board, new_row, new_col);
    board_selector_select (board, item);
  }
}

static void show_sensitive (gpointer widget, gpointer data)
{
  gtk_widget_set_visible (GTK_WIDGET (widget), gtk_widget_is_sensitive (GTK_WIDGET (widget)));
}

/* Finds the atom after the given position, or before it when step is -1,
 * going through the board row by row and starting over at its end. */
static gboolean find_next_atom (AtomixBoard *board, guint row, guint col, gint step,
                                guint *atom_row, guint *atom_col)
{
  gint n_rows, n_cols, n_tiles, start, i;

  if (board->sce == NULL)
    return FALSE;

  n_rows = playfield_get_n_rows (board->sce);
  n_cols = playfield_get_n_cols (board->sce);
  n_tiles = n_rows * n_cols;
  if (n_tiles == 0)
    return FALSE;

  start = (gint) row * n_cols + (gint) col;
  if (start < 0 || start >= n_tiles)
    start = step > 0 ? -1 : n_tiles;

  for (i = 1; i <= n_tiles; i++)
    {
      gint index = ((start + step * i) % n_tiles + n_tiles) % n_tiles;
      Tile *tile = playfield_get_tile (board->sce, index / n_cols, index % n_cols);
      gboolean is_atom = tile != NULL && tile_get_tile_type (tile) == TILE_TYPE_ATOM;

      g_clear_object (&tile);
      if (is_atom)
        {
          *atom_row = index / n_cols;
          *atom_col = index % n_cols;
          return TRUE;
        }
    }

  return FALSE;
}

/* Puts the cursor on the next or previous atom; a chosen atom stays
 * chosen, so that the atom to move can be changed with one key. */
static void select_next_atom (AtomixBoard *board, gint step)
{
  SelectorData *selector = &board->selector;
  gboolean was_selected = selector->selected;
  guint row, col;
  GtkWidget *item;

  if (!find_next_atom (board, selector->row, selector->col, step, &row, &col))
    return;

  selector->mouse_steering = FALSE;
  if (was_selected)
    board_selector_unselect (board);

  board_selector_move_to (board, row, col);

  item = board_get_item_at (board, row, col);
  if (was_selected && item != NULL)
    board_selector_select (board, item);
  else
    board_selector_show (board);
}

/* moves the cursor one tile, or the chosen atom as far as it goes */
static void move_cursor_or_atom (AtomixBoard *board, ItemDirection direction)
{
  SelectorData *selector = &board->selector;
  guint row = selector->row;
  guint col = selector->col;

  selector->mouse_steering = FALSE;

  if (selector->selected)
    {
      /* the selector is moved with the atom */
      board_move_item (board, selector->sel_item, direction);
      return;
    }

  switch (direction)
    {
    case UP:
      row--;
      break;
    case DOWN:
      row++;
      break;
    case LEFT:
      col--;
      break;
    case RIGHT:
      col++;
      break;
    default:
      break;
    }

  /* the position is unsigned: leaving the board on the top or the left
   * side makes it too large as well */
  if (row < playfield_get_n_rows (board->env) && col < playfield_get_n_cols (board->env))
    {
      board_selector_show (board);
      board_selector_move_to (board, row, col);
    }
}

gboolean atomix_board_handle_key (AtomixBoard *board, guint keyval)
{
  SelectorData *selector;
  GtkWidget *item;
  Tile *tile;

  g_return_val_if_fail (ATOMIX_IS_BOARD (board), FALSE);

  selector = &board->selector;

  switch (keyval) {
    case GDK_KEY_space:
    case GDK_KEY_Return:
    case GDK_KEY_KP_Enter:
    case GDK_KEY_Escape:
    case GDK_KEY_Left:
    case GDK_KEY_Right:
    case GDK_KEY_Up:
    case GDK_KEY_Down:
    case GDK_KEY_Tab:
    case GDK_KEY_KP_Tab:
    case GDK_KEY_ISO_Left_Tab:
      break;
    default:
      /* not a game key: let the window handle it */
      return FALSE;
  }

  /* The keys below are always consumed: otherwise the window would use the
   * arrow keys to move the keyboard focus away from the board, and the next
   * key presses would not reach it any more. */

  /* is currently an object moved? */
  if (atomix_board_is_busy (board) || board->env == NULL)
    return TRUE;

  switch (keyval) {
    case GDK_KEY_space:
    case GDK_KEY_Return:
    case GDK_KEY_KP_Enter:
      selector->mouse_steering = FALSE;
      if (selector->selected)
        /* unselect item, show selector image */
        board_selector_unselect (board);
      else {
        item = board_get_item_at (board, selector->row, selector->col);
        if (item == NULL)
          break;

        tile = g_object_get_data (G_OBJECT (item), "tile");
        if (tile != NULL && tile_get_tile_type (tile) == TILE_TYPE_ATOM)
          board_selector_select (board, item);
      }
      break;
    case GDK_KEY_Escape:
      if (selector->selected)
        /* unselect item, show selector image */
        board_selector_unselect (board);
      break;
    case GDK_KEY_Tab:
    case GDK_KEY_KP_Tab:
      select_next_atom (board, 1);
      break;
    case GDK_KEY_ISO_Left_Tab:
      /* Shift+Tab */
      select_next_atom (board, -1);
      break;
    case GDK_KEY_Left:
      move_cursor_or_atom (board, LEFT);
      break;
    case GDK_KEY_Right:
      move_cursor_or_atom (board, RIGHT);
      break;
    case GDK_KEY_Up:
      move_cursor_or_atom (board, UP);
      break;
    case GDK_KEY_Down:
      move_cursor_or_atom (board, DOWN);
      break;
    default:
      break;
    }

  return TRUE;
}

gboolean board_on_key_pressed (GtkEventControllerKey *controller, guint keyval, guint keycode,
                                GdkModifierType state, AtomixBoard *board)
{
  if (!board->playable)
    return FALSE;

  return atomix_board_handle_key (board, keyval);
}

void board_selector_move_to (AtomixBoard *board, guint row, guint col)
{
  SelectorData *data = &board->selector;
  int tile_width, tile_height;
  int x, y;

  theme_get_tile_size (board->theme, &tile_width, &tile_height);

  convert_to_canvas (board->theme, board->env, row, col, &x, &y);

  /* put on top of the atoms */
  g_object_ref (data->selector);
  gtk_fixed_remove (board->canvas, data->selector);
  gtk_fixed_put (board->canvas, data->selector, x, y);
  g_object_unref (data->selector);

  gtk_fixed_move (board->canvas, data->arrow_left, x - tile_width, y);
  gtk_fixed_move (board->canvas, data->arrow_right, x + tile_width, y);
  gtk_fixed_move (board->canvas, data->arrow_top, x, y - tile_width);
  gtk_fixed_move (board->canvas, data->arrow_bottom, x, y + tile_width);

  data->row = row;
  data->col = col;
}

/* an arrow can be used when the tile it points at is free */
static void check_for_arrow (AtomixBoard *board, guint r, guint c, GtkWidget *arrow)
{
  Tile *tile = playfield_get_tile (board->sce, r, c);

  gtk_widget_set_sensitive (arrow, tile == NULL);

  if (tile != NULL)
    g_object_unref (tile);
}

void board_selector_arrows_show (AtomixBoard *board)
{
  SelectorData *data = &board->selector;

  if (board->sce == NULL)
    {
      board_selector_arrows_hide (board);
      return;
    }

  check_for_arrow (board, data->row - 1, data->col, data->arrow_top);

  if (data->col + 1 < playfield_get_n_cols (board->sce))
    check_for_arrow (board, data->row, data->col + 1, data->arrow_right);

  if (data->row + 1 < playfield_get_n_rows (board->sce))
    check_for_arrow (board, data->row + 1, data->col, data->arrow_bottom);

  check_for_arrow (board, data->row, data->col - 1, data->arrow_left);

  /* the arrows show at once, whether the atom was chosen with the mouse
   * or with the keyboard */
  g_slist_foreach (data->arrows, show_sensitive, NULL);
}

void board_selector_select (AtomixBoard *board, GtkWidget *item)
{
  SelectorData *data = &board->selector;

  data->selected = TRUE;
  data->sel_item = item;

  gtk_widget_set_visible (data->selector, FALSE);
  board_selector_arrows_show (board);
}

void board_selector_unselect (AtomixBoard *board)
{
  SelectorData *data = &board->selector;

  data->selected = FALSE;
  data->sel_item = NULL;

  if (!data->mouse_steering)
    board_selector_show (board);

  board_selector_arrows_hide (board);
}

void board_selector_arrows_hide (AtomixBoard *board)
{
  g_slist_foreach (board->selector.arrows, board_hide_widget, NULL);
}

void board_selector_hide (AtomixBoard *board)
{
  gtk_widget_set_visible (board->selector.selector, FALSE);
  board_selector_arrows_hide (board);
}

void board_selector_show (AtomixBoard *board)
{
  gtk_widget_set_visible (board->selector.selector, TRUE);
}
