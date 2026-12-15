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
#include "undo.h"
#include <libgnome-games-support.h>

AtomixApp *app;

typedef enum
  {
    GAME_ACTION_NEW,
    GAME_ACTION_END,
    GAME_ACTION_PAUSE,
    GAME_ACTION_CONTINUE,
    GAME_ACTION_SKIP,
    GAME_ACTION_UNDO,
    GAME_ACTION_FINISHED,
    GAME_ACTION_RESTART,
  } GameAction;

static void controller_handle_action (GameAction action);
static void set_game_not_running_state (void);
static gboolean set_next_level (void);
static void setup_level (void);
static void level_cleanup_view (void);
static void atomix_exit (void);
static void game_init (void);
static void update_statistics (void);
static void view_congratulations (void);
static void calculate_score (void);

/* ===============================================================
      
             Menu callback  functions 

-------------------------------------------------------------- */
static void verb_GameNew_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  controller_handle_action (GAME_ACTION_NEW);
}

static void verb_GameEnd_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  controller_handle_action (GAME_ACTION_END);
}

static void verb_GameSkip_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  controller_handle_action (GAME_ACTION_SKIP);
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

static void verb_GameExit_cb (GSimpleAction *action, GVariant *variant, gpointer data)
{
  if (app != NULL)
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

static gboolean on_close_request (GtkWindow *window, gpointer user_data)
{
  if (app->quitting)
    return TRUE;

  if (app->state != GAME_STATE_NOT_RUNNING && app->score > 0)
    {
      /* save the score first; the window is closed once it is stored */
      app->quitting = TRUE;
      level_cleanup_view ();
      set_game_not_running_state ();
      update_menu_item_state ();
      return TRUE;
    }

  atomix_exit ();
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
	        board_gtk_hide ();
	        gtk_widget_set_visible (app->paused_label, TRUE);
	        app->state = GAME_STATE_PAUSED;
	        break;

	      case GAME_ACTION_SKIP:
	        level_cleanup_view ();

	        if (set_next_level ())
	          setup_level ();
	        else
	          set_game_not_running_state ();

	        break;

	      case GAME_ACTION_FINISHED:
	        calculate_score ();
	        if (level_manager_is_last_level (app->lm, app->level))
	          {
	            level_cleanup_view ();
	            set_game_not_running_state ();
	            view_congratulations ();
	          }
	        else
	          {
	            level_cleanup_view ();
	            set_next_level ();
	            setup_level ();
	          }
	        break;

	      case GAME_ACTION_RESTART:
	        g_assert (app->state != GAME_STATE_RUNNING_UNMOVED);

	        level_cleanup_view ();
	        setup_level ();
	        break;

	      case GAME_ACTION_UNDO:
	        g_assert (app->state != GAME_STATE_RUNNING_UNMOVED);

	        board_gtk_undo_move ();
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
	        board_gtk_show ();
	        app->state = (undo_exists())?GAME_STATE_RUNNING:GAME_STATE_RUNNING_UNMOVED;
	      }
      break;
    default:
      g_assert_not_reached ();
  }

  update_menu_item_state ();
  update_statistics ();
  gtk_widget_grab_focus (GTK_WIDGET (app->fi_matrix));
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

  if (app->quitting)
    {
      atomix_exit ();
      gtk_window_destroy (GTK_WINDOW (app->mainwin));
    }
}


static void set_game_not_running_state (void)
{
  board_gtk_show_logo (TRUE);

  if (app->level)
    g_object_unref (app->level);

  if (app->goal)
    g_object_unref (app->goal);

  if (app->score > 0 && app->high_scores != NULL) {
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

  if (app->level == NULL)
    return;

  g_return_if_fail (app->goal != NULL);

  /* init board */
  env_pf = level_get_environment (app->level);
  sce_pf = level_get_scenario (app->level);
  board_gtk_show_logo (FALSE);
  board_gtk_init_level (env_pf, sce_pf, app->goal);

  /* init goal */
  goal_view_render (app->goal);

  /* init clock */
  clock_reset (CLOCK(app->clock));
  clock_start (CLOCK(app->clock));

  g_object_unref (env_pf);
  g_object_unref (sce_pf);
}

static void level_cleanup_view (void)
{
  board_gtk_clear ();
  goal_view_clear ();

  clock_stop (CLOCK(app->clock));
}

static void atomix_exit (void)
{
  g_return_if_fail (app != NULL);

  clock_stop (CLOCK (app->clock));
  board_gtk_destroy ();

  g_clear_object (&app->level);
  g_clear_object (&app->goal);
  g_clear_object (&app->lm);
  g_clear_object (&app->theme);
  g_clear_object (&app->tm);
}

static void game_init (void)
{
  g_return_if_fail (app != NULL);

  /* init theme manager */
  app->tm = theme_manager_new ();
  theme_manager_init_themes (app->tm);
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
  board_gtk_init (app->theme, GTK_FIXED (app->fi_matrix));

  /* init goal */
  goal_view_init (app->theme, GTK_FIXED (app->fi_goal));

  /* update user visible information */
  app->state = GAME_STATE_NOT_RUNNING;
  update_menu_item_state ();
  update_statistics ();

  gtk_widget_grab_focus (GTK_WIDGET (app->fi_matrix));
}

void game_level_finished (void)
{
  controller_handle_action (GAME_ACTION_FINISHED);
}

static void calculate_score (void)
{
  gint seconds = clock_get_elapsed (CLOCK (app->clock));

  if (seconds > 300)
    return;

  if (app->score == 0)
    app->score = 300 - seconds;
  else
    app->score = app->score * (2 - (seconds / 300));
}

static void view_congratulations (void)
{
  AdwDialog *dlg;

  dlg = adw_alert_dialog_new (_("Congratulations! You have finished all Atomix levels."), NULL);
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
      /* don't show anything */
      gtk_label_set_text (GTK_LABEL (app->lb_level), "");
      gtk_label_set_text (GTK_LABEL (app->lb_name), "");
      gtk_label_set_text (GTK_LABEL (app->lb_formula), "");
      gtk_label_set_text (GTK_LABEL (app->lb_score), "");
      gtk_widget_set_visible (GTK_WIDGET (app->clock), FALSE);
    }
  else
    {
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
      g_snprintf (str_buffer, 10, "%i", app->score);
      gtk_label_set_text (GTK_LABEL (app->lb_score), str_buffer);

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
    { "GameEnd", verb_GameEnd_cb, NULL, NULL, NULL},
    { "LevelSkip", verb_GameSkip_cb, NULL, NULL, NULL},
    { "LevelReset", verb_GameReset_cb, NULL, NULL, NULL},
    { "GameUndo", verb_GameUndo_cb, NULL, NULL, NULL},
    { "GamePause", verb_GamePause_cb, NULL, NULL, NULL},
    { "GameScores", verb_GameScores_cb, NULL, NULL, NULL},
  };

static const CmdEnable not_running[] =
  {
    { "GameNew",      TRUE  },
    { "GameEnd",      FALSE },
    { "LevelSkip",    FALSE },
    { "LevelReset",   FALSE },
    { "GameUndo",     FALSE },
    { "GamePause",    FALSE },
    { NULL, FALSE }
  };

static const CmdEnable running_unmoved[] =
  {
    { "GameNew",      FALSE },
    { "GameEnd",      TRUE  },
    { "LevelSkip",    TRUE  },
    { "LevelReset",   FALSE },
    { "GameUndo",     FALSE },
    { "GamePause",    TRUE  },
    { NULL, FALSE }
};

static const CmdEnable running[] =
  {
    { "GameNew",      FALSE },
    { "GameEnd",      TRUE  },
    { "LevelSkip",    TRUE  },
    { "LevelReset",   TRUE  },
    { "GameUndo",     TRUE  },
    { "GamePause",    TRUE  },
    { NULL, FALSE }
};

static const CmdEnable paused[] =
  {
    { "GameNew",      FALSE },
    { "GameEnd",      FALSE },
    { "LevelSkip",    FALSE },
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

  for (i = 0; cmd_list[i].cmd != NULL; i++)
    {
      action = g_action_map_lookup_action (G_ACTION_MAP (app->mainwin), cmd_list[i].cmd);
      g_simple_action_set_enabled (G_SIMPLE_ACTION (action), cmd_list[i].enabled);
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
  app->pause_button = GTK_WIDGET (gtk_builder_get_object (builder, "pause_button"));
  app->paused_label = GTK_WIDGET (gtk_builder_get_object (builder, "paused_label"));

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
  const char *skip_level_accels[] = { "<Control>s", NULL };
  const char *undo_move_accels[] = { "<Control>z", NULL };
  const char *quit_accels[] = { "<Control>q", NULL };
  const char *about_accels[] = { "<Shift>F1", NULL };

  gtk_window_set_default_icon_name (APP_ID);

  g_action_map_add_action_entries (G_ACTION_MAP (app_instance), app_entries,
                                   G_N_ELEMENTS (app_entries), app_instance);

  gtk_application_set_accels_for_action (gtk_app, "win.GameNew", new_game_accels);
  gtk_application_set_accels_for_action (gtk_app, "win.GamePause", pause_game_accels);
  gtk_application_set_accels_for_action (gtk_app, "win.LevelSkip", skip_level_accels);
  gtk_application_set_accels_for_action (gtk_app, "win.GameUndo", undo_move_accels);
  gtk_application_set_accels_for_action (gtk_app, "app.GameQuit", quit_accels);
  gtk_application_set_accels_for_action (gtk_app, "app.GameAbout", about_accels);
}

static void
app_activate (GApplication *app_instance, gpointer user_data)
{
  if (app == NULL) {
    app = create_gui (app_instance);

    g_action_map_add_action_entries (G_ACTION_MAP (app->mainwin), win_entries,
                                     G_N_ELEMENTS (win_entries), app_instance);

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
