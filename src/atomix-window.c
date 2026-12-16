/* Atomix -- a little puzzle game about atoms and molecules.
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

#include "atomix-application.h"
#include "atomix-window.h"
#include "clock.h"
#include "level.h"
#include "scale-bin.h"

/* the height at the top of the screen that shows the header bar in
 * fullscreen */
#define HEADER_REVEAL_HEIGHT 6

struct _AtomixWindow
{
  AdwApplicationWindow parent_instance;

  AtomixGame *game;
  GSettings *settings;

  /* from the template */
  AdwToolbarView *toolbar_view;
  GtkWidget *headerbar;
  GtkWidget *game_button;
  GtkWidget *continue_button;
  GtkWidget *pause_button;
  GtkWidget *menu_button;
  AdwToastOverlay *toast_overlay;
  GtkWidget *game_fixed;
  GtkWidget *paused_label;
  GtkWidget *stats_stack;
  GtkWidget *idle_label;
  GtkWidget *level_value;
  GtkWidget *molecule_value;
  GtkWidget *formula_value;
  GtkWidget *score_value;
  GtkWidget *clock;
  GtkWidget *preview_fixed;
};

G_DEFINE_FINAL_TYPE (AtomixWindow, atomix_window, ADW_TYPE_APPLICATION_WINDOW)

static AtomixApplication *get_application (AtomixWindow *self)
{
  return ATOMIX_APPLICATION (gtk_window_get_application (GTK_WINDOW (self)));
}

static void update_actions (AtomixWindow *self);
static void update_statistics (AtomixWindow *self);

static void enable_action (AtomixWindow *self, const gchar *name, gboolean enabled)
{
  GAction *action = g_action_map_lookup_action (G_ACTION_MAP (self), name);

  g_simple_action_set_enabled (G_SIMPLE_ACTION (action), enabled);
}

/* the keys go to the board after the game changes */
static void focus_board (AtomixWindow *self)
{
  gtk_widget_grab_focus (self->game_fixed);
}

/* ===============================================================

             Actions

-------------------------------------------------------------- */

static void game_new_cb (GSimpleAction *action, GVariant *parameter, gpointer data)
{
  AtomixWindow *self = data;

  atomix_game_start (self->game);
  focus_board (self);
}

static void game_resume_cb (GSimpleAction *action, GVariant *parameter, gpointer data)
{
  AtomixWindow *self = data;

  atomix_game_resume (self->game);
  focus_board (self);
}

static void game_end_cb (GSimpleAction *action, GVariant *parameter, gpointer data)
{
  AtomixWindow *self = data;

  atomix_game_end (self->game);
  focus_board (self);
}

static void level_reset_cb (GSimpleAction *action, GVariant *parameter, gpointer data)
{
  AtomixWindow *self = data;

  atomix_game_restart_level (self->game);
  focus_board (self);
}

static void game_pause_cb (GSimpleAction *action, GVariant *parameter, gpointer data)
{
  AtomixWindow *self = data;

  atomix_game_toggle_pause (self->game);
  focus_board (self);
}

static void game_undo_cb (GSimpleAction *action, GVariant *parameter, gpointer data)
{
  AtomixWindow *self = data;

  atomix_game_undo (self->game);
  focus_board (self);
}

static void game_redo_cb (GSimpleAction *action, GVariant *parameter, gpointer data)
{
  AtomixWindow *self = data;

  atomix_game_redo (self->game);
  focus_board (self);
}

static void game_scores_cb (GSimpleAction *action, GVariant *parameter, gpointer data)
{
  AtomixWindow *self = data;

  atomix_application_show_scores (get_application (self));
}

static void fullscreen_cb (GSimpleAction *action, GVariant *state, gpointer data)
{
  AtomixWindow *self = data;

  if (g_variant_get_boolean (state))
    gtk_window_fullscreen (GTK_WINDOW (self));
  else
    gtk_window_unfullscreen (GTK_WINDOW (self));
}

/* ---------------------------------------------------------------- level list */

static void on_level_row_activated (AdwActionRow *row, AtomixWindow *self)
{
  guint index = GPOINTER_TO_UINT (g_object_get_data (G_OBJECT (row), "level-index"));

  adw_dialog_close (ADW_DIALOG (gtk_widget_get_ancestor (GTK_WIDGET (row), ADW_TYPE_DIALOG)));
  atomix_game_practice (self->game, index);
  focus_board (self);
}

static void add_row_icon (GtkWidget *row, const gchar *icon_name, const gchar *label,
                          const gchar *css_class)
{
  GtkWidget *icon = gtk_image_new_from_icon_name (icon_name);

  if (css_class != NULL)
    gtk_widget_add_css_class (icon, css_class);
  gtk_widget_set_tooltip_text (icon, label);
  gtk_accessible_update_property (GTK_ACCESSIBLE (icon),
                                  GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
  adw_action_row_add_suffix (ADW_ACTION_ROW (row), icon);
}

static void level_select_cb (GSimpleAction *action, GVariant *parameter, gpointer data)
{
  AtomixWindow *self = data;
  LevelManager *lm = atomix_application_get_level_manager (get_application (self));
  Level *current_level = atomix_game_get_level (self->game);
  AdwDialog *dialog;
  GtkWidget *toolbar, *page, *group;
  GtkWidget *focus_row = NULL;
  guint n_levels, n_finished = 0, i;
  gint current = -1;
  g_autofree gchar *count = NULL;
  g_autofree gchar *description = NULL;

  if (current_level != NULL)
    current = level_manager_get_level_index (lm, current_level);

  dialog = adw_dialog_new ();
  adw_dialog_set_title (dialog, _("Select Level"));
  adw_dialog_set_content_width (dialog, 360);
  adw_dialog_set_content_height (dialog, 560);

  page = adw_preferences_page_new ();
  group = adw_preferences_group_new ();
  adw_preferences_page_add (ADW_PREFERENCES_PAGE (page), ADW_PREFERENCES_GROUP (group));

  n_levels = level_manager_get_n_levels (lm);
  for (i = 0; i < n_levels; i++)
    {
      Level *level = level_manager_get_level (lm, i);
      GtkWidget *row, *number;
      gchar *text;

      if (level == NULL)
        continue;

      row = adw_action_row_new ();
      text = g_markup_escape_text (_(level_get_name (level)), -1);
      adw_preferences_row_set_title (ADW_PREFERENCES_ROW (row), text);
      g_free (text);
      adw_action_row_set_subtitle (ADW_ACTION_ROW (row), level_get_formula (level));
      gtk_list_box_row_set_activatable (GTK_LIST_BOX_ROW (row), TRUE);

      text = g_strdup_printf ("%u", i + 1);
      number = gtk_label_new (text);
      g_free (text);
      gtk_label_set_width_chars (GTK_LABEL (number), 2);
      gtk_label_set_xalign (GTK_LABEL (number), 1.0);
      gtk_widget_add_css_class (number, "dim-label");
      gtk_widget_add_css_class (number, "numeric");
      adw_action_row_add_prefix (ADW_ACTION_ROW (row), number);

      if (atomix_game_get_best_time (self->game, level) >= 0)
        {
          gint best = atomix_game_get_best_time (self->game, level);
          g_autofree gchar *time = g_strdup_printf ("%d:%02d", best / 60, best % 60);
          GtkWidget *label = gtk_label_new (time);

          gtk_widget_add_css_class (label, "dim-label");
          gtk_widget_add_css_class (label, "numeric");
          gtk_widget_set_tooltip_text (label, _("Best time"));
          adw_action_row_add_suffix (ADW_ACTION_ROW (row), label);
        }

      if (atomix_game_is_level_finished (self->game, level))
        {
          add_row_icon (row, "object-select-symbolic", _("Finished"), "success");
          n_finished++;
        }

      if ((gint) i == current)
        {
          add_row_icon (row, "media-playback-start-symbolic", _("Being played"), NULL);
          focus_row = row;
        }

      g_object_set_data (G_OBJECT (row), "level-index", GUINT_TO_POINTER (i));
      g_signal_connect (row, "activated", G_CALLBACK (on_level_row_activated), self);
      adw_preferences_group_add (ADW_PREFERENCES_GROUP (group), row);

      g_object_unref (level);
    }

  /* Translators: in the Select Level dialog; %u are numbers of levels */
  count = g_strdup_printf (ngettext ("%u of %u level finished.", "%u of %u levels finished.", n_levels),
                           n_finished, n_levels);
  if (atomix_game_get_state (self->game) != GAME_STATE_NOT_RUNNING &&
      !atomix_game_is_practice (self->game))
    description = g_strconcat (count, " ",
                               _("A level chosen here is played for practice and earns no points. "
                                 "The current game ends, and its score is kept."), NULL);
  else
    description = g_strconcat (count, " ",
                               _("A level chosen here is played for practice and earns no points."), NULL);
  adw_preferences_group_set_description (ADW_PREFERENCES_GROUP (group), description);

  toolbar = adw_toolbar_view_new ();
  adw_toolbar_view_add_top_bar (ADW_TOOLBAR_VIEW (toolbar), adw_header_bar_new ());
  adw_toolbar_view_set_content (ADW_TOOLBAR_VIEW (toolbar), page);
  adw_dialog_set_child (dialog, toolbar);

  if (focus_row != NULL)
    adw_dialog_set_focus (dialog, focus_row);

  adw_dialog_present (dialog, GTK_WIDGET (self));
}

static const GActionEntry win_entries[] =
  {
    { "GameNew", game_new_cb, NULL, NULL, NULL },
    { "GameResume", game_resume_cb, NULL, NULL, NULL },
    { "GameEnd", game_end_cb, NULL, NULL, NULL },
    { "LevelSelect", level_select_cb, NULL, NULL, NULL },
    { "LevelReset", level_reset_cb, NULL, NULL, NULL },
    { "GameUndo", game_undo_cb, NULL, NULL, NULL },
    { "GameRedo", game_redo_cb, NULL, NULL, NULL },
    { "GamePause", game_pause_cb, NULL, NULL, NULL },
    { "GameScores", game_scores_cb, NULL, NULL, NULL },
    { "Fullscreen", NULL, NULL, "false", fullscreen_cb },
  };

/* ===============================================================

             Showing the game

-------------------------------------------------------------- */

static void update_actions (AtomixWindow *self)
{
  GameState state = atomix_game_get_state (self->game);
  gboolean running = state != GAME_STATE_NOT_RUNNING;
  gboolean playing = state == GAME_STATE_RUNNING || state == GAME_STATE_RUNNING_UNMOVED;
  gboolean celebrating = atomix_game_is_celebrating (self->game);
  gint saved_level = atomix_game_get_saved_level (self->game);
  gboolean can_resume = !running && saved_level >= 0;

  enable_action (self, "GameNew", !running);
  enable_action (self, "GameEnd", running);
  enable_action (self, "LevelSelect", state != GAME_STATE_PAUSED);
  enable_action (self, "LevelReset", state == GAME_STATE_RUNNING && !celebrating);
  enable_action (self, "GameUndo", atomix_game_can_undo (self->game));
  enable_action (self, "GameRedo", atomix_game_can_redo (self->game));
  enable_action (self, "GamePause", (playing && !celebrating) || state == GAME_STATE_PAUSED);
  enable_action (self, "GameResume", can_resume);

  /* a saved game can be continued while no game is played */
  gtk_widget_set_visible (self->continue_button, can_resume);
  if (can_resume)
    {
      /* Translators: tooltip of the Continue button: %d is the level
       * number the saved game continues at */
      g_autofree gchar *tooltip = g_strdup_printf (_("Continue the saved game at level %d"),
                                                   saved_level + 1);
      gtk_widget_set_tooltip_text (self->continue_button, tooltip);
    }

  /* the header bar button starts a game, or ends the one being played */
  gtk_button_set_label (GTK_BUTTON (self->game_button),
                        running ? _("End Game") : _("New Game"));
  gtk_actionable_set_action_name (GTK_ACTIONABLE (self->game_button),
                                  running ? "win.GameEnd" : "win.GameNew");

  gtk_button_set_icon_name (GTK_BUTTON (self->pause_button),
                            state == GAME_STATE_PAUSED ? "media-playback-start-symbolic"
                                                       : "media-playback-pause-symbolic");
  gtk_widget_set_visible (self->paused_label, state == GAME_STATE_PAUSED);
}

static void update_statistics (AtomixWindow *self)
{
  Level *level = atomix_game_get_level (self->game);
  gchar *text;

  if (atomix_game_get_state (self->game) == GAME_STATE_NOT_RUNNING || level == NULL)
    {
      GString *idle = g_string_new (NULL);
      gint saved_level = atomix_game_get_saved_level (self->game);
      guint last_score;

      /* instead of empty statistics, tell what can be done */
      if (atomix_game_get_last_score (self->game, &last_score))
        {
          /* Translators: shown in the statistics while no game is played */
          g_string_append_printf (idle, ngettext ("The last game ended with %u point.",
                                                  "The last game ended with %u points.",
                                                  last_score),
                                  last_score);
          g_string_append (idle, "\n\n");
        }

      if (saved_level >= 0)
        {
          guint saved_score = atomix_game_get_saved_score (self->game);

          /* Translators: shown in the statistics while no game is played;
           * %d is a level number, %u a score */
          g_string_append_printf (idle, ngettext ("A saved game continues at level %d with %u point.",
                                                  "A saved game continues at level %d with %u points.",
                                                  saved_score),
                                  saved_level + 1, saved_score);
        }
      else
        /* Translators: shown in the statistics while no game is played */
        g_string_append (idle, _("Start a new game, or choose a level to practice."));

      gtk_label_set_text (GTK_LABEL (self->idle_label), idle->str);
      g_string_free (idle, TRUE);

      gtk_stack_set_visible_child_name (GTK_STACK (self->stats_stack), "idle");
      return;
    }

  gtk_stack_set_visible_child_name (GTK_STACK (self->stats_stack), "game");

  text = g_strdup_printf ("%d", atomix_game_get_level_number (self->game));
  gtk_label_set_text (GTK_LABEL (self->level_value), text);
  g_free (text);

  gtk_label_set_text (GTK_LABEL (self->molecule_value), _(level_get_name (level)));
  gtk_label_set_markup (GTK_LABEL (self->formula_value), level_get_formula (level));

  if (atomix_game_is_practice (self->game))
    /* Translators: shown as the score of a practice game, which earns
     * no points */
    gtk_label_set_text (GTK_LABEL (self->score_value), _("Practice"));
  else
    {
      text = g_strdup_printf ("%u", atomix_game_get_score (self->game));
      gtk_label_set_text (GTK_LABEL (self->score_value), text);
      g_free (text);
    }
}

static void on_game_changed (AtomixGame *game, AtomixWindow *self)
{
  update_actions (self);
  update_statistics (self);
}

/* tells the player how the level went, while the next one starts */
static void on_level_finished (AtomixGame *game, const gchar *name, gint seconds,
                               guint points, gboolean practice, gboolean new_best,
                               AtomixWindow *self)
{
  g_autofree gchar *time = g_strdup_printf ("%d:%02d", seconds / 60, seconds % 60);
  g_autofree gchar *title = NULL;
  AdwToast *toast;

  if (practice)
    /* Translators: shown when a practice level is finished: the molecule's
     * name and the time it took (minutes:seconds) */
    title = g_strdup_printf (_("%s built in %s"), _(name), time);
  else
    /* Translators: shown when a level is finished: the molecule's name, the
     * time it took (minutes:seconds) and the points earned */
    title = g_strdup_printf (ngettext ("%s built in %s: %u point",
                                       "%s built in %s: %u points", points),
                             _(name), time, points);

  if (new_best)
    {
      /* Translators: added to the message shown when a level is finished
       * faster than ever before; %s is that message */
      gchar *text = g_strdup_printf (_("%s, a new best time"), title);

      g_free (title);
      title = text;
    }

  toast = adw_toast_new (title);
  adw_toast_set_timeout (toast, 3);
  adw_toast_overlay_add_toast (self->toast_overlay, toast);
}

static void on_all_levels_finished (AtomixGame *game, guint score, AtomixWindow *self)
{
  AdwDialog *dialog;
  g_autofree gchar *body = NULL;

  dialog = adw_alert_dialog_new (_("Congratulations! You have finished all Atomix levels."), NULL);
  body = g_strdup_printf (_("Your score is %u."), score);
  adw_alert_dialog_set_body (ADW_ALERT_DIALOG (dialog), body);
  adw_alert_dialog_add_response (ADW_ALERT_DIALOG (dialog), "close", _("_Close"));
  adw_dialog_present (dialog, GTK_WIDGET (self));
}

static void on_game_ended (AtomixGame *game, guint score, AtomixWindow *self)
{
  AtomixApplication *app = get_application (self);

  /* the window may have left the application when it closes */
  if (score > 0 && app != NULL)
    atomix_application_add_score (app, score);
}

static void on_time_up (AtomixGame *game, AtomixWindow *self)
{
  adw_toast_overlay_add_toast (self->toast_overlay,
                               adw_toast_new (_("Time is up: this level earns no points")));
}

/* ===============================================================

             Fullscreen

-------------------------------------------------------------- */

/* keeps the action in step when the window leaves or enters fullscreen
 * some other way, for example through the window manager */
static void on_fullscreened_changed (AtomixWindow *self)
{
  GAction *action = g_action_map_lookup_action (G_ACTION_MAP (self), "Fullscreen");
  gboolean fullscreened = gtk_window_is_fullscreen (GTK_WINDOW (self));

  g_simple_action_set_state (G_SIMPLE_ACTION (action), g_variant_new_boolean (fullscreened));

  /* in fullscreen the header bar hides, and shows when the pointer
   * reaches the top of the screen; the content keeps its size meanwhile */
  adw_toolbar_view_set_extend_content_to_top_edge (self->toolbar_view, fullscreened);
  /* over the content, the header bar needs a background of its own */
  adw_toolbar_view_set_top_bar_style (self->toolbar_view,
                                      fullscreened ? ADW_TOOLBAR_RAISED : ADW_TOOLBAR_FLAT);
  adw_toolbar_view_set_reveal_top_bars (self->toolbar_view, !fullscreened);
}

static void on_pointer_motion (GtkEventControllerMotion *controller,
                               gdouble x, gdouble y, AtomixWindow *self)
{
  gboolean revealed;

  if (!gtk_window_is_fullscreen (GTK_WINDOW (self)))
    return;

  revealed = adw_toolbar_view_get_reveal_top_bars (self->toolbar_view);

  if (!revealed && y <= HEADER_REVEAL_HEIGHT)
    adw_toolbar_view_set_reveal_top_bars (self->toolbar_view, TRUE);
  else if (revealed && y > gtk_widget_get_height (self->headerbar) &&
           !gtk_menu_button_get_active (GTK_MENU_BUTTON (self->menu_button)))
    adw_toolbar_view_set_reveal_top_bars (self->toolbar_view, FALSE);
}

/* the main menu needs the header bar, for example when it is opened with F10 */
static void on_menu_active_changed (AtomixWindow *self)
{
  if (gtk_menu_button_get_active (GTK_MENU_BUTTON (self->menu_button)))
    adw_toolbar_view_set_reveal_top_bars (self->toolbar_view, TRUE);
}

/* ===============================================================

             Window

-------------------------------------------------------------- */

/* the window opens next time with the size it has now */
static void save_window_state (AtomixWindow *self)
{
  gint width, height;

  /* the default size is the size the window has when it is neither
   * maximized nor fullscreen */
  gtk_window_get_default_size (GTK_WINDOW (self), &width, &height);
  if (width > 0 && height > 0)
    {
      g_settings_set_int (self->settings, "window-width", width);
      g_settings_set_int (self->settings, "window-height", height);
    }
  g_settings_set_boolean (self->settings, "window-maximized",
                          gtk_window_is_maximized (GTK_WINDOW (self)));
}

static void restore_window_state (AtomixWindow *self)
{
  gtk_window_set_default_size (GTK_WINDOW (self),
                               g_settings_get_int (self->settings, "window-width"),
                               g_settings_get_int (self->settings, "window-height"));
  if (g_settings_get_boolean (self->settings, "window-maximized"))
    gtk_window_maximize (GTK_WINDOW (self));
}

static gboolean atomix_window_close_request (GtkWindow *window)
{
  AtomixWindow *self = ATOMIX_WINDOW (window);

  save_window_state (self);

  /* a scored game is not ended: it can be continued next time */
  atomix_game_save (self->game);

  /* the game ends with the window */
  g_clear_object (&self->game);

  return GTK_WINDOW_CLASS (atomix_window_parent_class)->close_request (window);
}

void atomix_window_set_theme (AtomixWindow *self, Theme *theme)
{
  g_return_if_fail (ATOMIX_IS_WINDOW (self));

  if (self->game != NULL)
    atomix_game_set_theme (self->game, theme);
}

AtomixGame *atomix_window_get_game (AtomixWindow *self)
{
  g_return_val_if_fail (ATOMIX_IS_WINDOW (self), NULL);

  return self->game;
}

static void atomix_window_dispose (GObject *object)
{
  AtomixWindow *self = ATOMIX_WINDOW (object);

  g_clear_object (&self->game);
  g_clear_object (&self->settings);

  gtk_widget_dispose_template (GTK_WIDGET (self), ATOMIX_TYPE_WINDOW);

  G_OBJECT_CLASS (atomix_window_parent_class)->dispose (object);
}

static void atomix_window_class_init (AtomixWindowClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);
  GtkWindowClass *window_class = GTK_WINDOW_CLASS (klass);

  object_class->dispose = atomix_window_dispose;
  window_class->close_request = atomix_window_close_request;

  g_type_ensure (ATOMIX_TYPE_SCALE_BIN);
  g_type_ensure (TYPE_CLOCK);

  gtk_widget_class_set_template_from_resource (widget_class, RESOURCE_PATH "/ui/window.ui");
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, toolbar_view);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, headerbar);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, game_button);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, continue_button);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, pause_button);
  gtk_widget_class_bind_template_child_full (widget_class, "primary-menu-button", FALSE,
                                             G_STRUCT_OFFSET (AtomixWindow, menu_button));
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, toast_overlay);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, game_fixed);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, paused_label);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, stats_stack);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, idle_label);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, level_value);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, molecule_value);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, formula_value);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, score_value);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, clock);
  gtk_widget_class_bind_template_child (widget_class, AtomixWindow, preview_fixed);
}

static void atomix_window_init (AtomixWindow *self)
{
  GtkEventController *motion;

  gtk_widget_init_template (GTK_WIDGET (self));

  g_action_map_add_action_entries (G_ACTION_MAP (self), win_entries,
                                   G_N_ELEMENTS (win_entries), self);

  g_signal_connect (self, "notify::fullscreened", G_CALLBACK (on_fullscreened_changed), NULL);
  g_signal_connect_swapped (self->menu_button, "notify::active",
                            G_CALLBACK (on_menu_active_changed), self);

  motion = gtk_event_controller_motion_new ();
  gtk_event_controller_set_propagation_phase (motion, GTK_PHASE_CAPTURE);
  g_signal_connect (motion, "motion", G_CALLBACK (on_pointer_motion), self);
  gtk_widget_add_controller (GTK_WIDGET (self), motion);
}

/* the game is set up once the window belongs to the application, whose
 * levels, theme and settings it uses */
static void setup_game (AtomixWindow *self, AtomixApplication *app)
{
  self->settings = g_object_ref (atomix_application_get_settings (app));
  restore_window_state (self);

  self->game = atomix_game_new (atomix_application_get_level_manager (app),
                                atomix_application_get_theme (app),
                                self->settings,
                                GTK_FIXED (self->game_fixed), GTK_FIXED (self->preview_fixed),
                                CLOCK (self->clock));
  g_signal_connect (self->game, "changed", G_CALLBACK (on_game_changed), self);
  g_signal_connect (self->game, "level-finished", G_CALLBACK (on_level_finished), self);
  g_signal_connect (self->game, "all-levels-finished", G_CALLBACK (on_all_levels_finished), self);
  g_signal_connect (self->game, "game-ended", G_CALLBACK (on_game_ended), self);
  g_signal_connect (self->game, "time-up", G_CALLBACK (on_time_up), self);

  update_actions (self);
  update_statistics (self);
  focus_board (self);
}

AtomixWindow *atomix_window_new (AtomixApplication *application)
{
  AtomixWindow *self;

  g_return_val_if_fail (ATOMIX_IS_APPLICATION (application), NULL);

  self = g_object_new (ATOMIX_TYPE_WINDOW, "application", application, NULL);
  setup_game (self, application);

  return self;
}
