/* Atomix -- a little puzzle game about atoms and molecules.
 * Copyright (C) 1999 Jens Finke
 * Copyright (C) 2005 Guilherme de S. Pastore
 * Copyright (C) 2015 Robert Roth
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

#ifndef _ATOMIX_APPLICATION_H_
#define _ATOMIX_APPLICATION_H_

#include <adwaita.h>
#include <libgnome-games-support.h>
#include "theme-manager.h"
#include "level-manager.h"
#include "goal.h"
#include "board-gtk.h"
#include "goal-view.h"
#include "atomix-application.h"

typedef enum
{
  GAME_STATE_NOT_RUNNING,
  GAME_STATE_RUNNING_UNMOVED,
  GAME_STATE_RUNNING,
  GAME_STATE_PAUSED
} GameState;

typedef struct
{
  GtkWidget *mainwin;
  GApplication *app_instance;

  GtkWidget *fi_matrix;
  GtkWidget *fi_goal;
  GtkWidget *lb_level;
  GtkWidget *lb_name;
  GtkWidget *lb_formula;
  GtkWidget *lb_score;
  GtkWidget *clock;
  GtkWidget *game_button;
  GtkWidget *pause_button;
  GtkWidget *continue_button;
  GtkWidget *paused_label;
  AdwToastOverlay *toast_overlay;
  AdwToolbarView *toolbar_view;
  GtkWidget *headerbar;
  GtkWidget *menu_button;

  LevelManager *lm;
  ThemeManager *tm;
  Theme *theme;
  AtomixBoard *board;
  GoalView *goal_view;

  GameState state;
  Level *level;
  Goal *goal;
  gint level_no;
  guint score;
  guint last_score;		/* score of the last scored game */
  gboolean has_last_score;
  guint pending_scores;		/* scores being written */
  guint score_timeout_id;
  GtkWidget *stats_stack;
  GtkWidget *idle_label;
  gboolean practice;
  gboolean celebrating;		/* the molecule is built, the level ends soon */		/* a game started from a chosen level: not scored */
  gint last_level_seconds;

  GamesScoresContext *high_scores;
  GamesScoresCategory *current_category;
  GSettings *settings;
} AtomixApp;

#endif /* _ATOMIX_APPLICATION_H_ */
