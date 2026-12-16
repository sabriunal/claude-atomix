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

#include <glib/gi18n.h>

#include "game.h"
#include "goal.h"
#include "goal-view.h"
#include "level.h"

struct _AtomixGame
{
  GObject parent_instance;

  LevelManager *lm;
  GSettings *settings;
  AtomixBoard *board;
  GoalView *goal_view;
  Clock *clock;

  GameState state;
  Level *level;
  Goal *goal;
  gint level_no;
  guint score;
  gboolean practice;		/* a game started from a chosen level: not scored */
  gboolean celebrating;		/* the molecule is built, the level ends soon */
  guint last_score;		/* score of the last scored game */
  gboolean has_last_score;
};

G_DEFINE_FINAL_TYPE (AtomixGame, atomix_game, G_TYPE_OBJECT)

enum
{
  CHANGED,
  LEVEL_FINISHED,
  ALL_LEVELS_FINISHED,
  GAME_ENDED,
  TIME_UP,
  N_SIGNALS
};

static guint signals[N_SIGNALS];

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

static void changed (AtomixGame *self)
{
  /* atoms can be moved while a level is played, and not while paused */
  atomix_board_set_playable (self->board,
                             (self->state == GAME_STATE_RUNNING ||
                              self->state == GAME_STATE_RUNNING_UNMOVED) &&
                             !self->celebrating);

  g_signal_emit (self, signals[CHANGED], 0);
}

/* ===============================================================

             Levels

-------------------------------------------------------------- */

static void set_level (AtomixGame *self, Level *level, gint level_no)
{
  PlayField *goal_pf;

  g_clear_object (&self->level);
  g_clear_object (&self->goal);

  if (level == NULL)
    return;

  self->level = level;
  self->level_no = level_no;
  goal_pf = level_get_goal (level);
  self->goal = goal_new (goal_pf);
  g_object_unref (goal_pf);
}

static gboolean set_next_level (AtomixGame *self)
{
  Level *next_level = level_manager_get_next_level (self->lm, self->level);

  set_level (self, next_level, self->level_no + 1);

  return next_level != NULL;
}

/* makes the level at the given position of the level sequence the
 * current one */
static gboolean load_level_at (AtomixGame *self, guint index)
{
  Level *level = level_manager_get_level (self->lm, index);

  if (level == NULL)
    return FALSE;

  set_level (self, level, index + 1);
  return TRUE;
}

static void setup_level (AtomixGame *self)
{
  PlayField *env_pf;
  PlayField *sce_pf;

  self->celebrating = FALSE;

  if (self->level == NULL)
    return;

  g_return_if_fail (self->goal != NULL);

  /* init board */
  env_pf = level_get_environment (self->level);
  sce_pf = level_get_scenario (self->level);
  atomix_board_show_logo (self->board, FALSE);
  atomix_board_init_level (self->board, env_pf, sce_pf, self->goal);
  g_object_unref (env_pf);
  g_object_unref (sce_pf);

  /* init goal */
  goal_view_render (self->goal_view, self->goal);

  /* init clock: only a scored game has a time limit */
  clock_set_limit (self->clock, self->practice ? 0 : LEVEL_TIME_LIMIT);
  gtk_widget_set_tooltip_text (GTK_WIDGET (self->clock),
                               self->practice ? NULL
                                              : _("Finish the level within five minutes to earn points"));
  clock_reset (self->clock);
  clock_start (self->clock);
}

static void level_cleanup_view (AtomixGame *self)
{
  atomix_board_clear (self->board);
  goal_view_clear (self->goal_view);

  clock_stop (self->clock);
}

/* whether the level has been finished at least once */
gboolean atomix_game_is_level_finished (AtomixGame *self, Level *level)
{
  g_auto (GStrv) finished = NULL;

  g_return_val_if_fail (ATOMIX_IS_GAME (self), FALSE);
  g_return_val_if_fail (IS_LEVEL (level), FALSE);

  finished = g_settings_get_strv (self->settings, "finished-levels");
  return g_strv_contains ((const gchar * const *) finished, level_get_name (level));
}

static void mark_level_finished (AtomixGame *self, Level *level)
{
  g_auto (GStrv) finished = NULL;
  g_autoptr (GStrvBuilder) builder = NULL;

  if (atomix_game_is_level_finished (self, level))
    return;

  finished = g_settings_get_strv (self->settings, "finished-levels");
  builder = g_strv_builder_new ();
  g_strv_builder_addv (builder, (const gchar **) finished);
  g_strv_builder_add (builder, level_get_name (level));
  g_strfreev (finished);
  finished = g_strv_builder_end (builder);

  g_settings_set_strv (self->settings, "finished-levels", (const gchar * const *) finished);
}

/* the shortest time in which the level has been finished, in seconds,
 * or -1 if it has not been finished */
gint atomix_game_get_best_time (AtomixGame *self, Level *level)
{
  g_autoptr (GVariant) times = NULL;
  guint32 seconds;

  g_return_val_if_fail (ATOMIX_IS_GAME (self), -1);
  g_return_val_if_fail (IS_LEVEL (level), -1);

  times = g_settings_get_value (self->settings, "best-times");
  if (!g_variant_lookup (times, level_get_name (level), "u", &seconds))
    return -1;

  return (gint) seconds;
}

/* keeps the time in which the level was finished if it is the shortest
 * one; returns whether it beats an earlier time */
static gboolean record_time (AtomixGame *self, Level *level, gint seconds)
{
  g_autoptr (GVariant) times = NULL;
  GVariantBuilder builder;
  GVariantIter iter;
  const gchar *name;
  guint32 time;
  gint best = atomix_game_get_best_time (self, level);

  if (best >= 0 && best <= seconds)
    return FALSE;

  times = g_settings_get_value (self->settings, "best-times");
  g_variant_builder_init (&builder, G_VARIANT_TYPE ("a{su}"));
  g_variant_iter_init (&iter, times);
  while (g_variant_iter_next (&iter, "{&su}", &name, &time))
    if (g_strcmp0 (name, level_get_name (level)) != 0)
      g_variant_builder_add (&builder, "{su}", name, time);
  g_variant_builder_add (&builder, "{su}", level_get_name (level), (guint32) MAX (seconds, 0));
  g_settings_set_value (self->settings, "best-times", g_variant_builder_end (&builder));

  return best >= 0;
}

/* ===============================================================

             Saved game

-------------------------------------------------------------- */

/* the level the saved game continues at, or -1 */
gint atomix_game_get_saved_level (AtomixGame *self)
{
  gint index;

  g_return_val_if_fail (ATOMIX_IS_GAME (self), -1);

  index = g_settings_get_int (self->settings, "saved-level");
  if (index >= (gint) level_manager_get_n_levels (self->lm))
    return -1;

  return index;
}

guint atomix_game_get_saved_score (AtomixGame *self)
{
  g_return_val_if_fail (ATOMIX_IS_GAME (self), 0);

  return g_settings_get_uint (self->settings, "saved-score");
}

/* saves the scored game being played, to be continued later where it
 * was left: the level, the moves made on it and the time spent on it */
static void save_progress (AtomixGame *self)
{
  gint index;

  if (self->level == NULL || self->practice)
    return;

  index = level_manager_get_level_index (self->lm, self->level);
  if (index < 0)
    return;

  g_settings_set_int (self->settings, "saved-level", index);
  g_settings_set_uint (self->settings, "saved-score", self->score);
  g_settings_set_value (self->settings, "saved-moves", atomix_board_save_moves (self->board));
  g_settings_set_int (self->settings, "saved-time", clock_get_elapsed (self->clock));
}

static void clear_progress (AtomixGame *self)
{
  g_settings_set_int (self->settings, "saved-level", -1);
  g_settings_set_uint (self->settings, "saved-score", 0);
  g_settings_reset (self->settings, "saved-moves");
  g_settings_reset (self->settings, "saved-time");
}

/* saves a scored game being played, which is not ended when the
 * application closes: it can be continued next time */
void atomix_game_save (AtomixGame *self)
{
  g_return_if_fail (ATOMIX_IS_GAME (self));

  if (self->state != GAME_STATE_NOT_RUNNING && !self->practice)
    save_progress (self);
}

/* ===============================================================

             Game steering

-------------------------------------------------------------- */

static void set_game_not_running_state (AtomixGame *self)
{
  gboolean scored = !self->practice && self->state != GAME_STATE_NOT_RUNNING;

  atomix_board_show_logo (self->board, TRUE);

  /* a scored game has ended: it can no longer be continued */
  if (!self->practice)
    clear_progress (self);

  if (scored)
    {
      self->last_score = self->score;
      self->has_last_score = TRUE;
      g_signal_emit (self, signals[GAME_ENDED], 0, self->score);
    }

  set_level (self, NULL, 0);
  self->score = 0;
  self->practice = FALSE;
  self->celebrating = FALSE;
  self->state = GAME_STATE_NOT_RUNNING;
}

/* Adds the points for the level just finished to the score and returns
 * them: one point for every second left of the five minutes a level
 * may take. */
static guint calculate_score (AtomixGame *self, gint seconds)
{
  guint points = (guint) MAX (LEVEL_TIME_LIMIT - seconds, 0);

  if (self->practice)
    return 0;

  self->score += points;

  return points;
}

static void level_finished (AtomixGame *self)
{
  gint seconds = clock_get_elapsed (self->clock);
  guint points = calculate_score (self, seconds);
  gboolean practice = self->practice;
  g_autofree gchar *name = g_strdup (level_get_name (self->level));
  gboolean new_best;

  mark_level_finished (self, self->level);
  new_best = record_time (self, self->level, seconds);

  if (level_manager_is_last_level (self->lm, self->level))
    {
      guint final_score = self->score;

      level_cleanup_view (self);
      set_game_not_running_state (self);
      if (practice)
        g_signal_emit (self, signals[LEVEL_FINISHED], 0, name, seconds, points, practice, new_best);
      else
        g_signal_emit (self, signals[ALL_LEVELS_FINISHED], 0, final_score);
    }
  else
    {
      level_cleanup_view (self);
      set_next_level (self);
      setup_level (self);
      self->state = GAME_STATE_RUNNING_UNMOVED;
      save_progress (self);
      g_signal_emit (self, signals[LEVEL_FINISHED], 0, name, seconds, points, practice, new_best);
    }
}

static void handle_action (AtomixGame *self, GameAction action)
{
  switch (self->state)
    {
    case GAME_STATE_NOT_RUNNING:
      if (action == GAME_ACTION_NEW && set_next_level (self))
        {
          /* a new game takes the place of the saved one */
          clear_progress (self);
          self->level_no = 1;
          self->score = 0;
          setup_level (self);
          self->state = GAME_STATE_RUNNING_UNMOVED;
        }
      break;

    case GAME_STATE_RUNNING_UNMOVED:
    case GAME_STATE_RUNNING:
      switch (action)
        {
        case GAME_ACTION_END:
          level_cleanup_view (self);
          set_game_not_running_state (self);
          break;

        case GAME_ACTION_PAUSE:
          if (self->celebrating)
            break;
          clock_stop (self->clock);
          atomix_board_hide (self->board);
          self->state = GAME_STATE_PAUSED;
          break;

        case GAME_ACTION_FINISHED:
          level_finished (self);
          break;

        case GAME_ACTION_RESTART:
          if (self->celebrating || self->state == GAME_STATE_RUNNING_UNMOVED)
            break;
          level_cleanup_view (self);
          setup_level (self);
          self->state = GAME_STATE_RUNNING_UNMOVED;
          break;

        case GAME_ACTION_UNDO:
          atomix_board_undo_move (self->board);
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
          clock_resume (self->clock);
          atomix_board_show (self->board);
          self->state = atomix_board_can_undo (self->board) ? GAME_STATE_RUNNING
                                                            : GAME_STATE_RUNNING_UNMOVED;
        }
      else if (action == GAME_ACTION_END)
        {
          level_cleanup_view (self);
          set_game_not_running_state (self);
        }
      break;

    default:
      g_assert_not_reached ();
    }

  changed (self);
}

void atomix_game_start (AtomixGame *self)
{
  g_return_if_fail (ATOMIX_IS_GAME (self));

  handle_action (self, GAME_ACTION_NEW);
}

/* continues the saved game where it was left */
void atomix_game_resume (AtomixGame *self)
{
  gint index;
  g_autoptr (GVariant) moves = NULL;

  g_return_if_fail (ATOMIX_IS_GAME (self));

  index = atomix_game_get_saved_level (self);
  if (self->state != GAME_STATE_NOT_RUNNING || index < 0)
    return;

  if (!load_level_at (self, index))
    {
      clear_progress (self);
      changed (self);
      return;
    }

  self->score = atomix_game_get_saved_score (self);
  self->practice = FALSE;
  self->state = GAME_STATE_RUNNING_UNMOVED;
  setup_level (self);

  /* continue the level where it was left */
  moves = g_settings_get_value (self->settings, "saved-moves");
  if (!atomix_board_restore_moves (self->board, moves))
    g_warning ("Some moves of the saved game could not be made again");
  clock_add_time (self->clock, g_settings_get_int (self->settings, "saved-time"));
  self->state = atomix_board_can_undo (self->board) ? GAME_STATE_RUNNING
                                                    : GAME_STATE_RUNNING_UNMOVED;

  changed (self);
}

/* Starts a practice game at the given position of the level sequence.
 * A practice game earns no points, so that choosing levels cannot be used
 * to collect a high score. A scored game being played ends first, as with
 * End Game, and its score is kept. */
void atomix_game_practice (AtomixGame *self, guint index)
{
  g_return_if_fail (ATOMIX_IS_GAME (self));

  if (self->state == GAME_STATE_PAUSED)
    return;

  if (self->state != GAME_STATE_NOT_RUNNING)
    {
      level_cleanup_view (self);
      if (!self->practice)
        set_game_not_running_state (self);
    }

  if (!load_level_at (self, index))
    {
      set_game_not_running_state (self);
      changed (self);
      return;
    }

  self->score = 0;
  self->practice = TRUE;

  setup_level (self);
  self->state = GAME_STATE_RUNNING_UNMOVED;

  changed (self);
}

void atomix_game_end (AtomixGame *self)
{
  g_return_if_fail (ATOMIX_IS_GAME (self));

  handle_action (self, GAME_ACTION_END);
}

void atomix_game_toggle_pause (AtomixGame *self)
{
  g_return_if_fail (ATOMIX_IS_GAME (self));

  handle_action (self, self->state == GAME_STATE_PAUSED ? GAME_ACTION_CONTINUE
                                                        : GAME_ACTION_PAUSE);
}

void atomix_game_undo (AtomixGame *self)
{
  g_return_if_fail (ATOMIX_IS_GAME (self));

  handle_action (self, GAME_ACTION_UNDO);
}

/* makes an undone move again, while the level is played */
void atomix_game_redo (AtomixGame *self)
{
  g_return_if_fail (ATOMIX_IS_GAME (self));

  if (self->state == GAME_STATE_RUNNING || self->state == GAME_STATE_RUNNING_UNMOVED)
    atomix_board_redo_move (self->board);
}

void atomix_game_restart_level (AtomixGame *self)
{
  g_return_if_fail (ATOMIX_IS_GAME (self));

  handle_action (self, GAME_ACTION_RESTART);
}

/* finishes the level being played, as if its molecule had been built */
void atomix_game_finish_level (AtomixGame *self)
{
  g_return_if_fail (ATOMIX_IS_GAME (self));

  handle_action (self, GAME_ACTION_FINISHED);
}

/* ===============================================================

             Board and clock events

-------------------------------------------------------------- */

/* the time stops when the molecule is built, while its atoms are
 * celebrated; meanwhile the level cannot be changed */
static void on_molecule_built (AtomixBoard *board, AtomixGame *self)
{
  clock_stop (self->clock);
  self->celebrating = TRUE;
  changed (self);
}

static void on_level_finished (AtomixBoard *board, AtomixGame *self)
{
  self->celebrating = FALSE;
  handle_action (self, GAME_ACTION_FINISHED);
}

/* a move was made, undone or made again */
static void on_moves_changed (AtomixBoard *board, AtomixGame *self)
{
  if (self->state != GAME_STATE_RUNNING && self->state != GAME_STATE_RUNNING_UNMOVED)
    return;

  self->state = atomix_board_can_undo (board) ? GAME_STATE_RUNNING
                                              : GAME_STATE_RUNNING_UNMOVED;
  changed (self);
}

static void on_time_limit_reached (Clock *clock, AtomixGame *self)
{
  if (self->state == GAME_STATE_NOT_RUNNING || self->practice)
    return;

  g_signal_emit (self, signals[TIME_UP], 0);
}

/* ===============================================================

             Properties

-------------------------------------------------------------- */

void atomix_game_set_theme (AtomixGame *self, Theme *theme)
{
  g_return_if_fail (ATOMIX_IS_GAME (self));

  atomix_board_set_theme (self->board, theme);
  goal_view_set_theme (self->goal_view, theme);
}

AtomixBoard *atomix_game_get_board (AtomixGame *self)
{
  g_return_val_if_fail (ATOMIX_IS_GAME (self), NULL);

  return self->board;
}

GameState atomix_game_get_state (AtomixGame *self)
{
  g_return_val_if_fail (ATOMIX_IS_GAME (self), GAME_STATE_NOT_RUNNING);

  return self->state;
}

gboolean atomix_game_is_practice (AtomixGame *self)
{
  g_return_val_if_fail (ATOMIX_IS_GAME (self), FALSE);

  return self->practice;
}

gboolean atomix_game_is_celebrating (AtomixGame *self)
{
  g_return_val_if_fail (ATOMIX_IS_GAME (self), FALSE);

  return self->celebrating;
}

/* the level being played, or NULL */
Level *atomix_game_get_level (AtomixGame *self)
{
  g_return_val_if_fail (ATOMIX_IS_GAME (self), NULL);

  return self->level;
}

gint atomix_game_get_level_number (AtomixGame *self)
{
  g_return_val_if_fail (ATOMIX_IS_GAME (self), 0);

  return self->level_no;
}

guint atomix_game_get_score (AtomixGame *self)
{
  g_return_val_if_fail (ATOMIX_IS_GAME (self), 0);

  return self->score;
}

/* the score the last scored game ended with, if one has ended */
gboolean atomix_game_get_last_score (AtomixGame *self, guint *score)
{
  g_return_val_if_fail (ATOMIX_IS_GAME (self), FALSE);

  if (score != NULL)
    *score = self->last_score;
  return self->has_last_score;
}

gboolean atomix_game_can_undo (AtomixGame *self)
{
  g_return_val_if_fail (ATOMIX_IS_GAME (self), FALSE);

  return self->state == GAME_STATE_RUNNING && !self->celebrating &&
         atomix_board_can_undo (self->board);
}

gboolean atomix_game_can_redo (AtomixGame *self)
{
  g_return_val_if_fail (ATOMIX_IS_GAME (self), FALSE);

  return (self->state == GAME_STATE_RUNNING || self->state == GAME_STATE_RUNNING_UNMOVED) &&
         !self->celebrating && atomix_board_can_redo (self->board);
}

/* ===============================================================

             Object

-------------------------------------------------------------- */

static void atomix_game_dispose (GObject *object)
{
  AtomixGame *self = ATOMIX_GAME (object);

  if (self->clock != NULL)
    {
      clock_stop (self->clock);
      g_signal_handlers_disconnect_by_data (self->clock, self);
    }

  g_clear_object (&self->board);
  g_clear_pointer (&self->goal_view, goal_view_free);
  g_clear_object (&self->clock);
  g_clear_object (&self->level);
  g_clear_object (&self->goal);
  g_clear_object (&self->lm);
  g_clear_object (&self->settings);

  G_OBJECT_CLASS (atomix_game_parent_class)->dispose (object);
}

static void atomix_game_class_init (AtomixGameClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->dispose = atomix_game_dispose;

  /**
   * AtomixGame::changed:
   *
   * Emitted when the state of the game, the level or the score change.
   */
  signals[CHANGED] =
    g_signal_new ("changed", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 0);

  /**
   * AtomixGame::level-finished:
   * @name: the untranslated name of the molecule
   * @seconds: the time the level took
   * @points: the points it earned
   * @practice: whether it was played for practice
   * @new_best: whether the level was finished faster than ever before
   *
   * Emitted when a level is finished; the next one has started then,
   * unless it was the last one of a practice game.
   */
  signals[LEVEL_FINISHED] =
    g_signal_new ("level-finished", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE,
                  5, G_TYPE_STRING, G_TYPE_INT, G_TYPE_UINT, G_TYPE_BOOLEAN, G_TYPE_BOOLEAN);

  /**
   * AtomixGame::all-levels-finished:
   * @score: the final score
   *
   * Emitted when the last level of a scored game is finished.
   */
  signals[ALL_LEVELS_FINISHED] =
    g_signal_new ("all-levels-finished", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_UINT);

  /**
   * AtomixGame::game-ended:
   * @score: the score of the game
   *
   * Emitted when a scored game ends, whether all its levels are finished
   * or not.
   */
  signals[GAME_ENDED] =
    g_signal_new ("game-ended", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_UINT);

  /**
   * AtomixGame::time-up:
   *
   * Emitted when a level of a scored game takes longer than it may to
   * earn points.
   */
  signals[TIME_UP] =
    g_signal_new ("time-up", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void atomix_game_init (AtomixGame *self)
{
  self->state = GAME_STATE_NOT_RUNNING;
}

AtomixGame *atomix_game_new (LevelManager *lm, Theme *theme, GSettings *settings,
                             GtkFixed *board_canvas, GtkFixed *goal_fixed,
                             Clock *clock)
{
  AtomixGame *self;

  g_return_val_if_fail (IS_LEVEL_MANAGER (lm), NULL);
  g_return_val_if_fail (IS_THEME (theme), NULL);
  g_return_val_if_fail (G_IS_SETTINGS (settings), NULL);

  self = g_object_new (ATOMIX_TYPE_GAME, NULL);
  self->lm = g_object_ref (lm);
  self->settings = g_object_ref (settings);
  self->clock = g_object_ref (clock);

  self->board = atomix_board_new (theme, board_canvas);
  g_signal_connect_object (self->board, "moves-changed", G_CALLBACK (on_moves_changed), self, 0);
  g_signal_connect_object (self->board, "molecule-built", G_CALLBACK (on_molecule_built), self, 0);
  g_signal_connect_object (self->board, "level-finished", G_CALLBACK (on_level_finished), self, 0);

  self->goal_view = goal_view_new (theme, goal_fixed);

  g_signal_connect (self->clock, "limit-reached", G_CALLBACK (on_time_limit_reached), self);
  clock_reset (self->clock);

  changed (self);

  return self;
}
