/* Atomix -- a little puzzle game about atoms and molecules.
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

#include "clock.h"

struct _Clock
{
  GtkWidget parent_instance;

  GtkWidget *label;
  GTimer *timer;
  guint timer_id;
  gint limit;			/* seconds, 0 for none */
  gint offset;			/* seconds counted before the timer started */
  gboolean limit_reached;
};

G_DEFINE_FINAL_TYPE (Clock, clock, GTK_TYPE_WIDGET)

/* the time before the limit at which the clock starts to warn */
#define WARNING_TIME 60

enum
{
  LIMIT_REACHED,
  N_SIGNALS
};

static guint signals[N_SIGNALS];

/* colours the time when the limit comes near or has passed, and tells
 * once when it is reached */
static void clock_update_limit (Clock *clock, gint secs)
{
  gboolean over = clock->limit > 0 && secs >= clock->limit;
  gboolean near = clock->limit > 0 && !over && secs >= clock->limit - WARNING_TIME;

  if (over)
    gtk_widget_add_css_class (clock->label, "error");
  else
    gtk_widget_remove_css_class (clock->label, "error");

  if (near)
    gtk_widget_add_css_class (clock->label, "warning");
  else
    gtk_widget_remove_css_class (clock->label, "warning");

  if (over && !clock->limit_reached)
    {
      clock->limit_reached = TRUE;
      g_signal_emit (clock, signals[LIMIT_REACHED], 0);
    }
}

static void clock_gen_str (Clock *clock)
{
  gchar *timestr;
  gint secs = 0;
  GDateTime *dtm;

  if (clock->timer)
    secs = g_timer_elapsed (clock->timer, NULL);
  secs += clock->offset;

  dtm = g_date_time_new_from_unix_utc (secs);
  timestr = g_date_time_format (dtm, "%M:%S");
  g_date_time_unref (dtm);

  gtk_label_set_text (GTK_LABEL (clock->label), timestr);
  g_free (timestr);

  clock_update_limit (clock, secs);
}

static gboolean clock_timer_callback (gpointer data)
{
  Clock *clock = ATOMIX_CLOCK (data);

  clock_gen_str (clock);

  return G_SOURCE_CONTINUE;
}

static void clock_dispose (GObject *object)
{
  Clock *clock = ATOMIX_CLOCK (object);

  clock_stop (clock);
  g_clear_pointer (&clock->timer, g_timer_destroy);
  g_clear_pointer (&clock->label, gtk_widget_unparent);

  G_OBJECT_CLASS (clock_parent_class)->dispose (object);
}

static void clock_class_init (ClockClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose = clock_dispose;

  gtk_widget_class_set_layout_manager_type (widget_class, GTK_TYPE_BIN_LAYOUT);

  /* emitted once when the time passes the limit */
  signals[LIMIT_REACHED] =
    g_signal_new ("limit-reached", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void clock_init (Clock *clock)
{
  clock->timer_id = 0;
  clock->timer = NULL;

  clock->label = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (clock->label), 0.0);
  gtk_widget_add_css_class (clock->label, "numeric");
  gtk_widget_set_parent (clock->label, GTK_WIDGET (clock));
}

GtkWidget *clock_new (void)
{
  Clock *clock = g_object_new (TYPE_CLOCK, NULL);

  clock_gen_str (clock);

  return GTK_WIDGET (clock);
}

void clock_reset (Clock *clock)
{
  g_return_if_fail (clock != NULL);

  if (clock->timer)
    g_timer_start (clock->timer);

  clock->offset = 0;
  clock->limit_reached = FALSE;
  clock_gen_str (clock);
}

/* sets the time, in seconds, the clock warns about; 0 for none */
void clock_set_limit (Clock *clock, gint limit)
{
  g_return_if_fail (clock != NULL);

  clock->limit = MAX (limit, 0);
  clock->limit_reached = FALSE;
  clock_gen_str (clock);
}

static void start_timer (Clock *clock)
{
  if (clock->timer_id != 0)
    return;

  clock->timer_id = g_timeout_add_seconds (1, clock_timer_callback, clock);
}

void clock_resume (Clock *clock)
{
  g_return_if_fail (clock != NULL);

  if (clock->timer != NULL)
    g_timer_continue (clock->timer);

  start_timer (clock);
}

void clock_start (Clock *clock)
{
  g_return_if_fail (clock != NULL);

  if (clock->timer)
    g_timer_destroy (clock->timer);

  clock->timer = g_timer_new ();
  clock->offset = 0;
  clock->limit_reached = FALSE;
  clock_gen_str (clock);

  start_timer (clock);
}

void clock_stop (Clock *clock)
{
  g_return_if_fail (clock != NULL);

  if (clock->timer)
    g_timer_stop (clock->timer);

  if (clock->timer_id == 0)
    return;

  g_source_remove (clock->timer_id);
  clock->timer_id = 0;
}

gint clock_get_elapsed (Clock *clock)
{
  gint secs = clock->offset;

  if (clock->timer)
    secs += g_timer_elapsed (clock->timer, NULL);
  return secs;
}

/* counts the time as if the clock had started earlier, for a level that
 * is continued */
void clock_add_time (Clock *clock, gint seconds)
{
  g_return_if_fail (clock != NULL);

  clock->offset += MAX (seconds, 0);
  clock_gen_str (clock);
}
