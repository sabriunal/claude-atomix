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

#include "config.h"

#include "board-gtk.h"
#include "playfield.h"
#include "main.h"
#include "goal.h"
#include "level.h"
#include "goal-view.h"
#include "clock.h"
#include "scale-bin.h"
#include <libgnome-games-support.h>

AtomixApp *app;

/* the time a level may take to earn points, in seconds */
#define LEVEL_TIME_LIMIT 300

typedef enum
  {
    GAME_ACTION_NEW,
    GAME_ACTION_END,
    GAME_ACTION_PAUSE,
    GAME_ACTION_CONTINUE,
    GAME_ACTION_UNDO,
    GAME_ACTION_FINISHED,
    GAME_ACTION_RESTART,
  } GameAction;

static void controller_handle_action (GameAction action);
static void set_game_not_running_state (void);
static gboolean set_next_level (void);
static void setup_level (void);
static void start_level (guint index);
static gboolean load_level_at (guint index);
static void save_progress (void);
static void clear_progress (void);
static gint get_saved_level (void);
static void level_cleanup_view (void);
static void atomix_exit (void);
static void game_init (void);
static void game_level_finished (void);
static void wait_for_scores (void);
static void update_statistics (void);
static void view_congratulations (guint final_score);
static guint calculate_score (void);
static void show_level_finished (const gchar *level_name, guint points);

/* ===============================================================
      
             Menu callback  functions 

-------------------------------------------------------------- */
static void verb_GameNew_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  controller_handle_action (GAME_ACTION_NEW);
}

/* continues the saved game at the level where it was left */
static void verb_GameResume_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  gint index = get_saved_level ();

  if (app->state != GAME_STATE_NOT_RUNNING || index < 0)
    return;

  if (!load_level_at (index))
    {
      clear_progress ();
      update_menu_item_state ();
      return;
    }

  app->score = g_settings_get_uint (app->settings, "saved-score");
  app->practice = FALSE;
  setup_level ();
  app->state = GAME_STATE_RUNNING_UNMOVED;

  /* continue the level where it was left */
  {
    g_autoptr (GVariant) moves = g_settings_get_value (app->settings, "saved-moves");

    if (!atomix_board_restore_moves (app->board, moves))
      g_warning ("Some moves of the saved game could not be made again");
    clock_add_time (CLOCK (app->clock), g_settings_get_int (app->settings, "saved-time"));
    app->state = atomix_board_can_undo (app->board) ? GAME_STATE_RUNNING
                                                    : GAME_STATE_RUNNING_UNMOVED;
  }

  update_menu_item_state ();
  update_statistics ();
  gtk_widget_grab_focus (GTK_WIDGET (app->fi_matrix));
}

static void verb_GameEnd_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  controller_handle_action (GAME_ACTION_END);
}

static void on_level_row_activated (AdwActionRow *row, gpointer data)
{
  guint index = GPOINTER_TO_UINT (g_object_get_data (G_OBJECT (row), "level-index"));

  adw_dialog_close (ADW_DIALOG (data));
  start_level (index);
}

/* whether the level has been finished at least once */
static gboolean is_level_finished (Level *level)
{
  g_auto (GStrv) finished = g_settings_get_strv (app->settings, "finished-levels");

  return g_strv_contains ((const gchar * const *) finished, level_get_name (level));
}

static void mark_level_finished (Level *level)
{
  g_auto (GStrv) finished = NULL;
  g_autoptr (GStrvBuilder) builder = NULL;

  if (is_level_finished (level))
    return;

  finished = g_settings_get_strv (app->settings, "finished-levels");
  builder = g_strv_builder_new ();
  g_strv_builder_addv (builder, (const gchar **) finished);
  g_strv_builder_add (builder, level_get_name (level));
  g_strfreev (finished);
  finished = g_strv_builder_end (builder);

  g_settings_set_strv (app->settings, "finished-levels", (const gchar * const *) finished);
}

static void verb_LevelSelect_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  AdwDialog *dialog;
  GtkWidget *toolbar, *page, *group;
  GtkWidget *focus_row = NULL;
  guint n_levels, n_finished = 0, i;
  gint current = -1;
  gchar *description;

  if (app->level != NULL)
    current = level_manager_get_level_index (app->lm, app->level);

  dialog = adw_dialog_new ();
  adw_dialog_set_title (dialog, _("Select Level"));
  adw_dialog_set_content_width (dialog, 360);
  adw_dialog_set_content_height (dialog, 560);

  page = adw_preferences_page_new ();
  group = adw_preferences_group_new ();
  adw_preferences_page_add (ADW_PREFERENCES_PAGE (page), ADW_PREFERENCES_GROUP (group));

  n_levels = level_manager_get_n_levels (app->lm);
  for (i = 0; i < n_levels; i++)
    {
      Level *level = level_manager_get_level (app->lm, i);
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

      if (is_level_finished (level))
        {
          GtkWidget *check = gtk_image_new_from_icon_name ("object-select-symbolic");

          gtk_widget_add_css_class (check, "success");
          gtk_widget_set_tooltip_text (check, _("Finished"));
          gtk_accessible_update_property (GTK_ACCESSIBLE (check),
                                          GTK_ACCESSIBLE_PROPERTY_LABEL, _("Finished"), -1);
          adw_action_row_add_suffix (ADW_ACTION_ROW (row), check);
          n_finished++;
        }

      if ((gint) i == current)
        {
          GtkWidget *playing = gtk_image_new_from_icon_name ("media-playback-start-symbolic");

          gtk_widget_set_tooltip_text (playing, _("Being played"));
          gtk_accessible_update_property (GTK_ACCESSIBLE (playing),
                                          GTK_ACCESSIBLE_PROPERTY_LABEL, _("Being played"), -1);
          adw_action_row_add_suffix (ADW_ACTION_ROW (row), playing);
          focus_row = row;
        }

      g_object_set_data (G_OBJECT (row), "level-index", GUINT_TO_POINTER (i));
      g_signal_connect (row, "activated", G_CALLBACK (on_level_row_activated), dialog);
      adw_preferences_group_add (ADW_PREFERENCES_GROUP (group), row);

      g_object_unref (level);
    }

  /* Translators: in the Select Level dialog; %u are numbers of levels */
  description = g_strdup_printf (ngettext ("%u of %u level finished.", "%u of %u levels finished.", n_levels),
                                 n_finished, n_levels);
  if (app->state != GAME_STATE_NOT_RUNNING && !app->practice)
    {
      gchar *text = g_strconcat (description, " ",
                                 _("A level chosen here is played for practice and earns no points. "
                                   "The current game ends, and its score is kept."), NULL);
      g_free (description);
      description = text;
    }
  else
    {
      gchar *text = g_strconcat (description, " ",
                                 _("A level chosen here is played for practice and earns no points."), NULL);
      g_free (description);
      description = text;
    }
  adw_preferences_group_set_description (ADW_PREFERENCES_GROUP (group), description);
  g_free (description);

  toolbar = adw_toolbar_view_new ();
  adw_toolbar_view_add_top_bar (ADW_TOOLBAR_VIEW (toolbar), adw_header_bar_new ());
  adw_toolbar_view_set_content (ADW_TOOLBAR_VIEW (toolbar), page);
  adw_dialog_set_child (dialog, toolbar);

  if (focus_row != NULL)
    adw_dialog_set_focus (dialog, focus_row);

  adw_dialog_present (dialog, app->mainwin);
}

static void verb_GameReset_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  controller_handle_action (GAME_ACTION_RESTART);
}

static void verb_GamePause_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  if (app->state != GAME_STATE_PAUSED) {
    controller_handle_action (GAME_ACTION_PAUSE);
  } else {
    controller_handle_action (GAME_ACTION_CONTINUE);
  }
}

static void verb_GameUndo_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  controller_handle_action (GAME_ACTION_UNDO);
}

static void verb_GameRedo_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  /* undone moves can be made again while the level is played */
  if (app->state == GAME_STATE_RUNNING || app->state == GAME_STATE_RUNNING_UNMOVED)
    atomix_board_redo_move (app->board);
}

static void verb_Fullscreen_cb (GSimpleAction *action, GVariant *state, gpointer data)
{
  if (g_variant_get_boolean (state))
    gtk_window_fullscreen (GTK_WINDOW (app->mainwin));
  else
    gtk_window_unfullscreen (GTK_WINDOW (app->mainwin));
}

/* keeps the action in step when the window leaves or enters fullscreen
 * some other way, for example through the window manager */
static void on_fullscreened_changed (GObject *window, GParamSpec *pspec, gpointer data)
{
  GAction *action = g_action_map_lookup_action (G_ACTION_MAP (window), "Fullscreen");
  gboolean fullscreened = gtk_window_is_fullscreen (GTK_WINDOW (window));

  g_simple_action_set_state (G_SIMPLE_ACTION (action), g_variant_new_boolean (fullscreened));

  /* in fullscreen the header bar hides, and shows when the pointer
   * reaches the top of the screen; the content keeps its size meanwhile */
  adw_toolbar_view_set_extend_content_to_top_edge (app->toolbar_view, fullscreened);
  /* over the content, the header bar needs a background of its own */
  adw_toolbar_view_set_top_bar_style (app->toolbar_view,
                                      fullscreened ? ADW_TOOLBAR_RAISED : ADW_TOOLBAR_FLAT);
  adw_toolbar_view_set_reveal_top_bars (app->toolbar_view, !fullscreened);
}

/* the height at the top of the screen that shows the header bar */
#define HEADER_REVEAL_HEIGHT 6

static void on_pointer_motion (GtkEventControllerMotion *controller,
                               gdouble x, gdouble y, gpointer data)
{
  gboolean revealed;

  if (!gtk_window_is_fullscreen (GTK_WINDOW (app->mainwin)))
    return;

  revealed = adw_toolbar_view_get_reveal_top_bars (app->toolbar_view);

  if (!revealed && y <= HEADER_REVEAL_HEIGHT)
    adw_toolbar_view_set_reveal_top_bars (app->toolbar_view, TRUE);
  else if (revealed && y > gtk_widget_get_height (app->headerbar) &&
           !gtk_menu_button_get_active (GTK_MENU_BUTTON (app->menu_button)))
    adw_toolbar_view_set_reveal_top_bars (app->toolbar_view, FALSE);
}

/* the main menu needs the header bar, for example when it is opened with F10 */
static void on_menu_active_changed (GObject *button, GParamSpec *pspec, gpointer data)
{
  if (gtk_menu_button_get_active (GTK_MENU_BUTTON (button)))
    adw_toolbar_view_set_reveal_top_bars (app->toolbar_view, TRUE);
}

static void verb_GameExit_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  AdwDialog *dialog;

  if (app == NULL)
    return;

  /* closing the window would only close the dialog on top of it, like
   * the scores shown at the end of a game: quitting closes both */
  while ((dialog = adw_application_window_get_visible_dialog (ADW_APPLICATION_WINDOW (app->mainwin))) != NULL)
    {
      adw_dialog_force_close (dialog);

      /* a dialog that does not close would make this loop endless */
      if (adw_application_window_get_visible_dialog (ADW_APPLICATION_WINDOW (app->mainwin)) == dialog)
        break;
    }

  gtk_window_close (GTK_WINDOW (app->mainwin));
}

static void verb_GameScores_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  games_scores_context_present_dialog (app->high_scores);
}

static void verb_HelpAbout_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  const char *authors[] =
    {
      "Guilherme de S. Pastore <gpastore@gnome.org>",
      "Jens Finke <jens@triq.net>",
      "Robert Roth <robert.roth.off@gmail.com>",
      "Sabri Ünal",
      NULL
    };

  const char *artists[] =
    {
      "Jakub Steiner <jimmac@ximian.com>",
      NULL
    };


  AdwDialog *about = adw_about_dialog_new ();

  adw_about_dialog_set_application_name (ADW_ABOUT_DIALOG (about), _("Atomix"));
  adw_about_dialog_set_application_icon (ADW_ABOUT_DIALOG (about), APP_ID);
  adw_about_dialog_set_developer_name (ADW_ABOUT_DIALOG (about), "Sabri Ünal");
  adw_about_dialog_set_version (ADW_ABOUT_DIALOG (about), VERSION);
  adw_about_dialog_set_comments (ADW_ABOUT_DIALOG (about), _("A puzzle game about atoms and molecules"));
  adw_about_dialog_set_website (ADW_ABOUT_DIALOG (about), PACKAGE_URL);
  adw_about_dialog_set_issue_url (ADW_ABOUT_DIALOG (about), PACKAGE_URL "/issues");
  adw_about_dialog_set_license_type (ADW_ABOUT_DIALOG (about), GTK_LICENSE_GPL_2_0);
  adw_about_dialog_set_copyright (ADW_ABOUT_DIALOG (about),
                                  "© 1999–2005 Jens Finke, Guilherme de S. Pastore\n"
                                  "© 2026 Sabri Ünal");
  adw_about_dialog_set_developers (ADW_ABOUT_DIALOG (about), authors);
  adw_about_dialog_set_artists (ADW_ABOUT_DIALOG (about), artists);
  adw_about_dialog_set_translator_credits (ADW_ABOUT_DIALOG (about), _("translator-credits"));
  adw_dialog_present (about, app->mainwin);
}

/* the window opens next time with the size it has now */
static void save_window_state (GtkWindow *window)
{
  gint width, height;

  /* the default size is the size the window has when it is neither
   * maximized nor fullscreen */
  gtk_window_get_default_size (window, &width, &height);
  if (width > 0 && height > 0)
    {
      g_settings_set_int (app->settings, "window-width", width);
      g_settings_set_int (app->settings, "window-height", height);
    }
  g_settings_set_boolean (app->settings, "window-maximized",
                          gtk_window_is_maximized (window));
}

static void restore_window_state (GtkWindow *window)
{
  gtk_window_set_default_size (window,
                               g_settings_get_int (app->settings, "window-width"),
                               g_settings_get_int (app->settings, "window-height"));
  if (g_settings_get_boolean (app->settings, "window-maximized"))
    gtk_window_maximize (window);
}

static gboolean on_close_request (GtkWindow *window, gpointer user_data)
{
  save_window_state (window);

  /* a scored game is not ended: it can be continued next time */
  if (app->state != GAME_STATE_NOT_RUNNING && !app->practice)
    save_progress ();

  atomix_exit ();
  wait_for_scores ();
  return FALSE;
}

/* ===============================================================
      
             Game steering functions

-------------------------------------------------------------- */

static void controller_handle_action (GameAction action)
{
  switch (app->state)
    {
    case GAME_STATE_NOT_RUNNING:
      if (action == GAME_ACTION_NEW && set_next_level ())
	      {
	        /* a new game takes the place of the saved one */
	        clear_progress ();
	        app->level_no = 1;
	        app->score = 0;
	        setup_level ();
	        app->state = GAME_STATE_RUNNING_UNMOVED;
	      }
      break;

    case GAME_STATE_RUNNING_UNMOVED:
    case GAME_STATE_RUNNING:
      switch (action)
	    {
	      case GAME_ACTION_END:
	        level_cleanup_view ();
	        set_game_not_running_state ();
	        break;

	      case GAME_ACTION_PAUSE:
	        clock_stop (CLOCK (app->clock));
	        atomix_board_hide (app->board);
	        gtk_widget_set_visible (app->paused_label, TRUE);
	        app->state = GAME_STATE_PAUSED;
	        break;

	      case GAME_ACTION_FINISHED:
	        {
	          guint points = calculate_score ();

	          mark_level_finished (app->level);

	          if (level_manager_is_last_level (app->lm, app->level))
	            {
	              guint final_score = app->score;
	              gboolean practice = app->practice;
	              gchar *name = g_strdup (_(level_get_name (app->level)));

	              level_cleanup_view ();
	              set_game_not_running_state ();
	              if (practice)
	                show_level_finished (name, points);
	              else
	                view_congratulations (final_score);
	              g_free (name);
	            }
	          else
	            {
	              gchar *name = g_strdup (_(level_get_name (app->level)));

	              level_cleanup_view ();
	              set_next_level ();
	              setup_level ();
	              app->state = GAME_STATE_RUNNING_UNMOVED;
	              save_progress ();
	              show_level_finished (name, points);
	              g_free (name);
	            }
	        }
	        break;

	      case GAME_ACTION_RESTART:
	        g_assert (app->state != GAME_STATE_RUNNING_UNMOVED);

	        level_cleanup_view ();
	        setup_level ();
	        app->state = GAME_STATE_RUNNING_UNMOVED;
	        break;

	      case GAME_ACTION_UNDO:
	        g_assert (app->state != GAME_STATE_RUNNING_UNMOVED);

	        atomix_board_undo_move (app->board);
	        break;

	      case GAME_ACTION_NEW:
	      case GAME_ACTION_CONTINUE:
	      default:
	        break;
	    }
      break;

    case GAME_STATE_PAUSED:
      if (action == GAME_ACTION_CONTINUE)
	      {
	        clock_resume (CLOCK(app->clock));
	        gtk_widget_set_visible (app->paused_label, FALSE);
	        atomix_board_show (app->board);
	        app->state = atomix_board_can_undo (app->board) ? GAME_STATE_RUNNING
	                                                        : GAME_STATE_RUNNING_UNMOVED;
	      }
      else if (action == GAME_ACTION_END)
	      {
	        gtk_widget_set_visible (app->paused_label, FALSE);
	        level_cleanup_view ();
	        set_game_not_running_state ();
	      }
      break;
    default:
      g_assert_not_reached ();
  }

  update_menu_item_state ();
  update_statistics ();
  gtk_widget_grab_focus (GTK_WIDGET (app->fi_matrix));
}

/* how long the application waits for the scores to be written when it
 * closes, so that it does not hang if writing never ends */
#define SCORE_WRITE_TIMEOUT 5	/* seconds */

/* The application keeps running, even without a window, while a score is
 * written: otherwise closing it right after a game would lose the score. */
static void hold_for_score (void)
{
  app->pending_scores++;
  g_application_hold (app->app_instance);
}

static void release_for_scores (guint n_scores)
{
  n_scores = MIN (n_scores, app->pending_scores);
  app->pending_scores -= n_scores;

  for (; n_scores > 0; n_scores--)
    g_application_release (app->app_instance);

  if (app->pending_scores == 0 && app->score_timeout_id != 0)
    {
      g_source_remove (app->score_timeout_id);
      app->score_timeout_id = 0;
    }
}

static gboolean on_score_write_timeout (gpointer data)
{
  app->score_timeout_id = 0;

  g_warning ("Writing the scores did not finish in %d seconds; quitting without them",
             SCORE_WRITE_TIMEOUT);
  release_for_scores (app->pending_scores);

  return G_SOURCE_REMOVE;
}

/* called when the window closes: from now on, the scores have a limited
 * time to be written */
static void wait_for_scores (void)
{
  if (app->pending_scores > 0 && app->score_timeout_id == 0)
    app->score_timeout_id = g_timeout_add_seconds (SCORE_WRITE_TIMEOUT,
                                                   on_score_write_timeout, NULL);
}

static void
add_score_cb (GObject *source_object, GAsyncResult *res, gpointer user_data)
{
  GamesScoresContext *context = GAMES_SCORES_CONTEXT (source_object);
  GError *error = NULL;

  games_scores_context_add_score_finish (context, res, &error);
  if (error != NULL) {
    g_warning ("Failed to add score: %s", error->message);
    g_error_free (error);
  }

  release_for_scores (1);
}

/* ===============================================================

             Saved game

-------------------------------------------------------------- */

/* the level the saved game continues at, or -1 */
static gint get_saved_level (void)
{
  gint index = g_settings_get_int (app->settings, "saved-level");

  if (index >= (gint) level_manager_get_n_levels (app->lm))
    return -1;

  return index;
}

/* saves the scored game being played, to be continued later where it
 * was left: the level, the moves made on it and the time spent on it */
static void save_progress (void)
{
  gint index;

  if (app->level == NULL || app->practice)
    return;

  index = level_manager_get_level_index (app->lm, app->level);
  if (index < 0)
    return;

  g_settings_set_int (app->settings, "saved-level", index);
  g_settings_set_uint (app->settings, "saved-score", app->score);
  g_settings_set_value (app->settings, "saved-moves", atomix_board_save_moves (app->board));
  g_settings_set_int (app->settings, "saved-time", clock_get_elapsed (CLOCK (app->clock)));
}

static void clear_progress (void)
{
  g_settings_set_int (app->settings, "saved-level", -1);
  g_settings_set_uint (app->settings, "saved-score", 0);
  g_settings_reset (app->settings, "saved-moves");
  g_settings_reset (app->settings, "saved-time");
}


static void set_game_not_running_state (void)
{
  atomix_board_show_logo (app->board, TRUE);

  if (app->level)
    g_object_unref (app->level);

  if (app->goal)
    g_object_unref (app->goal);

  /* a scored game has ended: it can no longer be continued */
  if (!app->practice)
    clear_progress ();

  if (!app->practice && app->state != GAME_STATE_NOT_RUNNING)
    {
      app->last_score = app->score;
      app->has_last_score = TRUE;
    }

  if (app->score > 0 && !app->practice && app->high_scores != NULL) {
    hold_for_score ();
    games_scores_context_add_score (app->high_scores,
                                    app->score,
                                    app->current_category,
                                    NULL,
                                    add_score_cb,
                                    NULL);
  }

  app->level = NULL;
  app->goal = NULL;
  app->score = 0;
  app->practice = FALSE;
  app->celebrating = FALSE;
  app->state = GAME_STATE_NOT_RUNNING;
}

static gboolean set_next_level (void)
{
  Level *next_level;
  PlayField *goal_pf;

  next_level = level_manager_get_next_level (app->lm, app->level);

  if (app->level)
    {
      g_object_unref (app->level);
    }
  app->level = NULL;

  if (app->goal)
    {
      g_object_unref (app->goal);
    }
  app->goal = NULL;

  if (next_level == NULL)
    {
      return FALSE;
    }

  app->level = next_level;
  app->level_no++;
  goal_pf = level_get_goal (app->level);
  app->goal = goal_new (goal_pf);

  g_object_unref (goal_pf);

  return TRUE;
}

static void setup_level (void)
{
  PlayField *env_pf;
  PlayField *sce_pf;

  g_return_if_fail (app != NULL);

  app->celebrating = FALSE;

  if (app->level == NULL)
    return;

  g_return_if_fail (app->goal != NULL);

  /* init board */
  env_pf = level_get_environment (app->level);
  sce_pf = level_get_scenario (app->level);
  atomix_board_show_logo (app->board, FALSE);
  atomix_board_init_level (app->board, env_pf, sce_pf, app->goal);

  /* init goal */
  goal_view_render (app->goal_view, app->goal);

  /* init clock: only a scored game has a time limit */
  clock_set_limit (CLOCK (app->clock), app->practice ? 0 : LEVEL_TIME_LIMIT);
  gtk_widget_set_tooltip_text (app->clock,
                               app->practice ? NULL
                                             : _("Finish the level within five minutes to earn points"));
  clock_reset (CLOCK(app->clock));
  clock_start (CLOCK(app->clock));

  g_object_unref (env_pf);
  g_object_unref (sce_pf);
}

/* Starts a practice game at the given position of the level sequence.
 * A practice game earns no points, so that choosing levels cannot be used
 * to collect a high score. A scored game being played ends first, as with
 * End Game, and its score is kept. */
static void start_level (guint index)
{
  if (app->state == GAME_STATE_PAUSED)
    return;

  if (app->state != GAME_STATE_NOT_RUNNING)
    {
      level_cleanup_view ();
      if (!app->practice)
        set_game_not_running_state ();
    }

  if (!load_level_at (index))
    {
      set_game_not_running_state ();
      update_menu_item_state ();
      update_statistics ();
      return;
    }

  app->score = 0;
  app->practice = TRUE;

  setup_level ();
  app->state = GAME_STATE_RUNNING_UNMOVED;

  update_menu_item_state ();
  update_statistics ();
  gtk_widget_grab_focus (GTK_WIDGET (app->fi_matrix));
}

/* makes the level at the given position of the level sequence the
 * current one */
static gboolean load_level_at (guint index)
{
  Level *level;
  PlayField *goal_pf;

  level = level_manager_get_level (app->lm, index);
  if (level == NULL)
    return FALSE;

  g_clear_object (&app->level);
  g_clear_object (&app->goal);

  app->level = level;
  app->level_no = index + 1;
  goal_pf = level_get_goal (app->level);
  app->goal = goal_new (goal_pf);
  g_object_unref (goal_pf);

  return TRUE;
}

static void level_cleanup_view (void)
{
  atomix_board_clear (app->board);
  goal_view_clear (app->goal_view);

  clock_stop (CLOCK(app->clock));
}

static void atomix_exit (void)
{
  g_return_if_fail (app != NULL);

  clock_stop (CLOCK (app->clock));
  g_clear_object (&app->board);
  g_clear_pointer (&app->goal_view, goal_view_free);

  g_clear_object (&app->level);
  g_clear_object (&app->goal);
  g_clear_object (&app->lm);
  g_clear_object (&app->theme);
  g_clear_object (&app->tm);

  /* make sure the saved game is written before the application exits */
  g_settings_sync ();
}

/* the theme that suits the style of the application: light or dark, and
 * with high contrast or not */
static const gchar *get_theme_name (void)
{
  AdwStyleManager *style_manager = adw_style_manager_get_default ();
  gboolean dark = adw_style_manager_get_dark (style_manager);

  if (adw_style_manager_get_high_contrast (style_manager))
    return dark ? "default-hc-dark" : "default-hc";

  return dark ? "default-dark" : "default";
}

static void on_style_changed (AdwStyleManager *style_manager, GParamSpec *pspec, gpointer data)
{
  Theme *theme;

  if (app == NULL || app->tm == NULL)
    return;

  theme = theme_manager_get_theme (app->tm, get_theme_name ());
  if (theme == NULL)
    return;

  g_clear_object (&app->theme);
  app->theme = theme;

  atomix_board_set_theme (app->board, app->theme);
  goal_view_set_theme (app->goal_view, app->theme);
}

/* the time stops when the molecule is built, while its atoms are
 * celebrated; meanwhile the level cannot be changed */
static void on_molecule_built (AtomixBoard *board, gpointer data)
{
  clock_stop (CLOCK (app->clock));
  app->celebrating = TRUE;
  update_menu_item_state ();
}

static void on_level_finished (AtomixBoard *board, gpointer data)
{
  app->celebrating = FALSE;
  game_level_finished ();
}

/* a move was made, undone or made again */
static void on_moves_changed (AtomixBoard *board, gpointer data)
{
  if (app->state != GAME_STATE_RUNNING && app->state != GAME_STATE_RUNNING_UNMOVED)
    return;

  app->state = atomix_board_can_undo (board) ? GAME_STATE_RUNNING
                                             : GAME_STATE_RUNNING_UNMOVED;
  update_menu_item_state ();
}

static void on_time_limit_reached (Clock *clock, gpointer data)
{
  if (app->state == GAME_STATE_NOT_RUNNING || app->practice)
    return;

  adw_toast_overlay_add_toast (app->toast_overlay,
                               adw_toast_new (_("Time is up: this level earns no points")));
}

static void game_init (void)
{
  g_return_if_fail (app != NULL);

  /* init theme manager */
  app->tm = theme_manager_new ();
  theme_manager_init_themes (app->tm);
  app->theme = theme_manager_get_theme (app->tm, get_theme_name ());
  if (app->theme == NULL)
    app->theme = theme_manager_get_theme (app->tm, "default");
  g_assert (app->theme != NULL);

  /* init level manager */
  app->lm = level_manager_new ();
  level_manager_init_levels (app->lm);

  /* init level statistics */
  app->level = NULL;
  app->level_no = 0;
  app->score = 0;
  clock_reset (CLOCK(app->clock));

  /* init the board */
  app->board = atomix_board_new (app->theme, GTK_FIXED (app->fi_matrix));
  g_signal_connect (app->board, "moves-changed", G_CALLBACK (on_moves_changed), NULL);
  g_signal_connect (app->board, "molecule-built", G_CALLBACK (on_molecule_built), NULL);
  g_signal_connect (app->board, "level-finished", G_CALLBACK (on_level_finished), NULL);

  /* init goal */
  app->goal_view = goal_view_new (app->theme, GTK_FIXED (app->fi_goal));

  g_signal_connect (app->clock, "limit-reached",
                    G_CALLBACK (on_time_limit_reached), NULL);

  /* follow the light or dark style, and the high contrast setting */
  g_signal_connect (adw_style_manager_get_default (), "notify::dark",
                    G_CALLBACK (on_style_changed), NULL);
  g_signal_connect (adw_style_manager_get_default (), "notify::high-contrast",
                    G_CALLBACK (on_style_changed), NULL);

  /* update user visible information */
  app->state = GAME_STATE_NOT_RUNNING;
  update_menu_item_state ();
  update_statistics ();

  gtk_widget_grab_focus (GTK_WIDGET (app->fi_matrix));
}

static void game_level_finished (void)
{
  controller_handle_action (GAME_ACTION_FINISHED);
}

/* Adds the points for the level just finished to the score and returns
 * them: one point for every second left of the five minutes a level
 * may take. */
static guint calculate_score (void)
{
  gint seconds = clock_get_elapsed (CLOCK (app->clock));
  guint points = (guint) MAX (LEVEL_TIME_LIMIT - seconds, 0);

  app->last_level_seconds = seconds;
  if (app->practice)
    return 0;

  app->score += points;

  return points;
}

/* tells the player how the level went, while the next one starts */
static void show_level_finished (const gchar *level_name, guint points)
{
  gint seconds = app->last_level_seconds;
  gchar *time;
  gchar *title;
  AdwToast *toast;

  time = g_strdup_printf ("%d:%02d", seconds / 60, seconds % 60);
  if (app->practice)
    /* Translators: shown when a practice level is finished: the molecule's
     * name and the time it took (minutes:seconds) */
    title = g_strdup_printf (_("%s built in %s"), level_name, time);
  else
    /* Translators: shown when a level is finished: the molecule's name, the
     * time it took (minutes:seconds) and the points earned */
    title = g_strdup_printf (ngettext ("%s built in %s: %u point",
                                       "%s built in %s: %u points", points),
                             level_name, time, points);

  toast = adw_toast_new (title);
  adw_toast_set_timeout (toast, 3);
  adw_toast_overlay_add_toast (app->toast_overlay, toast);

  g_free (title);
  g_free (time);
}

static void view_congratulations (guint final_score)
{
  AdwDialog *dlg;
  gchar *body;

  dlg = adw_alert_dialog_new (_("Congratulations! You have finished all Atomix levels."), NULL);
  body = g_strdup_printf (_("Your score is %u."), final_score);
  adw_alert_dialog_set_body (ADW_ALERT_DIALOG (dlg), body);
  g_free (body);
  adw_alert_dialog_add_response (ADW_ALERT_DIALOG (dlg), "close", _("_Close"));
  adw_dialog_present (dlg, app->mainwin);
}

/* ===============================================================
      
             UI update functions

-------------------------------------------------------------- */
static void update_statistics (void)
{
  gchar *str_buffer;

  g_return_if_fail (app != NULL);

  if (app->state == GAME_STATE_NOT_RUNNING)
    {
      GString *text = g_string_new (NULL);
      gint saved_level = get_saved_level ();

      /* instead of empty statistics, tell what can be done */
      if (app->has_last_score)
        {
          /* Translators: shown in the statistics while no game is played */
          g_string_append_printf (text, ngettext ("The last game ended with %u point.",
                                                  "The last game ended with %u points.",
                                                  app->last_score),
                                  app->last_score);
          g_string_append (text, "\n\n");
        }

      if (saved_level >= 0)
        {
          guint saved_score = g_settings_get_uint (app->settings, "saved-score");

          /* Translators: shown in the statistics while no game is played;
           * %d is a level number, %u a score */
          g_string_append_printf (text, ngettext ("A saved game continues at level %d with %u point.",
                                                  "A saved game continues at level %d with %u points.",
                                                  saved_score),
                                  saved_level + 1, saved_score);
        }
      else
        /* Translators: shown in the statistics while no game is played */
        g_string_append (text, _("Start a new game, or choose a level to practice."));

      gtk_label_set_text (GTK_LABEL (app->idle_label), text->str);
      g_string_free (text, TRUE);

      gtk_stack_set_visible_child_name (GTK_STACK (app->stats_stack), "idle");
      gtk_widget_set_visible (GTK_WIDGET (app->clock), FALSE);
    }
  else
    {
      gtk_stack_set_visible_child_name (GTK_STACK (app->stats_stack), "game");

      /* set level number */
      str_buffer = g_new0 (gchar, 10);
      g_snprintf (str_buffer, 10, "%i", app->level_no);
      gtk_label_set_text (GTK_LABEL (app->lb_level), str_buffer);

      /* set levelname */
      gtk_label_set_text (GTK_LABEL (app->lb_name),
			  _(level_get_name (app->level)));

      /* set the formula of the compound */
      gtk_label_set_markup (GTK_LABEL (app->lb_formula),
			    level_get_formula (app->level));

      /* set score */
      if (app->practice)
        /* Translators: shown as the score of a practice game, which earns
         * no points */
        gtk_label_set_text (GTK_LABEL (app->lb_score), _("Practice"));
      else
        {
          g_snprintf (str_buffer, 10, "%u", app->score);
          gtk_label_set_text (GTK_LABEL (app->lb_score), str_buffer);
        }

      /* show clock */
      gtk_widget_set_visible (GTK_WIDGET (app->clock), TRUE);

      g_free (str_buffer);
    }
}

typedef struct
{
  const gchar *cmd;
  gboolean enabled;
} CmdEnable;


static const GActionEntry app_entries[] =
  {
    { "GameAbout", verb_HelpAbout_cb, NULL, NULL, NULL},
    { "GameQuit", verb_GameExit_cb, NULL, NULL, NULL}
  };

static const GActionEntry win_entries[] =
  {
    { "GameNew", verb_GameNew_cb, NULL, NULL, NULL},
    { "GameResume", verb_GameResume_cb, NULL, NULL, NULL},
    { "GameEnd", verb_GameEnd_cb, NULL, NULL, NULL},
    { "LevelSelect", verb_LevelSelect_cb, NULL, NULL, NULL},
    { "LevelReset", verb_GameReset_cb, NULL, NULL, NULL},
    { "GameUndo", verb_GameUndo_cb, NULL, NULL, NULL},
    { "GameRedo", verb_GameRedo_cb, NULL, NULL, NULL},
    { "GamePause", verb_GamePause_cb, NULL, NULL, NULL},
    { "GameScores", verb_GameScores_cb, NULL, NULL, NULL},
    { "Fullscreen", NULL, NULL, "false", verb_Fullscreen_cb},
  };

static const CmdEnable not_running[] =
  {
    { "GameNew",      TRUE  },
    { "GameEnd",      FALSE },
    { "LevelSelect",  TRUE  },
    { "LevelReset",   FALSE },
    { "GameUndo",     FALSE },
    { "GamePause",    FALSE },
    { NULL, FALSE }
  };

static const CmdEnable running_unmoved[] =
  {
    { "GameNew",      FALSE },
    { "GameEnd",      TRUE  },
    { "LevelSelect",  TRUE  },
    { "LevelReset",   FALSE },
    { "GameUndo",     FALSE },
    { "GamePause",    TRUE  },
    { NULL, FALSE }
};

static const CmdEnable running[] =
  {
    { "GameNew",      FALSE },
    { "GameEnd",      TRUE  },
    { "LevelSelect",  TRUE  },
    { "LevelReset",   TRUE  },
    { "GameUndo",     TRUE  },
    { "GamePause",    TRUE  },
    { NULL, FALSE }
};

static const CmdEnable paused[] =
  {
    { "GameNew",      FALSE },
    { "GameEnd",      TRUE  },
    { "LevelSelect",  FALSE },
    { "LevelReset",   FALSE },
    { "GameUndo",     FALSE },
    { "GamePause",    TRUE  },
    { NULL, FALSE }
};

static const CmdEnable *state_sensitivity[] =
  {
    not_running, running_unmoved, running, paused
  };

void update_menu_item_state (void)
{
  gint i;
  const CmdEnable *cmd_list = state_sensitivity[app->state];
  GAction *action;

  /* atoms can be moved while a level is played, and not while paused */
  if (app->board != NULL)
    atomix_board_set_playable (app->board,
                               app->state == GAME_STATE_RUNNING ||
                               app->state == GAME_STATE_RUNNING_UNMOVED);

  for (i = 0; cmd_list[i].cmd != NULL; i++)
    {
      action = g_action_map_lookup_action (G_ACTION_MAP (app->mainwin), cmd_list[i].cmd);
      g_simple_action_set_enabled (G_SIMPLE_ACTION (action), cmd_list[i].enabled);
    }

  /* while the built molecule is celebrated, the level is over */
  if (app->celebrating)
    {
      const gchar *busy[] = { "GamePause", "GameUndo", "LevelReset", NULL };

      for (i = 0; busy[i] != NULL; i++)
        {
          action = g_action_map_lookup_action (G_ACTION_MAP (app->mainwin), busy[i]);
          g_simple_action_set_enabled (G_SIMPLE_ACTION (action), FALSE);
        }
    }

  /* undone moves can be made again while the level is played */
  action = g_action_map_lookup_action (G_ACTION_MAP (app->mainwin), "GameRedo");
  g_simple_action_set_enabled (G_SIMPLE_ACTION (action),
                               (app->state == GAME_STATE_RUNNING ||
                                app->state == GAME_STATE_RUNNING_UNMOVED) && !app->celebrating &&
                               app->board != NULL && atomix_board_can_redo (app->board));

  /* a saved game can be continued while no game is played */
  {
    gboolean can_resume = app->state == GAME_STATE_NOT_RUNNING && get_saved_level () >= 0;
    gchar *tooltip;

    action = g_action_map_lookup_action (G_ACTION_MAP (app->mainwin), "GameResume");
    g_simple_action_set_enabled (G_SIMPLE_ACTION (action), can_resume);

    if (app->continue_button != NULL)
      {
        gtk_widget_set_visible (app->continue_button, can_resume);
        if (can_resume)
          {
            /* Translators: tooltip of the Continue button: %d is the level
             * number the saved game continues at */
            tooltip = g_strdup_printf (_("Continue the saved game at level %d"),
                                       get_saved_level () + 1);
            gtk_widget_set_tooltip_text (app->continue_button, tooltip);
            g_free (tooltip);
          }
      }
  }

  /* the header bar button starts a game, or ends the one being played */
  if (app->game_button != NULL)
    {
      gboolean running = app->state != GAME_STATE_NOT_RUNNING;

      gtk_button_set_label (GTK_BUTTON (app->game_button),
                            running ? _("End Game") : _("New Game"));
      gtk_actionable_set_action_name (GTK_ACTIONABLE (app->game_button),
                                      running ? "win.GameEnd" : "win.GameNew");
    }

  if (app->pause_button != NULL)
    gtk_button_set_icon_name (GTK_BUTTON (app->pause_button),
                              app->state == GAME_STATE_PAUSED ? "media-playback-start-symbolic"
                                                              : "media-playback-pause-symbolic");
}

static GamesScoresCategory* get_scores_category(const gchar* category_key, void* user_data)
{
  return app->current_category;
}
/* ===============================================================
      
             GUI creation  functions 

-------------------------------------------------------------- */
static AtomixApp *create_gui (GApplication *app_instance)
{
  GtkBuilder *builder;
  GtkWidget *stats_grid;
  GtkWidget *time_label;

  app = g_new0 (AtomixApp, 1);
  app->level = NULL;
  app->app_instance = app_instance;

  g_type_ensure (ATOMIX_TYPE_SCALE_BIN);
  builder = gtk_builder_new_from_resource (RESOURCE_PATH "/ui/window.ui");

  app->mainwin = GTK_WIDGET (gtk_builder_get_object (builder, "mainwin"));
  gtk_window_set_application (GTK_WINDOW (app->mainwin), GTK_APPLICATION (app_instance));

  app->current_category = games_scores_category_new ("atomix", "");
  app->high_scores = games_scores_context_new ("claude-atomix", "Best scores",
                                               GTK_WINDOW (app->mainwin),
                                               get_scores_category, NULL,
                                               GAMES_SCORES_STYLE_POINTS_GREATER_IS_BETTER,
                                               APP_ID);

  g_signal_connect (app->mainwin, "close-request",
                    G_CALLBACK (on_close_request), NULL);

  /* create canvas widgets */
  app->fi_matrix = GTK_WIDGET (gtk_builder_get_object (builder, "game_fixed"));
  app->fi_goal = GTK_WIDGET (gtk_builder_get_object (builder, "preview_fixed"));
  app->game_button = GTK_WIDGET (gtk_builder_get_object (builder, "game_button"));
  app->pause_button = GTK_WIDGET (gtk_builder_get_object (builder, "pause_button"));
  app->continue_button = GTK_WIDGET (gtk_builder_get_object (builder, "continue_button"));
  app->settings = g_settings_new (APP_ID);
  app->stats_stack = GTK_WIDGET (gtk_builder_get_object (builder, "stats_stack"));
  app->idle_label = GTK_WIDGET (gtk_builder_get_object (builder, "idle_label"));
  restore_window_state (GTK_WINDOW (app->mainwin));
  app->paused_label = GTK_WIDGET (gtk_builder_get_object (builder, "paused_label"));
  app->toast_overlay = ADW_TOAST_OVERLAY (gtk_builder_get_object (builder, "toast_overlay"));
  app->toolbar_view = ADW_TOOLBAR_VIEW (gtk_builder_get_object (builder, "toolbar_view"));
  app->headerbar = GTK_WIDGET (gtk_builder_get_object (builder, "headerbar"));
  app->menu_button = GTK_WIDGET (gtk_builder_get_object (builder, "primary-menu-button"));

  stats_grid = GTK_WIDGET (gtk_builder_get_object (builder, "stats_grid"));
  time_label = GTK_WIDGET (gtk_builder_get_object (builder, "time_label"));
  app->clock = clock_new ();
  gtk_grid_attach_next_to (GTK_GRID (stats_grid), app->clock,
                           time_label, GTK_POS_RIGHT, 1, 1);

  app->lb_level = GTK_WIDGET (gtk_builder_get_object (builder, "level_value"));
  app->lb_name = GTK_WIDGET (gtk_builder_get_object (builder, "molecule_value"));
  app->lb_formula = GTK_WIDGET (gtk_builder_get_object (builder, "formula_value"));
  app->lb_score = GTK_WIDGET (gtk_builder_get_object (builder, "score_value"));

  g_object_unref (builder);

  return app;
}

static void
app_startup (GApplication *app_instance, gpointer user_data)
{
  GtkApplication *gtk_app = GTK_APPLICATION (app_instance);
  const char *new_game_accels[] = { "<Control>n", NULL };
  const char *pause_game_accels[] = { "<Control>p", NULL };
  const char *select_level_accels[] = { "<Control>l", NULL };
  const char *undo_move_accels[] = { "<Control>z", NULL };
  const char *redo_move_accels[] = { "<Control><Shift>z", "<Control>y", NULL };
  const char *quit_accels[] = { "<Control>q", NULL };
  const char *about_accels[] = { "<Shift>F1", NULL };
  const char *fullscreen_accels[] = { "F11", NULL };

  gtk_window_set_default_icon_name (APP_ID);

  g_action_map_add_action_entries (G_ACTION_MAP (app_instance), app_entries,
                                   G_N_ELEMENTS (app_entries), app_instance);

  gtk_application_set_accels_for_action (gtk_app, "win.GameNew", new_game_accels);
  gtk_application_set_accels_for_action (gtk_app, "win.GamePause", pause_game_accels);
  gtk_application_set_accels_for_action (gtk_app, "win.LevelSelect", select_level_accels);
  gtk_application_set_accels_for_action (gtk_app, "win.GameUndo", undo_move_accels);
  gtk_application_set_accels_for_action (gtk_app, "win.GameRedo", redo_move_accels);
  gtk_application_set_accels_for_action (gtk_app, "app.GameQuit", quit_accels);
  gtk_application_set_accels_for_action (gtk_app, "app.GameAbout", about_accels);
  gtk_application_set_accels_for_action (gtk_app, "win.Fullscreen", fullscreen_accels);
}

static void
app_activate (GApplication *app_instance, gpointer user_data)
{
  if (app == NULL) {
    app = create_gui (app_instance);

    g_action_map_add_action_entries (G_ACTION_MAP (app->mainwin), win_entries,
                                     G_N_ELEMENTS (win_entries), app_instance);
    g_signal_connect (app->mainwin, "notify::fullscreened",
                      G_CALLBACK (on_fullscreened_changed), NULL);
    {
      GtkEventController *motion = gtk_event_controller_motion_new ();

      gtk_event_controller_set_propagation_phase (motion, GTK_PHASE_CAPTURE);
      g_signal_connect (motion, "motion", G_CALLBACK (on_pointer_motion), NULL);
      gtk_widget_add_controller (app->mainwin, motion);
    }
    g_signal_connect (app->menu_button, "notify::active",
                      G_CALLBACK (on_menu_active_changed), NULL);

    game_init ();
  }

  gtk_window_present (GTK_WINDOW (app->mainwin));
}

int main (int argc, char *argv[])
{
  AdwApplication *adw_app;
  int status;

  bindtextdomain (GETTEXT_PACKAGE, GNOMELOCALEDIR);
  bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
  textdomain (GETTEXT_PACKAGE);

  g_set_application_name (_("Atomix"));

  adw_app = g_object_new (ADW_TYPE_APPLICATION,
                          "application-id", APP_ID,
                          "flags", G_APPLICATION_DEFAULT_FLAGS,
                          "resource-base-path", RESOURCE_PATH,
                          NULL);
  g_signal_connect (adw_app, "startup", G_CALLBACK (app_startup), NULL);
  g_signal_connect (adw_app, "activate", G_CALLBACK (app_activate), NULL);

  status = g_application_run (G_APPLICATION (adw_app), argc, argv);
  g_object_unref (adw_app);

  return status;
}
