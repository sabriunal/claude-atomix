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
#include <math.h>

#include "board-gtk.h"
#include "canvas_helper.h"
#include "scaled-paintable.h"
#include "undo.h"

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

G_DEFINE_FINAL_TYPE (AtomixBoard, atomix_board, G_TYPE_OBJECT)

enum
{
  MOVES_CHANGED,
  MOLECULE_BUILT,
  LEVEL_FINISHED,
  N_SIGNALS
};

static guint signals[N_SIGNALS];

static void start_item_anim (AtomixBoard *board, GtkWidget *item,
                             gint start_x, gint start_y,
                             guint dest_row, guint dest_col);
static void stop_item_anim (AtomixBoard *board);
static gboolean animations_enabled (AtomixBoard *board);
static void start_celebration (AtomixBoard *board);
static void stop_celebration (AtomixBoard *board);

static void selector_move_to (AtomixBoard *board, guint row, guint col);
static void selector_unselect (AtomixBoard *board);
static void selector_select (AtomixBoard *board, GtkWidget *item);
static void selector_hide (AtomixBoard *board);
static void selector_show (AtomixBoard *board);
static void selector_arrows_hide (AtomixBoard *board);
static void selector_arrows_show (AtomixBoard *board);


/* The position of a tile on the canvas. It is kept with the widget, as
 * GtkFixed knows it only once the widget has been laid out. */
static void get_item_position (AtomixBoard *board, GtkWidget *item, gint *x, gint *y)
{
  *x = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (item), "x"));
  *y = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (item), "y"));
}

/* puts a tile on the canvas, or moves it there if it is on it already */
static void place_item (AtomixBoard *board, GtkWidget *item, gint x, gint y)
{
  if (gtk_widget_get_parent (item) == GTK_WIDGET (board->canvas))
    gtk_fixed_move (board->canvas, item, x, y);
  else
    gtk_fixed_put (board->canvas, item, x, y);

  g_object_set_data (G_OBJECT (item), "x", GINT_TO_POINTER (x));
  g_object_set_data (G_OBJECT (item), "y", GINT_TO_POINTER (y));
}

static void set_widget_hidden (gpointer widget, gpointer data)
{
  gtk_widget_set_visible (GTK_WIDGET (widget), FALSE);
}

static void set_widget_shown (gpointer widget, gpointer data)
{
  gtk_widget_set_visible (GTK_WIDGET (widget), TRUE);
}

static GtkWidget *get_item_by_row_col (AtomixBoard *board, guint row, guint col)
{
  GSList *list_item;

  for (list_item = board->moveables; list_item != NULL; list_item = list_item->next)
    {
      gint x, y;
      guint item_row, item_col;

      get_item_position (board, list_item->data, &x, &y);
      convert_to_playfield (board->theme, board->env, x, y, &item_row, &item_col);

      if (item_col == col && item_row == row)
        return GTK_WIDGET (list_item->data);
    }

  return NULL;
}

static void get_row_col_by_item (AtomixBoard *board, GtkWidget *item, guint *row, guint *col)
{
  gint x, y;

  g_return_if_fail (GTK_IS_WIDGET (item));

  get_item_position (board, item, &x, &y);
  convert_to_playfield (board->theme, board->env, x, y, row, col);
}

static void move_item (AtomixBoard *board, GtkWidget *item, ItemDirection direc)
{
  gint x1, y1;
  guint src_row, src_col, dest_row, dest_col, tmp_row, tmp_col;
  Tile *tile;

  get_item_position (board, item, &x1, &y1);
  convert_to_playfield (board->theme, board->env, x1, y1, &src_row, &src_col);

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
    g_signal_emit (board, signals[MOVES_CHANGED], 0);

    playfield_swap_tiles (board->sce, src_row, src_col, dest_row, dest_col);

    selector_hide (board);

    start_item_anim (board, item, x1, y1, dest_row, dest_col);
  }
}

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
    place_item (board, anim->item,
                round (anim->start_x + (anim->end_x - anim->start_x) * progress),
                round (anim->start_y + (anim->end_y - anim->start_y) * progress));
    return G_SOURCE_CONTINUE;
  }

  place_item (board, anim->item, anim->end_x, anim->end_y);
  anim->tick_id = 0;
  anim->item = NULL;
  selector_move_to (board, anim->dest_row, anim->dest_col);

  if (goal_reached (board->goal, board->sce, anim->dest_row, anim->dest_col))
    {
      g_signal_emit (board, signals[MOLECULE_BUILT], 0);
      start_celebration (board);
    }
  else if (board->selector.selected)
    selector_select (board, board->selector.sel_item);

  return G_SOURCE_REMOVE;
}

static void start_item_anim (AtomixBoard *board, GtkWidget *item,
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
  if (!animations_enabled (board))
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
static gboolean animations_enabled (AtomixBoard *board)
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

  get_item_position (board, (GtkWidget *) a, &ax, &ay);
  get_item_position (board, (GtkWidget *) b, &bx, &by);

  return ay != by ? ay - by : ax - bx;
}

/* grows and shrinks an atom around its centre; scale 1 leaves it as it is */
static void scale_item (AtomixBoard *board, GtkWidget *item, gdouble scale)
{
  GskTransform *transform = NULL;
  gint x, y, tw, th;

  get_item_position (board, item, &x, &y);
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
  g_signal_emit (board, signals[LEVEL_FINISHED], 0);

  return G_SOURCE_REMOVE;
}

/* the atoms of the molecule bounce, then the level is finished */
static void start_celebration (AtomixBoard *board)
{
  stop_celebration (board);
  selector_hide (board);

  if (!animations_enabled (board))
    {
      g_signal_emit (board, signals[LEVEL_FINISHED], 0);
      return;
    }

  board->celebrated = g_slist_sort_with_data (g_slist_copy (board->moveables),
                                              compare_positions, board);
  board->celebration_start = 0;
  board->celebration_id = gtk_widget_add_tick_callback (GTK_WIDGET (board->canvas),
                                                        celebrate, board, NULL);
}

static void stop_celebration (AtomixBoard *board)
{
  GSList *l;

  if (board->celebration_id != 0 && board->canvas != NULL)
    gtk_widget_remove_tick_callback (GTK_WIDGET (board->canvas), board->celebration_id);
  board->celebration_id = 0;

  for (l = board->celebrated; l != NULL; l = l->next)
    scale_item (board, l->data, 1.0);
  g_clear_pointer (&board->celebrated, g_slist_free);
}

static void stop_item_anim (AtomixBoard *board)
{
  if (board->anim.tick_id != 0 && board->canvas != NULL)
    gtk_widget_remove_tick_callback (GTK_WIDGET (board->canvas), board->anim.tick_id);

  board->anim.tick_id = 0;
  board->anim.item = NULL;
}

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
    move_item (board, board->selector.sel_item,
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

static void selector_create (AtomixBoard *board)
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
  GdkPixbuf *pixbuf;
  GdkTexture *texture;
  GtkWidget *item;

  theme_get_tile_size (board->theme, &tile_width, &tile_height);

  tile = tile_new (TILE_TYPE_FLOOR);
  tile_set_base_id (tile, g_quark_from_static_string ("floor"));
  pixbuf = theme_get_tile_image (board->theme, tile);

  /* all the floor tiles share one texture */
  texture = create_texture_from_pixbuf (pixbuf);

  for (row = 0; row < BGR_FLOOR_ROWS; row++)
    for (col = 0; col < BGR_FLOOR_COLS; col++) {
      item = create_picture_from_texture (texture, tile_width);
      gtk_widget_set_can_target (item, FALSE);
      g_object_set_data_full (G_OBJECT (item), "tile", g_object_ref (tile), g_object_unref);
      gtk_fixed_put (board->canvas, item, col * tile_width, row * tile_height);
    }

  g_object_unref (texture);
  g_object_unref (pixbuf);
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
          GdkPixbuf *pixbuf = theme_get_tile_image (board->theme, tile);

          if (pixbuf == NULL)
            continue;
          texture = create_texture_from_pixbuf (pixbuf);
          g_hash_table_insert (textures, tile, texture);
          g_object_unref (pixbuf);
        }

      gtk_image_set_from_paintable (GTK_IMAGE (child), GDK_PAINTABLE (texture));
    }

  g_hash_table_destroy (textures);
}

static void on_atom_pressed (GtkGestureClick *gesture,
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
    selector_unselect (board);

  if (!just_unselect) {
    get_row_col_by_item (board, item, &new_row, &new_col);
    selector_move_to (board, new_row, new_col);
    selector_select (board, item);
  }
}

static GtkWidget *create_tile (AtomixBoard *board, double x, double y, Tile *tile)
{
  GdkPixbuf *pixbuf;
  GtkWidget *item;

  pixbuf = theme_get_tile_image (board->theme, tile);
  item = create_picture_from_pixbuf (pixbuf);
  g_object_unref (pixbuf);

  if (tile_get_tile_type (tile) == TILE_TYPE_ATOM) {
    GtkGesture *click = gtk_gesture_click_new ();

    g_signal_connect_object (click, "pressed", G_CALLBACK (on_atom_pressed), board, 0);
    gtk_widget_add_controller (item, GTK_EVENT_CONTROLLER (click));
    gtk_widget_set_cursor_from_name (item, "pointer");
    board->moveables = g_slist_prepend (board->moveables, item);
  } else {
    gtk_widget_set_can_target (item, FALSE);
  }

  place_item (board, item, x, y);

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
      convert_to_canvas (board->theme, board->env, row, col, &x, &y);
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

static void show_sensitive (gpointer widget, gpointer data)
{
  gtk_widget_set_visible (GTK_WIDGET (widget), gtk_widget_is_sensitive (GTK_WIDGET (widget)));
}

void atomix_board_init_level (AtomixBoard *board, PlayField *base_env,
                              PlayField *sce, Goal *goal)
{
  g_return_if_fail (ATOMIX_IS_BOARD (board));

  /* init item anim structure */
  stop_item_anim (board);

  atomix_board_clear (board);

  /* reset undo of moves */
  undo_history_clear (board->history);
  g_signal_emit (board, signals[MOVES_CHANGED], 0);

  /* init board */
  board->env = playfield_generate_environment (base_env, board->theme);
  board->sce = playfield_copy (sce);
  board->shadow = playfield_generate_shadow (base_env);

  /* init goal */
  board->goal = g_object_ref (goal);

  /* init selector */
  selector_move_to (board,
                    playfield_get_n_rows (board->env) / 2,
                    playfield_get_n_cols (board->env) / 2);
  selector_unselect (board);
  selector_show (board);
  selector_arrows_hide (board);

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
  stop_celebration (board);

  g_slist_foreach (board->items, remove_from_canvas, board);
  g_clear_pointer (&board->items, g_slist_free);
  g_clear_pointer (&board->moveables, g_slist_free);

  g_clear_object (&board->env);
  g_clear_object (&board->sce);
  g_clear_object (&board->goal);
  g_clear_object (&board->shadow);

  selector_hide (board);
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

  g_slist_foreach (board->moveables, set_widget_hidden, NULL);
  g_slist_foreach (board->selector.arrows, set_widget_hidden, NULL);
}

void atomix_board_show (AtomixBoard *board)
{
  g_return_if_fail (ATOMIX_IS_BOARD (board));

  g_slist_foreach (board->moveables, set_widget_shown, NULL);
  if (board->selector.selected)
    selector_arrows_show (board);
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
    selector_hide (board);
    selector_move_to (board, to_row, to_col);
  }

  convert_to_canvas (board->theme, board->env, from_row, from_col, &x, &y);

  board->selector.sel_item = item;
  start_item_anim (board, item, x, y, to_row, to_col);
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

  g_signal_emit (board, signals[MOVES_CHANGED], 0);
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

  g_signal_emit (board, signals[MOVES_CHANGED], 0);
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

  stop_item_anim (board);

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
          item = get_item_by_row_col (board, src_row, src_col);
        }

      /* as in move_item(), atoms and walls block the way */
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
      convert_to_canvas (board->theme, board->env, dest_row, dest_col, &x, &y);
      place_item (board, item, x, y);
      undo_history_push (board->history, item, src_row, src_col, dest_row, dest_col);
    }

  g_signal_emit (board, signals[MOVES_CHANGED], 0);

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
    selector_unselect (board);

  selector_move_to (board, row, col);

  item = get_item_by_row_col (board, row, col);
  if (was_selected && item != NULL)
    selector_select (board, item);
  else
    selector_show (board);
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
      move_item (board, selector->sel_item, direction);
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
      selector_show (board);
      selector_move_to (board, row, col);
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
        selector_unselect (board);
      else {
        item = get_item_by_row_col (board, selector->row, selector->col);
        if (item == NULL)
          break;

        tile = g_object_get_data (G_OBJECT (item), "tile");
        if (tile != NULL && tile_get_tile_type (tile) == TILE_TYPE_ATOM)
          selector_select (board, item);
      }
      break;
    case GDK_KEY_Escape:
      if (selector->selected)
        /* unselect item, show selector image */
        selector_unselect (board);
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

static gboolean on_key_pressed (GtkEventControllerKey *controller, guint keyval, guint keycode,
                                GdkModifierType state, AtomixBoard *board)
{
  if (!board->playable)
    return FALSE;

  return atomix_board_handle_key (board, keyval);
}

static void selector_move_to (AtomixBoard *board, guint row, guint col)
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

static void selector_arrows_show (AtomixBoard *board)
{
  SelectorData *data = &board->selector;

  if (board->sce == NULL)
    {
      selector_arrows_hide (board);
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

static void selector_select (AtomixBoard *board, GtkWidget *item)
{
  SelectorData *data = &board->selector;

  data->selected = TRUE;
  data->sel_item = item;

  gtk_widget_set_visible (data->selector, FALSE);
  selector_arrows_show (board);
}

static void selector_unselect (AtomixBoard *board)
{
  SelectorData *data = &board->selector;

  data->selected = FALSE;
  data->sel_item = NULL;

  if (!data->mouse_steering)
    selector_show (board);

  selector_arrows_hide (board);
}

static void selector_arrows_hide (AtomixBoard *board)
{
  g_slist_foreach (board->selector.arrows, set_widget_hidden, NULL);
}

static void selector_hide (AtomixBoard *board)
{
  gtk_widget_set_visible (board->selector.selector, FALSE);
  selector_arrows_hide (board);
}

static void selector_show (AtomixBoard *board)
{
  gtk_widget_set_visible (board->selector.selector, TRUE);
}

static void atomix_board_dispose (GObject *object)
{
  AtomixBoard *board = ATOMIX_BOARD (object);

  stop_item_anim (board);
  stop_celebration (board);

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
  signals[MOVES_CHANGED] =
    g_signal_new ("moves-changed", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 0);

  /**
   * AtomixBoard::molecule-built:
   *
   * Emitted when the molecule is built; its atoms are celebrated then,
   * and the level is finished after that.
   */
  signals[MOLECULE_BUILT] =
    g_signal_new ("molecule-built", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 0);

  /**
   * AtomixBoard::level-finished:
   *
   * Emitted when the molecule has been built and celebrated.
   */
  signals[LEVEL_FINISHED] =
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
                           G_CALLBACK (on_key_pressed), board, 0);
  gtk_widget_add_controller (GTK_WIDGET (board->canvas), board->key_controller);

  selector_create (board);

  return board;
}
