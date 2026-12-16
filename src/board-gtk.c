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

#include "config.h"

#include <glib/gi18n.h>

#include "board-private.h"
#include "scaled-paintable.h"
#include "tile-picture.h"

G_DEFINE_FINAL_TYPE (AtomixBoard, atomix_board, G_TYPE_OBJECT)

guint board_signals[N_SIGNALS];

/* the first row and column of the floor that the level takes */
static void get_level_offset (AtomixBoard *board, gint *row_offset, gint *col_offset)
{
  *row_offset = BOARD_FLOOR_ROWS / 2 - (gint) playfield_get_n_rows (board->env) / 2;
  *col_offset = BOARD_FLOOR_COLS / 2 - (gint) playfield_get_n_cols (board->env) / 2;
}

/* the position on the canvas of a tile of the level */
void board_tile_to_canvas (AtomixBoard *board, guint row, guint col, gint *x, gint *y)
{
  gint row_offset, col_offset, tile_width, tile_height;

  get_level_offset (board, &row_offset, &col_offset);
  theme_get_tile_size (board->theme, &tile_width, &tile_height);

  *x = ((gint) col + col_offset) * tile_width;
  *y = ((gint) row + row_offset) * tile_height;
}

/* the tile of the level at a position on the canvas; outside the level,
 * the row or the column is too large, as they are unsigned */
void board_canvas_to_tile (AtomixBoard *board, gint x, gint y, guint *row, guint *col)
{
  gint row_offset, col_offset, tile_width, tile_height;

  get_level_offset (board, &row_offset, &col_offset);
  theme_get_tile_size (board->theme, &tile_width, &tile_height);

  *row = (guint) (y / tile_height - row_offset);
  *col = (guint) (x / tile_width - col_offset);
}

/* The position of a tile on the canvas. It is kept with the widget, as
 * GtkFixed knows it only once the widget has been laid out. */
void board_get_item_position (AtomixBoard *board, GtkWidget *item, gint *x, gint *y)
{
  *x = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (item), "x"));
  *y = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (item), "y"));
}

/* puts a tile on the canvas, or moves it there if it is on it already */
void board_place_item (AtomixBoard *board, GtkWidget *item, gint x, gint y)
{
  if (gtk_widget_get_parent (item) == GTK_WIDGET (board->canvas))
    gtk_fixed_move (board->canvas, item, x, y);
  else
    gtk_fixed_put (board->canvas, item, x, y);

  g_object_set_data (G_OBJECT (item), "x", GINT_TO_POINTER (x));
  g_object_set_data (G_OBJECT (item), "y", GINT_TO_POINTER (y));
}

void board_hide_widget (gpointer widget, gpointer data)
{
  gtk_widget_set_visible (GTK_WIDGET (widget), FALSE);
}

static void set_widget_shown (gpointer widget, gpointer data)
{
  gtk_widget_set_visible (GTK_WIDGET (widget), TRUE);
}

GtkWidget *board_get_item_at (AtomixBoard *board, guint row, guint col)
{
  GSList *list_item;

  for (list_item = board->moveables; list_item != NULL; list_item = list_item->next)
    {
      gint x, y;
      guint item_row, item_col;

      board_get_item_position (board, list_item->data, &x, &y);
      board_canvas_to_tile (board, x, y, &item_row, &item_col);

      if (item_col == col && item_row == row)
        return GTK_WIDGET (list_item->data);
    }

  return NULL;
}

void board_get_item_row_col (AtomixBoard *board, GtkWidget *item, guint *row, guint *col)
{
  gint x, y;

  g_return_if_fail (GTK_IS_WIDGET (item));

  board_get_item_position (board, item, &x, &y);
  board_canvas_to_tile (board, x, y, row, col);
}

void board_move_item (AtomixBoard *board, GtkWidget *item, ItemDirection direc)
{
  gint x1, y1;
  guint src_row, src_col, dest_row, dest_col, tmp_row, tmp_col;
  Tile *tile;

  board_get_item_position (board, item, &x1, &y1);
  board_canvas_to_tile (board, x1, y1, &src_row, &src_col);

  /* find destination row/col */
  tmp_row = dest_row = src_row;
  tmp_col = dest_col = src_col;

  while (TRUE) {
    switch (direc) {
      case UP:
        tmp_row = tmp_row - 1;
        break;

      case DOWN:
        tmp_row = tmp_row + 1;
        break;

      case LEFT:
        tmp_col = tmp_col - 1;
        break;

      case RIGHT:
        tmp_col = tmp_col + 1;
        break;
      default:
        break;
    }

    if (tmp_row >= playfield_get_n_rows (board->sce) ||
        tmp_col >= playfield_get_n_cols (board->sce))
      break;

    tile = playfield_get_tile (board->sce, tmp_row, tmp_col);
    if (tile && (tile_get_tile_type (tile) == TILE_TYPE_ATOM ||
        tile_get_tile_type (tile) == TILE_TYPE_WALL)) {
      g_object_unref (tile);
      break;
    }

    dest_row = tmp_row;
    dest_col = tmp_col;
    if (tile)
      g_object_unref (tile);
  }

  /* move the item, if the new position is different */
  if (src_row != dest_row || src_col != dest_col) {
    undo_history_push (board->history, item, src_row, src_col, dest_row, dest_col);
    g_signal_emit (board, board_signals[MOVES_CHANGED], 0);

    playfield_swap_tiles (board->sce, src_row, src_col, dest_row, dest_col);

    board_selector_hide (board);

    board_start_item_anim (board, item, x1, y1, dest_row, dest_col);
  }
}

static void create_logo (AtomixBoard *board)
{
  GtkWidget *logo_image;
  GtkWidget *tips_label;
  GdkPaintable *logo_paintable;

  board->logo = gtk_box_new (GTK_ORIENTATION_VERTICAL, 24);
  gtk_widget_add_css_class (board->logo, "logo-overlay");
  gtk_widget_set_can_target (board->logo, FALSE);

  /* rendered at a higher resolution, as the board may be shown scaled up */
  logo_paintable = atomix_scaled_paintable_new_for_svg_resource (RESOURCE_PATH "/atomix-logo.svg",
                                                                 THEME_RENDER_SCALE);
  logo_image = gtk_picture_new_for_paintable (logo_paintable);
  g_clear_object (&logo_paintable);
  gtk_picture_set_can_shrink (GTK_PICTURE (logo_image), FALSE);
  gtk_widget_set_valign (logo_image, GTK_ALIGN_END);
  gtk_widget_set_vexpand (logo_image, TRUE);
  gtk_box_append (GTK_BOX (board->logo), logo_image);

  tips_label = gtk_label_new (_("Guide the atoms through the maze to form molecules. "
                                "Click, or use the arrow keys and Enter, to select an atom and move it. "
                                "Be careful, though: an atom keeps moving until it hits a wall."));
  gtk_widget_set_valign (tips_label, GTK_ALIGN_START);
  gtk_widget_set_vexpand (tips_label, TRUE);
  gtk_label_set_justify (GTK_LABEL (tips_label), GTK_JUSTIFY_CENTER);
  gtk_label_set_wrap (GTK_LABEL (tips_label), TRUE);
  gtk_box_append (GTK_BOX (board->logo), tips_label);

  /* the board's parent is an overlay: showing the logo on top of the board
   * must not change the size of the board */
  gtk_overlay_add_overlay (GTK_OVERLAY (gtk_widget_get_parent (GTK_WIDGET (board->canvas))),
                           board->logo);
}

static void create_background_floor (AtomixBoard *board)
{
  int row, col;
  Tile *tile;
  int tile_width, tile_height;
  GdkTexture *texture;
  GtkWidget *item;

  theme_get_tile_size (board->theme, &tile_width, &tile_height);

  tile = tile_new (TILE_TYPE_FLOOR);
  tile_set_base_id (tile, g_quark_from_static_string ("floor"));
  /* all the floor tiles share one texture */
  texture = theme_get_tile_texture (board->theme, tile);

  for (row = 0; row < BOARD_FLOOR_ROWS; row++)
    for (col = 0; col < BOARD_FLOOR_COLS; col++) {
      item = tile_picture_new (texture, tile_width);
      gtk_widget_set_can_target (item, FALSE);
      g_object_set_data_full (G_OBJECT (item), "tile", g_object_ref (tile), g_object_unref);
      gtk_fixed_put (board->canvas, item, col * tile_width, row * tile_height);
    }

  g_object_unref (texture);
  g_object_unref (tile);
}

/* Draws the board with another theme, for example when the style changes
 * to dark. The tiles keep their widgets, so the positions of the atoms,
 * the selection and the moves to undo all stay as they are. */
void atomix_board_set_theme (AtomixBoard *board, Theme *theme)
{
  GHashTable *textures;
  GtkWidget *child;

  g_return_if_fail (ATOMIX_IS_BOARD (board));
  g_return_if_fail (IS_THEME (theme));

  g_set_object (&board->theme, theme);

  /* widgets that show the same tile, like the floor, share a texture */
  textures = g_hash_table_new_full (NULL, NULL, NULL, g_object_unref);

  for (child = gtk_widget_get_first_child (GTK_WIDGET (board->canvas));
       child != NULL;
       child = gtk_widget_get_next_sibling (child))
    {
      Tile *tile = g_object_get_data (G_OBJECT (child), "tile");
      GdkTexture *texture;

      if (tile == NULL || !GTK_IS_IMAGE (child))
        continue;

      texture = g_hash_table_lookup (textures, tile);
      if (texture == NULL)
        {
          texture = theme_get_tile_texture (board->theme, tile);
          g_hash_table_insert (textures, tile, texture);
        }

      gtk_image_set_from_paintable (GTK_IMAGE (child), GDK_PAINTABLE (texture));
    }

  g_hash_table_destroy (textures);
}

static GtkWidget *create_tile (AtomixBoard *board, double x, double y, Tile *tile)
{
  GtkWidget *item;

  item = tile_picture_new_for_theme_texture (theme_get_tile_texture (board->theme, tile));

  if (tile_get_tile_type (tile) == TILE_TYPE_ATOM) {
    GtkGesture *click = gtk_gesture_click_new ();

    g_signal_connect_object (click, "pressed", G_CALLBACK (board_on_atom_pressed), board, 0);
    gtk_widget_add_controller (item, GTK_EVENT_CONTROLLER (click));
    gtk_widget_set_cursor_from_name (item, "pointer");
    board->moveables = g_slist_prepend (board->moveables, item);
  } else {
    gtk_widget_set_can_target (item, FALSE);
  }

  board_place_item (board, item, x, y);

  g_object_set_data_full (G_OBJECT (item), "tile", g_object_ref (tile), g_object_unref);

  board->items = g_slist_prepend (board->items, item);
  return item;
}

static void render_tile (AtomixBoard *board, Tile *tile, gint row, gint col)
{
  gint x, y;

  switch (tile_get_tile_type (tile)) {
    case TILE_TYPE_ATOM:
    case TILE_TYPE_WALL:
    case TILE_TYPE_SHADOW:
      board_tile_to_canvas (board, row, col, &x, &y);
      create_tile (board, x, y, tile);
      break;

    case TILE_TYPE_UNKNOWN:
    case TILE_TYPE_FLOOR:
    case TILE_TYPE_NONE:
    case TILE_TYPE_LAST:
    default:
      break;
  }
}

static void render (AtomixBoard *board)
{
  guint row, col;
  Tile *tile;

  /* render one row more than the actual environment because
     of the shadow, which is one row/col larger */

  for (row = 0; row <= playfield_get_n_rows (board->env); row++) {
    for (col = 0; col <= playfield_get_n_cols (board->env); col++) {
      if (row < playfield_get_n_rows (board->env) &&
          col < playfield_get_n_cols (board->env)) {
        tile = playfield_get_tile (board->sce, row, col);
        if (tile != NULL) {
          render_tile (board, tile, row, col);
          g_object_unref (tile);
        }

        tile = playfield_get_tile (board->env, row, col);

        if (tile != NULL) {
          render_tile (board, tile, row, col);
          if (tile_get_tile_type (tile) == TILE_TYPE_WALL)
            playfield_set_tile (board->sce, row, col, tile);

          g_object_unref (tile);
        }
      }

      tile = playfield_get_tile (board->shadow, row, col);
      if (tile != NULL) {
        render_tile (board, tile, row, col);
        g_object_unref (tile);
      }
    }
  }
}


void atomix_board_init_level (AtomixBoard *board, PlayField *base_env,
                              PlayField *sce, Goal *goal)
{
  g_return_if_fail (ATOMIX_IS_BOARD (board));

  /* init item anim structure */
  board_stop_item_anim (board);

  atomix_board_clear (board);

  /* reset undo of moves */
  undo_history_clear (board->history);
  g_signal_emit (board, board_signals[MOVES_CHANGED], 0);

  /* init board */
  board->env = playfield_generate_environment (base_env, board->theme);
  board->sce = playfield_copy (sce);
  board->shadow = playfield_generate_shadow (base_env);

  /* init goal */
  board->goal = g_object_ref (goal);

  /* init selector */
  board_selector_move_to (board,
                    playfield_get_n_rows (board->env) / 2,
                    playfield_get_n_cols (board->env) / 2);
  board_selector_unselect (board);
  board_selector_show (board);
  board_selector_arrows_hide (board);

  /* render level */
  render (board);
  atomix_board_show (board);
}

static void remove_from_canvas (gpointer widget, gpointer data)
{
  AtomixBoard *board = data;

  gtk_fixed_remove (board->canvas, GTK_WIDGET (widget));
}

void atomix_board_clear (AtomixBoard *board)
{
  g_return_if_fail (ATOMIX_IS_BOARD (board));

  /* a level left before its celebration ends is not finished */
  board_stop_celebration (board);

  g_slist_foreach (board->items, remove_from_canvas, board);
  g_clear_pointer (&board->items, g_slist_free);
  g_clear_pointer (&board->moveables, g_slist_free);

  g_clear_object (&board->env);
  g_clear_object (&board->sce);
  g_clear_object (&board->goal);
  g_clear_object (&board->shadow);

  board_selector_hide (board);
}

void atomix_board_print (AtomixBoard *board)
{
  g_return_if_fail (ATOMIX_IS_BOARD (board));

  g_print ("Board:\n");
  playfield_print (board->env);
}

void atomix_board_hide (AtomixBoard *board)
{
  g_return_if_fail (ATOMIX_IS_BOARD (board));

  g_slist_foreach (board->moveables, board_hide_widget, NULL);
  g_slist_foreach (board->selector.arrows, board_hide_widget, NULL);
}

void atomix_board_show (AtomixBoard *board)
{
  g_return_if_fail (ATOMIX_IS_BOARD (board));

  g_slist_foreach (board->moveables, set_widget_shown, NULL);
  if (board->selector.selected)
    board_selector_arrows_show (board);
}

gboolean atomix_board_can_undo (AtomixBoard *board)
{
  g_return_val_if_fail (ATOMIX_IS_BOARD (board), FALSE);

  return undo_history_can_undo (board->history);
}

gboolean atomix_board_can_redo (AtomixBoard *board)
{
  g_return_val_if_fail (ATOMIX_IS_BOARD (board), FALSE);

  return undo_history_can_redo (board->history);
}

/* Slides an atom from one position back to another, for undo and redo. */
static void replay_move (AtomixBoard *board, GtkWidget *item,
                         guint from_row, guint from_col,
                         guint to_row, guint to_col)
{
  gint x, y;

  playfield_swap_tiles (board->sce, from_row, from_col, to_row, to_col);

  if (board->selector.selected) {
    board_selector_hide (board);
    board_selector_move_to (board, to_row, to_col);
  }

  board_tile_to_canvas (board, from_row, from_col, &x, &y);

  board->selector.sel_item = item;
  board_start_item_anim (board, item, x, y, to_row, to_col);
}

gboolean atomix_board_undo_move (AtomixBoard *board)
{
  UndoMove *move;

  g_return_val_if_fail (ATOMIX_IS_BOARD (board), FALSE);

  if (atomix_board_is_busy (board))
    return FALSE;

  move = undo_history_undo (board->history);
  if (move == NULL)
    return FALSE;

  replay_move (board, move->item, move->dest_row, move->dest_col,
               move->src_row, move->src_col);
  g_free (move);

  g_signal_emit (board, board_signals[MOVES_CHANGED], 0);
  return TRUE;
}

/* makes the last undone move again */
gboolean atomix_board_redo_move (AtomixBoard *board)
{
  UndoMove *move;

  g_return_val_if_fail (ATOMIX_IS_BOARD (board), FALSE);

  if (atomix_board_is_busy (board))
    return FALSE;

  move = undo_history_redo (board->history);
  if (move == NULL)
    return FALSE;

  replay_move (board, move->item, move->src_row, move->src_col,
               move->dest_row, move->dest_col);
  g_free (move);

  g_signal_emit (board, board_signals[MOVES_CHANGED], 0);
  return TRUE;
}

/* Returns the moves made on the level, the first one first, as an array
 * of (source row, source column, destination row, destination column). */
GVariant *atomix_board_save_moves (AtomixBoard *board)
{
  GVariantBuilder builder;
  GList *moves, *l;

  g_return_val_if_fail (ATOMIX_IS_BOARD (board), NULL);

  g_variant_builder_init (&builder, G_VARIANT_TYPE ("a(uuuu)"));
  moves = undo_history_get_moves (board->history);
  for (l = moves; l != NULL; l = l->next)
    {
      UndoMove *move = l->data;

      g_variant_builder_add (&builder, "(uuuu)",
                             move->src_row, move->src_col, move->dest_row, move->dest_col);
    }
  g_list_free (moves);

  return g_variant_builder_end (&builder);
}

/* Makes the moves saved with atomix_board_save_moves() again, at once,
 * on the level just started; they can be undone as usual. Stops at the
 * first move that is not possible, and returns FALSE then. */
gboolean atomix_board_restore_moves (AtomixBoard *board, GVariant *moves)
{
  GVariantIter iter;
  guint src_row, src_col, dest_row, dest_col;
  gboolean all_made = TRUE;

  g_return_val_if_fail (ATOMIX_IS_BOARD (board), FALSE);
  g_return_val_if_fail (g_variant_is_of_type (moves, G_VARIANT_TYPE ("a(uuuu)")), FALSE);

  if (board->sce == NULL)
    return FALSE;

  board_stop_item_anim (board);

  g_variant_iter_init (&iter, moves);
  while (g_variant_iter_next (&iter, "(uuuu)", &src_row, &src_col, &dest_row, &dest_col))
    {
      Tile *src = NULL, *dest = NULL;
      GtkWidget *item = NULL;
      gboolean possible;
      gint x, y;

      if (src_row < playfield_get_n_rows (board->sce) && src_col < playfield_get_n_cols (board->sce) &&
          dest_row < playfield_get_n_rows (board->sce) && dest_col < playfield_get_n_cols (board->sce))
        {
          src = playfield_get_tile (board->sce, src_row, src_col);
          dest = playfield_get_tile (board->sce, dest_row, dest_col);
          item = board_get_item_at (board, src_row, src_col);
        }

      /* as in board_move_item(), atoms and walls block the way */
      possible = src != NULL && tile_get_tile_type (src) == TILE_TYPE_ATOM &&
                 (dest == NULL || (tile_get_tile_type (dest) != TILE_TYPE_ATOM &&
                                   tile_get_tile_type (dest) != TILE_TYPE_WALL)) &&
                 item != NULL;
      g_clear_object (&src);
      g_clear_object (&dest);

      if (!possible)
        {
          all_made = FALSE;
          break;
        }

      playfield_swap_tiles (board->sce, src_row, src_col, dest_row, dest_col);
      board_tile_to_canvas (board, dest_row, dest_col, &x, &y);
      board_place_item (board, item, x, y);
      undo_history_push (board->history, item, src_row, src_col, dest_row, dest_col);
    }

  g_signal_emit (board, board_signals[MOVES_CHANGED], 0);

  return all_made;
}

void atomix_board_show_logo (AtomixBoard *board, gboolean visible)
{
  g_return_if_fail (ATOMIX_IS_BOARD (board));

  gtk_widget_set_visible (board->logo, visible);
}

/* whether the player may choose and move atoms, which is not the case
 * while no level is played or the game is paused */
void atomix_board_set_playable (AtomixBoard *board, gboolean playable)
{
  g_return_if_fail (ATOMIX_IS_BOARD (board));

  board->playable = playable;
}

static void atomix_board_dispose (GObject *object)
{
  AtomixBoard *board = ATOMIX_BOARD (object);

  board_stop_item_anim (board);
  board_stop_celebration (board);

  if (board->key_controller != NULL)
    {
      gtk_widget_remove_controller (GTK_WIDGET (board->canvas), board->key_controller);
      board->key_controller = NULL;
    }

  g_clear_pointer (&board->items, g_slist_free);
  g_clear_pointer (&board->moveables, g_slist_free);
  g_clear_pointer (&board->selector.arrows, g_slist_free);
  g_clear_pointer (&board->history, undo_history_free);

  g_clear_object (&board->env);
  g_clear_object (&board->sce);
  g_clear_object (&board->shadow);
  g_clear_object (&board->goal);
  g_clear_object (&board->theme);
  g_clear_object (&board->canvas);

  G_OBJECT_CLASS (atomix_board_parent_class)->dispose (object);
}

static void atomix_board_class_init (AtomixBoardClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->dispose = atomix_board_dispose;

  /**
   * AtomixBoard::moves-changed:
   *
   * Emitted when a move is made, undone or made again, and when a new
   * level starts: whether moves can be undone or made again may change.
   */
  board_signals[MOVES_CHANGED] =
    g_signal_new ("moves-changed", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 0);

  /**
   * AtomixBoard::molecule-built:
   *
   * Emitted when the molecule is built; its atoms are celebrated then,
   * and the level is finished after that.
   */
  board_signals[MOLECULE_BUILT] =
    g_signal_new ("molecule-built", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 0);

  /**
   * AtomixBoard::level-finished:
   *
   * Emitted when the molecule has been built and celebrated.
   */
  board_signals[LEVEL_FINISHED] =
    g_signal_new ("level-finished", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void atomix_board_init (AtomixBoard *board)
{
  board->history = undo_history_new ();
}

/* Creates the board, which shows the levels on the canvas, a GtkFixed
 * inside a GtkOverlay. */
AtomixBoard *atomix_board_new (Theme *theme, GtkFixed *canvas)
{
  AtomixBoard *board;

  g_return_val_if_fail (IS_THEME (theme), NULL);
  g_return_val_if_fail (GTK_IS_FIXED (canvas), NULL);

  board = g_object_new (ATOMIX_TYPE_BOARD, NULL);
  board->theme = g_object_ref (theme);
  board->canvas = g_object_ref (canvas);

  create_background_floor (board);
  create_logo (board);

  board->key_controller = gtk_event_controller_key_new ();
  g_signal_connect_object (board->key_controller, "key-pressed",
                           G_CALLBACK (board_on_key_pressed), board, 0);
  gtk_widget_add_controller (GTK_WIDGET (board->canvas), board->key_controller);

  board_selector_create (board);

  return board;
}
