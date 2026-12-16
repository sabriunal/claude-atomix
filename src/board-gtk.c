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

#include "board-gtk.h"
#include "main.h"
#include "scaled-paintable.h"

/* how long an atom takes to slide: a fixed part plus a part for each
 * tile it passes, so that even a short move gets enough frames to look
 * smooth, and long moves do not drag on */
#define ANIM_BASE_TIME      80    /* milliseconds */
#define ANIM_TIME_PER_TILE  22    /* milliseconds */
#define ANIM_MAX_TIME      400    /* milliseconds */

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
  gint mouse_steering;
  GtkWidget *sel_item;
  GtkWidget *selector;
  GSList *arrows;
  GtkWidget *arrow_left;
  GtkWidget *arrow_right;
  GtkWidget *arrow_top;
  GtkWidget *arrow_bottom;
} SelectorData;

typedef struct
{
  GSList *moveables;
  GtkWidget *logo;
} LevelItems;

typedef enum
{
  UP,
  DOWN,
  LEFT,
  RIGHT
} ItemDirection;


// FIXME get rid of static variables
/* Static declarations, to be removed */
extern AtomixApp *app;
static GtkFixed *board_canvas = NULL;
static Theme *board_theme = NULL;
static PlayField *board_env = NULL;	/* the actual playfield */
static PlayField *board_sce = NULL;	/* the actual playfield */
static PlayField *board_shadow = NULL;	/* the shadow positions */
static AnimData *anim_data;	/* holds the date for the atom 
                               animation */
static LevelItems *level_items;
static GSList *board_canvas_items = NULL;	/* a list of all used  */
static Goal *board_goal = NULL;	/* the goal of this level */
static SelectorData *selector_data;	/* data about the selector */
static GtkEventController *key_controller = NULL; /* keyboard interaction handler */


/* Forward declarations of internal functions */
static gboolean on_key_press_event (GtkEventControllerKey *self, guint keyval, guint keycode,
                                    GdkModifierType state, gpointer user_data);
void board_gtk_render (void);
static void render_tile (Tile *tile, gint row, gint col);
GtkWidget* create_tile (double x, double y, Tile *tile);
void move_item (GtkWidget *item, ItemDirection direc);
static void start_item_anim (GtkWidget *item, gint start_x, gint start_y,
                             guint dest_row, guint dest_col);
static void stop_item_anim (void);
static GtkWidget *get_item_by_row_col (guint row, guint col);

static void selector_move_to (SelectorData *data, guint row, guint col);
static void selector_unselect (SelectorData *data);
static void selector_select (SelectorData *data, GtkWidget *item);
static SelectorData *selector_create (void);
static void selector_hide (SelectorData *data);
static void selector_show (SelectorData *data);
static void selector_arrows_hide (SelectorData *data);
static void selector_arrows_show (SelectorData *data);


/* Function implementations */

static void get_item_position (GtkWidget *item, gint *x, gint *y)
{
  double dx = 0, dy = 0;

  gtk_fixed_get_child_position (board_canvas, item, &dx, &dy);
  *x = (gint) dx;
  *y = (gint) dy;
}

static void set_widget_hidden (gpointer widget, gpointer data)
{
  gtk_widget_set_visible (GTK_WIDGET (widget), FALSE);
}

static void set_widget_shown (gpointer widget, gpointer data)
{
  gtk_widget_set_visible (GTK_WIDGET (widget), TRUE);
}

static void remove_from_canvas (gpointer widget, gpointer data)
{
  gtk_fixed_remove (board_canvas, GTK_WIDGET (widget));
}

static GtkWidget *get_item_by_row_col (guint row, guint col)
{
  gint width, height;
  gint item_point_x, item_point_y;
  guint item_row, item_col;
  GSList *list_item = level_items->moveables;

  theme_get_tile_size (board_theme, &width, &height);

  while (list_item != NULL) {
    get_item_position (list_item->data, &item_point_x, &item_point_y);

    convert_to_playfield (board_theme, board_env, item_point_x, item_point_y, &item_row, &item_col);

    if (item_col == col && item_row == row)
      return GTK_WIDGET (list_item->data);

    list_item = g_slist_next (list_item);
  }

  return NULL;
}

static void get_row_col_by_item (GtkWidget *item, guint *row, guint *col)
{
  gint x, y;

  g_return_if_fail (GTK_IS_WIDGET (item));

  get_item_position (item, &x, &y);
  convert_to_playfield (board_theme, board_env, x, y, row, col);

}

void move_item (GtkWidget *item, ItemDirection direc)
{
  gint x1, y1;
  guint src_row, src_col, dest_row, dest_col, tmp_row, tmp_col;
  Tile *tile;
  gint tw, th;

  get_item_position (item, &x1, &y1);
  theme_get_tile_size (board_theme, &tw, &th);
  convert_to_playfield (board_theme, board_env, x1, y1, &src_row, &src_col);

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

    if (tmp_row >= playfield_get_n_rows (board_sce) ||
        tmp_col >= playfield_get_n_cols (board_sce))
      break;

    tile = playfield_get_tile (board_sce, tmp_row, tmp_col);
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
    undo_push_move (item, src_row, src_col, dest_row, dest_col);

    /* undo is possible now, and redo is not */
    app->state = GAME_STATE_RUNNING;
    update_menu_item_state ();

    playfield_swap_tiles (board_sce, src_row, src_col, dest_row, dest_col);

    selector_hide (selector_data);

    start_item_anim (item, x1, y1, dest_row, dest_col);
  }
}

/* Moves the atom one frame further. The position follows the time that
 * has passed, so the speed does not depend on the frame rate. */
static gboolean move_item_anim (GtkWidget     *widget,
                                GdkFrameClock *frame_clock,
                                gpointer       data)
{
  gint64 now = gdk_frame_clock_get_frame_time (frame_clock);
  gdouble progress;

  if (anim_data->start_time == 0)
    anim_data->start_time = now;

  progress = (gdouble) (now - anim_data->start_time) / anim_data->duration;
  if (progress < 1.0) {
    /* ease in and out, so the atom neither jumps off nor stops abruptly */
    progress = (1.0 - cos (G_PI * progress)) / 2.0;
    gtk_fixed_move (GTK_FIXED (board_canvas), anim_data->item,
                    anim_data->start_x + (anim_data->end_x - anim_data->start_x) * progress,
                    anim_data->start_y + (anim_data->end_y - anim_data->start_y) * progress);
    return G_SOURCE_CONTINUE;
  }

  gtk_fixed_move (GTK_FIXED (board_canvas), anim_data->item,
                  anim_data->end_x, anim_data->end_y);
  anim_data->tick_id = 0;
  anim_data->item = NULL;
  selector_move_to (selector_data, anim_data->dest_row, anim_data->dest_col);

  if (goal_reached (board_goal, board_sce, anim_data->dest_row,
      anim_data->dest_col)){
    game_level_finished ();
  } else if (selector_data->selected)
      selector_select (selector_data, selector_data->sel_item);
  return G_SOURCE_REMOVE;
}

static void start_item_anim (GtkWidget *item, gint start_x, gint start_y,
                             guint dest_row, guint dest_col)
{
  gint tw, th, distance, tiles;

  theme_get_tile_size (board_theme, &tw, &th);

  anim_data->item = item;
  anim_data->dest_row = dest_row;
  anim_data->dest_col = dest_col;
  anim_data->start_x = start_x;
  anim_data->start_y = start_y;
  convert_to_canvas (board_theme, board_env, dest_row, dest_col,
                     &anim_data->end_x, &anim_data->end_y);

  distance = MAX (ABS (anim_data->end_x - start_x), ABS (anim_data->end_y - start_y));
  tiles = (distance + tw - 1) / tw;
  anim_data->duration = MIN (ANIM_BASE_TIME + tiles * ANIM_TIME_PER_TILE, ANIM_MAX_TIME) * 1000;
  anim_data->start_time = 0;

  anim_data->tick_id = gtk_widget_add_tick_callback (GTK_WIDGET (board_canvas),
                                                     move_item_anim, NULL, NULL);
}

static void stop_item_anim (void)
{
  if (anim_data->tick_id != 0)
    gtk_widget_remove_tick_callback (GTK_WIDGET (board_canvas), anim_data->tick_id);

  anim_data->tick_id = 0;
  anim_data->item = NULL;
}

static void board_handle_arrow_event (GtkGestureClick *gesture,
                                      gint n_press,
                                      gdouble x,
                                      gdouble y,
                                      gpointer direction)
{
  gtk_widget_grab_focus (GTK_WIDGET (board_canvas));
  /* is currently an object moved? */
  if (anim_data->tick_id != 0)
    return;
  if (app->state != GAME_STATE_RUNNING && app->state != GAME_STATE_RUNNING_UNMOVED)
    return;
  if (selector_data->selected) {
    selector_data->mouse_steering = TRUE;
    move_item (selector_data->sel_item, GPOINTER_TO_INT (direction));
    gtk_gesture_set_state (GTK_GESTURE (gesture), GTK_EVENT_SEQUENCE_CLAIMED);
  }
}

static GtkWidget* create_arrow (SelectorData *data, GdkPixbuf *pixbuf, ItemDirection direction) {
  GtkGesture *click;
  GtkWidget *arrow = create_picture_from_pixbuf (pixbuf);

  click = gtk_gesture_click_new ();
  g_signal_connect (click, "pressed",
                    G_CALLBACK (board_handle_arrow_event),
                    GINT_TO_POINTER (direction));
  gtk_widget_add_controller (arrow, GTK_EVENT_CONTROLLER (click));
  gtk_widget_set_cursor_from_name (arrow, "pointer");
  gtk_widget_set_visible (arrow, FALSE);

  data->arrows = g_slist_prepend (data->arrows, arrow);
  gtk_fixed_put (GTK_FIXED (board_canvas), arrow, 0, 0);
  g_object_unref (pixbuf);
  return arrow;
}

static SelectorData *selector_create (void)
{
  SelectorData *data;
  GdkPixbuf *pixbuf;
  GdkPixbuf *sel_arrows[4];
  gint tile_width, tile_height;

  data = g_new0 (SelectorData, 1);

  pixbuf = theme_get_selector_image (board_theme);
  theme_get_selector_arrow_images (board_theme, &sel_arrows[0]);
  theme_get_tile_size (board_theme, &tile_width, &tile_height);

  g_return_val_if_fail (pixbuf != NULL, NULL);

  data->row = 0;
  data->col = 0;
  data->sel_item = NULL;
  data->selected = FALSE;
  data->mouse_steering = FALSE;

  data->selector = create_picture_from_pixbuf (pixbuf);
  gtk_widget_set_can_target (data->selector, FALSE);
  gtk_widget_set_visible (data->selector, FALSE);
  gtk_fixed_put (GTK_FIXED (board_canvas), data->selector, 0, 0);
  g_object_unref (pixbuf);

  data->arrow_top = create_arrow (data, sel_arrows[0], UP);
  data->arrow_right = create_arrow (data, sel_arrows[1], RIGHT);
  data->arrow_bottom = create_arrow (data, sel_arrows[2], DOWN);
  data->arrow_left = create_arrow (data, sel_arrows[3], LEFT);

  return data;
}

static void create_logo (void)
{
  GtkWidget *logo_image;
  GtkWidget *tips_label;
  GdkPaintable *logo_paintable;

  level_items->logo = gtk_box_new (GTK_ORIENTATION_VERTICAL, 24);
  gtk_widget_add_css_class (level_items->logo, "logo-overlay");
  gtk_widget_set_can_target (level_items->logo, FALSE);

  /* rendered at a higher resolution, as the board may be shown scaled up */
  logo_paintable = atomix_scaled_paintable_new_for_svg_resource (RESOURCE_PATH "/atomix-logo.svg",
                                                                 THEME_RENDER_SCALE);
  logo_image = gtk_picture_new_for_paintable (logo_paintable);
  g_clear_object (&logo_paintable);
  gtk_picture_set_can_shrink (GTK_PICTURE (logo_image), FALSE);
  gtk_widget_set_valign (logo_image, GTK_ALIGN_END);
  gtk_widget_set_vexpand (logo_image, TRUE);
  gtk_box_append (GTK_BOX (level_items->logo), logo_image);

  tips_label = gtk_label_new (_("Guide the atoms through the maze to form molecules. "
                                "Click, or use the arrow keys and Enter, to select an atom and move it. "
                                "Be careful, though: an atom keeps moving until it hits a wall."));
  gtk_widget_set_valign (tips_label, GTK_ALIGN_START);
  gtk_widget_set_vexpand (tips_label, TRUE);
  gtk_label_set_justify (GTK_LABEL (tips_label), GTK_JUSTIFY_CENTER);
  gtk_label_set_wrap (GTK_LABEL (tips_label), TRUE);
  gtk_box_append (GTK_BOX (level_items->logo), tips_label);

  /* the board's parent is an overlay: showing the logo on top of the board
   * must not change the size of the board */
  gtk_overlay_add_overlay (GTK_OVERLAY (gtk_widget_get_parent (GTK_WIDGET (board_canvas))),
                           level_items->logo);
}

static void create_background_floor (void)
{
  int row, col;
  Tile *tile;
  GQuark quark;
  int tile_width, tile_height;
  GdkPixbuf *pixbuf = NULL;
  GdkTexture *texture;
  GtkWidget *item;

  quark = g_quark_from_static_string ("floor");
  theme_get_tile_size (board_theme, &tile_width, &tile_height);

  tile = tile_new (TILE_TYPE_FLOOR);
  tile_set_base_id (tile, quark);
  pixbuf = theme_get_tile_image (board_theme, tile);

  /* all the floor tiles share one texture */
  texture = create_texture_from_pixbuf (pixbuf);

  for (row = 0; row < BGR_FLOOR_ROWS; row++)
    for (col = 0; col < BGR_FLOOR_COLS; col++) {
      item = create_picture_from_texture (texture, tile_width);
      gtk_widget_set_can_target (item, FALSE);
      g_object_set_data_full (G_OBJECT (item), "tile", g_object_ref (tile), g_object_unref);
      gtk_fixed_put (GTK_FIXED (board_canvas), item, col * tile_width, row * tile_height);
    }

  g_object_unref (texture);
  g_object_unref (pixbuf);
  g_object_unref (tile);
}

/* Draws the board with another theme, for example when the style changes
 * to dark. The tiles keep their widgets, so the positions of the atoms,
 * the selection and the moves to undo all stay as they are. */
void board_gtk_set_theme (Theme *theme)
{
  GHashTable *textures;
  GtkWidget *child;

  g_return_if_fail (IS_THEME (theme));

  g_object_ref (theme);
  g_clear_object (&board_theme);
  board_theme = theme;

  /* widgets that show the same tile, like the floor, share a texture */
  textures = g_hash_table_new_full (NULL, NULL, NULL, g_object_unref);

  for (child = gtk_widget_get_first_child (GTK_WIDGET (board_canvas));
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
          GdkPixbuf *pixbuf = theme_get_tile_image (board_theme, tile);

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

void board_gtk_init (Theme * theme, gpointer canvas)
{
  board_theme = theme;
  board_canvas = canvas;
  g_object_ref (theme);
  board_theme = theme;
  board_env = NULL;
  board_sce = NULL;
  board_goal = NULL;

  /* Animation Data Setup */
  anim_data = g_new0 (AnimData, 1);
  anim_data->tick_id = 0;
  anim_data->item = NULL;

  undo_clear ();
  level_items = g_new0 (LevelItems, 1);

  create_background_floor ();
  create_logo ();

  key_controller = gtk_event_controller_key_new ();
  g_signal_connect (key_controller, "key-pressed",
                    G_CALLBACK (on_key_press_event), app);
  gtk_widget_add_controller (GTK_WIDGET (board_canvas), key_controller);

  selector_data = selector_create ();
}

void board_gtk_render (void) {
  guint row, col;
  Tile *tile;

  g_return_if_fail (board_theme != NULL);

  /* render one row more than the actual environment because
     of the shadow, which is one row/col larger */

  for (row = 0; row <= playfield_get_n_rows (board_env); row++) {
    for (col = 0; col <= playfield_get_n_cols (board_env); col++) {
      if (row < playfield_get_n_rows (board_env) &&
          col < playfield_get_n_cols (board_env)) {
        tile = playfield_get_tile (board_sce, row, col);
        if (tile != NULL) {
          render_tile (tile, row, col);
          g_object_unref (tile);
        }

        tile = playfield_get_tile (board_env, row, col);

        if (tile != NULL) {
          render_tile (tile, row, col);
          if (tile_get_tile_type (tile) == TILE_TYPE_WALL)
            playfield_set_tile (board_sce, row, col, tile);

          g_object_unref (tile);
        }
      }

      tile = playfield_get_tile (board_shadow, row, col);
      if (tile != NULL) {
        render_tile (tile, row, col);
        g_object_unref (tile);
      }
    }
  }
}

static void render_tile (Tile *tile, gint row, gint col) {
  TileType type;
  gint x, y;

  type = tile_get_tile_type (tile);
  switch (type) {
    case TILE_TYPE_ATOM:
    case TILE_TYPE_WALL:
    case TILE_TYPE_SHADOW:
      convert_to_canvas (board_theme, board_env, row, col, &x, &y);
      create_tile (x, y, tile);
      break;

    case TILE_TYPE_UNKNOWN:
    case TILE_TYPE_FLOOR:
    case TILE_TYPE_NONE:
    case TILE_TYPE_LAST:
    default:
      break;
  }
}

static void show_sensitive (GtkWidget *widget)
{
  gtk_widget_set_visible (widget, gtk_widget_is_sensitive (widget));
}

static void show_arrow_group (SelectorData *data)
{
  g_slist_foreach (data->arrows, (GFunc)show_sensitive, NULL);
}


static void board_handle_item_event (GtkGestureClick *gesture,
                                     gint n_press,
                                     gdouble x,
                                     gdouble y,
                                     gpointer data) {
  gboolean just_unselect;
  guint new_row, new_col;
  GtkWidget *item = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (gesture));

  gtk_widget_grab_focus (GTK_WIDGET (board_canvas));
  /* is currently an object moved? */
  if (anim_data->tick_id != 0)
    return;
  if (app->state != GAME_STATE_RUNNING && app->state != GAME_STATE_RUNNING_UNMOVED)
    return;

  {
    selector_data->mouse_steering = TRUE;
    just_unselect = (item == selector_data->sel_item);

    if (selector_data->selected)
      /* unselect item, show selector image */
      selector_unselect (selector_data);

    if (!just_unselect) {
      get_row_col_by_item (item, &new_row, &new_col);
      selector_move_to (selector_data, new_row, new_col);
      selector_select (selector_data, item);
    }
  }
}

GtkWidget* create_tile (double x, double y,
                       Tile *tile)
{
  GdkPixbuf *pixbuf = NULL;
  GtkWidget *item = NULL;
  pixbuf = theme_get_tile_image (board_theme, tile);

  item = create_picture_from_pixbuf (pixbuf);
  g_object_unref (pixbuf);

  if (tile_get_tile_type (tile) == TILE_TYPE_ATOM) {
    GtkGesture *click = gtk_gesture_click_new ();
    g_signal_connect (click, "pressed",
                      G_CALLBACK (board_handle_item_event), NULL);
    gtk_widget_add_controller (item, GTK_EVENT_CONTROLLER (click));
    gtk_widget_set_cursor_from_name (item, "pointer");
    level_items->moveables = g_slist_prepend (level_items->moveables, item);
  } else {
    gtk_widget_set_can_target (item, FALSE);
  }

  gtk_fixed_put (GTK_FIXED (board_canvas), item, x, y);

  g_object_set_data_full (G_OBJECT (item), "tile", g_object_ref (tile), g_object_unref);

  board_canvas_items = g_slist_prepend (board_canvas_items, item);
  return item;
}

void board_gtk_init_level (PlayField * base_env, PlayField * sce, Goal * goal)
{
  gint row, col;

  /* init item anim structure */
  stop_item_anim ();

  /* reset undo of moves */
  undo_clear ();

  board_gtk_clear ();

  /* init board */
  board_env = playfield_generate_environment (base_env, board_theme);
  board_sce = playfield_copy (sce);
  board_shadow = playfield_generate_shadow (base_env);

  /* init goal */
  board_goal = g_object_ref (goal);

  /* init selector */
  row = playfield_get_n_rows (board_env) / 2;
  col = playfield_get_n_cols (board_env) / 2;
  selector_move_to (selector_data, row, col);
  selector_unselect (selector_data);
  selector_show (selector_data);
  selector_arrows_hide (selector_data);
  /* render level */
  board_gtk_render ();
  board_gtk_show ();
}

void board_gtk_destroy (void)
{
  if (board_env)
    g_object_unref (board_env);
  if (board_sce)
    g_object_unref (board_sce);
  if (anim_data)
    g_free (anim_data);
  if (level_items)
    g_free (level_items);
  undo_clear ();

  if (selector_data) {
    g_slist_free (selector_data->arrows);
    g_free (selector_data);
  }

  if (board_theme)
    g_object_unref (board_theme);

  if (board_goal)
    g_object_unref (board_goal);

}

void board_gtk_clear (void)
{
  g_slist_foreach (board_canvas_items, remove_from_canvas, NULL);
  g_slist_free (board_canvas_items);
  board_canvas_items = NULL;

  g_slist_free (level_items->moveables);
  level_items->moveables = NULL;

/* clear board */
  if (board_env)
    {
      g_object_unref (board_env);
      board_env = NULL;
    }
  if (board_sce)
    {
      g_object_unref (board_sce);
      board_sce = NULL;
    }
  if (board_goal)
    {
      g_object_unref (board_goal);
      board_goal = NULL;
    }
  if (board_shadow)
    {
      g_object_unref (board_shadow);
      board_shadow = NULL;
    }

  selector_hide (selector_data);

}

void board_gtk_print (void)
{
  g_print ("Board:\n");
  playfield_print (board_env);
}

void board_gtk_hide (void)
{
  g_slist_foreach (level_items->moveables, set_widget_hidden, NULL);
  g_slist_foreach (selector_data->arrows, set_widget_hidden, NULL);
}

void board_gtk_show (void)
{
  g_slist_foreach (level_items->moveables, set_widget_shown, NULL);
  if (selector_data->selected)
    selector_arrows_show (selector_data);
}

gboolean board_gtk_undo_move (void)
{
  UndoMove *move;
  gint x_dest, y_dest;

  g_return_val_if_fail (board_theme != NULL, FALSE);

  if (anim_data->tick_id != 0)
    return FALSE;

  move = undo_pop_move ();
  if (move == NULL)
    return FALSE;

  playfield_swap_tiles (board_sce,
                        move->src_row, move->src_col, 
                        move->dest_row, move->dest_col);

  if (selector_data->selected) {
    selector_hide (selector_data);
    selector_move_to (selector_data, move->src_row, move->src_col);
  }

  convert_to_canvas (board_theme, board_env, move->dest_row,
             move->dest_col, &x_dest, &y_dest);

  selector_data->sel_item = move->item;
  start_item_anim (move->item, x_dest, y_dest, move->src_row, move->src_col);
  g_free (move);

  return TRUE;
}

/* makes the last undone move again */
gboolean board_gtk_redo_move (void)
{
  UndoMove *move;
  gint x_dest, y_dest;

  g_return_val_if_fail (board_theme != NULL, FALSE);

  if (anim_data->tick_id != 0)
    return FALSE;

  move = redo_pop_move ();
  if (move == NULL)
    return FALSE;

  playfield_swap_tiles (board_sce,
                        move->src_row, move->src_col,
                        move->dest_row, move->dest_col);

  if (selector_data->selected) {
    selector_hide (selector_data);
    selector_move_to (selector_data, move->dest_row, move->dest_col);
  }

  convert_to_canvas (board_theme, board_env, move->src_row,
                     move->src_col, &x_dest, &y_dest);

  selector_data->sel_item = move->item;
  start_item_anim (move->item, x_dest, y_dest, move->dest_row, move->dest_col);
  g_free (move);

  return TRUE;
}

void board_gtk_show_logo (gboolean visible)
{
  gtk_widget_set_visible (level_items->logo, visible);
}

/* Finds the atom after the given position, or before it when step is -1,
 * going through the board row by row and starting over at its end. */
static gboolean find_next_atom (guint row, guint col, gint step,
                                guint *atom_row, guint *atom_col)
{
  gint n_rows = playfield_get_n_rows (board_sce);
  gint n_cols = playfield_get_n_cols (board_sce);
  gint n_tiles = n_rows * n_cols;
  gint start, i;

  if (n_tiles == 0)
    return FALSE;

  start = (gint) row * n_cols + (gint) col;
  if (start < 0 || start >= n_tiles)
    start = step > 0 ? -1 : n_tiles;

  for (i = 1; i <= n_tiles; i++)
    {
      gint index = ((start + step * i) % n_tiles + n_tiles) % n_tiles;
      Tile *tile = playfield_get_tile (board_sce, index / n_cols, index % n_cols);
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
static void select_next_atom (gint step)
{
  gboolean was_selected = selector_data->selected;
  guint row, col;
  GtkWidget *item;

  if (!find_next_atom (selector_data->row, selector_data->col, step, &row, &col))
    return;

  selector_data->mouse_steering = FALSE;
  if (was_selected)
    selector_unselect (selector_data);

  selector_move_to (selector_data, row, col);

  item = get_item_by_row_col (row, col);
  if (was_selected && item != NULL)
    selector_select (selector_data, item);
  else
    selector_show (selector_data);
}

gboolean board_gtk_handle_key_event (GObject * canvas, guint keyval,
                                     gpointer data)
{
  GtkWidget *item;
  guint new_row, new_col;
  Tile *tile;

  g_return_val_if_fail (selector_data != NULL, FALSE);

  new_row = selector_data->row;
  new_col = selector_data->col;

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
  if (anim_data->tick_id != 0)
    return TRUE;

  switch (keyval) {
    case GDK_KEY_space:
    case GDK_KEY_Return:
    case GDK_KEY_KP_Enter:
      selector_data->mouse_steering = FALSE;
      if (selector_data->selected)
        /* unselect item, show selector image */
        selector_unselect (selector_data);
      else {
        item = get_item_by_row_col (selector_data->row, selector_data->col);
        if (item == NULL)
          break;
        if (g_object_get_data (G_OBJECT (item), "tile") == NULL)
          break;

        tile = TILE (g_object_get_data (G_OBJECT (item), "tile"));

        if (tile_get_tile_type (tile) == TILE_TYPE_ATOM)
          selector_select (selector_data, item);
      }
      break;
    case GDK_KEY_Escape:
      if (selector_data->selected)
        /* unselect item, show selector image */
        selector_unselect (selector_data);
      break;
    case GDK_KEY_Tab:
    case GDK_KEY_KP_Tab:
      select_next_atom (1);
      break;
    case GDK_KEY_ISO_Left_Tab:
      /* Shift+Tab */
      select_next_atom (-1);
      break;
    case GDK_KEY_Left:
      selector_data->mouse_steering = FALSE;
      if (!selector_data->selected) {
        new_col--;
        if (new_col < playfield_get_n_cols (board_env)) {
          selector_show (selector_data);
          selector_move_to (selector_data, new_row, new_col);
        }
      } else
        move_item (selector_data->sel_item, LEFT); /* selector will be
                                                    moved in this
                                                    function */
      break;

    case GDK_KEY_Right:
      selector_data->mouse_steering = FALSE;
      if (!selector_data->selected) {
        new_col++;
        if (new_col < playfield_get_n_cols (board_env)) {
          selector_show (selector_data);
          selector_move_to (selector_data, new_row, new_col);
        }
      } else
        move_item (selector_data->sel_item, RIGHT); /* selector will be
                                                    moved in this
                                                    function */
      break;

    case GDK_KEY_Up:
      selector_data->mouse_steering = FALSE;
      if (!selector_data->selected) {
        new_row--;
        if (new_row < playfield_get_n_rows (board_env)) {
          selector_show (selector_data);
          selector_move_to (selector_data, new_row, new_col);
        }
      } else
        move_item (selector_data->sel_item, UP);  /* selector will be moved
                                                  in this function */
      break;

    case GDK_KEY_Down:
      selector_data->mouse_steering = FALSE;
      if (!selector_data->selected) {
        new_row++;
        if (new_row < playfield_get_n_rows (board_env)) {
          selector_show (selector_data);
          selector_move_to (selector_data, new_row, new_col);
        }
      } else
        move_item (selector_data->sel_item, DOWN);  /* selector will be
                                                    moved in this function */
      break;

    default:
      break;
    }

  return TRUE;
}

static gboolean on_key_press_event (GtkEventControllerKey *self, guint keyval, guint keycode,
                                    GdkModifierType state, gpointer user_data)
{
  if ((app->state == GAME_STATE_RUNNING) || (app->state == GAME_STATE_RUNNING_UNMOVED))
    return board_gtk_handle_key_event (NULL, keyval, NULL);

  return FALSE;
}

static void selector_move_to (SelectorData *data, guint row, guint col)
{
  int tile_width, tile_height;
  int x, y;

  g_return_if_fail (data != NULL);

  theme_get_tile_size (board_theme, &tile_width, &tile_height);

  convert_to_canvas (board_theme, board_env, row, col, &x, &y);

  g_object_ref (data->selector);
  gtk_fixed_remove (GTK_FIXED (board_canvas), data->selector);
  gtk_fixed_put (GTK_FIXED (board_canvas), data->selector, x, y);
  g_object_unref (data->selector);

  gtk_fixed_move (GTK_FIXED (board_canvas), data->arrow_left, x - tile_width, y);
  gtk_fixed_move (GTK_FIXED (board_canvas), data->arrow_right, x + tile_width, y);
  gtk_fixed_move (GTK_FIXED (board_canvas), data->arrow_top, x, y - tile_width);
  gtk_fixed_move (GTK_FIXED (board_canvas), data->arrow_bottom, x, y + tile_width);

  data->row = row;
  data->col = col;
}

static void check_for_arrow (gint r, gint c, GtkWidget *arrow) {
  Tile *tile;

  tile = playfield_get_tile (board_sce, r, c);

  gtk_widget_set_sensitive (arrow, tile == NULL);

  if (tile != NULL)
    g_object_unref (tile);
}

static void selector_arrows_show (SelectorData *data)
{
  guint r, c;

  if (board_sce == NULL)
    {
      selector_arrows_hide (data);
      return;
    }

  r = data->row - 1;
  c = data->col;
//  if (r >= 0)
    check_for_arrow (r, c, data->arrow_top);

  r = data->row;
  c = data->col + 1;

  if (c < playfield_get_n_cols (board_sce))
    check_for_arrow (r, c, data->arrow_right);

  r = data->row + 1;
  c = data->col;

  if (r < playfield_get_n_rows (board_sce))
    check_for_arrow (r, c, data->arrow_bottom);

  r = data->row;
  c = data->col - 1;

//  if (c >= 0)
    check_for_arrow (r, c, data->arrow_left);

  /* the arrows show at once, whether the atom was chosen with the mouse
   * or with the keyboard */
  show_arrow_group (data);
}

static void selector_select (SelectorData *data, GtkWidget *item)
{
  gint x, y;

  g_return_if_fail (data != NULL);
  get_item_position (item, &x, &y);

  data->selected = TRUE;
  data->sel_item = item;

  gtk_widget_set_visible (data->selector, FALSE);
  selector_arrows_show (data);
}

static void selector_unselect (SelectorData *data)
{
  g_return_if_fail (data != NULL);

  data->selected = FALSE;
  data->sel_item = NULL;

  if (!data->mouse_steering)
    selector_show (data);

  selector_arrows_hide (data);
}

static void selector_arrows_hide (SelectorData *data)
{
  g_slist_foreach (data->arrows, set_widget_hidden, NULL);
}

static void selector_hide (SelectorData *data)
{
  gtk_widget_set_visible (data->selector, FALSE);
  selector_arrows_hide (data);
}

static void selector_show (SelectorData *data)
{
  gtk_widget_set_visible (data->selector, TRUE);
}

