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

#ifndef _ATOMIX_GAME_H_
#define _ATOMIX_GAME_H_

#include <gtk/gtk.h>
#include "board-gtk.h"
#include "clock.h"
#include "level-manager.h"
#include "theme.h"

G_BEGIN_DECLS

typedef enum
{
  GAME_STATE_NOT_RUNNING,
  GAME_STATE_RUNNING_UNMOVED,
  GAME_STATE_RUNNING,
  GAME_STATE_PAUSED
} GameState;

/* the time a level may take to earn points, in seconds */
#define LEVEL_TIME_LIMIT 300

/* A game: the levels played one after the other, the score, and the
 * saved game. It shows the level on a board, the goal and a clock. */
#define ATOMIX_TYPE_GAME (atomix_game_get_type ())
G_DECLARE_FINAL_TYPE (AtomixGame, atomix_game, ATOMIX, GAME, GObject)

AtomixGame *atomix_game_new (LevelManager * lm, Theme * theme, GSettings * settings,
                             GtkFixed * board_canvas, GtkFixed * goal_fixed,
                             Clock * clock);

void atomix_game_set_theme (AtomixGame * game, Theme * theme);

AtomixBoard *atomix_game_get_board (AtomixGame * game);

GameState atomix_game_get_state (AtomixGame * game);

gboolean atomix_game_is_practice (AtomixGame * game);

gboolean atomix_game_is_celebrating (AtomixGame * game);

Level *atomix_game_get_level (AtomixGame * game);

gint atomix_game_get_level_number (AtomixGame * game);

guint atomix_game_get_score (AtomixGame * game);

gboolean atomix_game_get_last_score (AtomixGame * game, guint * score);

gint atomix_game_get_saved_level (AtomixGame * game);

guint atomix_game_get_saved_score (AtomixGame * game);

gboolean atomix_game_can_undo (AtomixGame * game);

gboolean atomix_game_can_redo (AtomixGame * game);

gboolean atomix_game_is_level_finished (AtomixGame * game, Level * level);

gint atomix_game_get_best_time (AtomixGame * game, Level * level);

void atomix_game_start (AtomixGame * game);

void atomix_game_resume (AtomixGame * game);

void atomix_game_practice (AtomixGame * game, guint index);

void atomix_game_end (AtomixGame * game);

void atomix_game_toggle_pause (AtomixGame * game);

void atomix_game_undo (AtomixGame * game);

void atomix_game_redo (AtomixGame * game);

void atomix_game_restart_level (AtomixGame * game);

void atomix_game_finish_level (AtomixGame * game);

void atomix_game_save (AtomixGame * game);

G_END_DECLS

#endif /* _ATOMIX_GAME_H_ */
