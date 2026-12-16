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

#ifndef _ATOMIX_GOAL_H_
#define _ATOMIX_GOAL_H_

#include <glib-object.h>
#include "playfield.h"

G_BEGIN_DECLS

#define GOAL_TYPE (ATOMIX_TYPE_GOAL)
#define ATOMIX_TYPE_GOAL (goal_get_type ())
G_DECLARE_FINAL_TYPE (Goal, goal, ATOMIX, GOAL, GObject)
#define GOAL(o) ATOMIX_GOAL (o)
#define IS_GOAL(o) ATOMIX_IS_GOAL (o)




Goal *goal_new (PlayField * pf);

PlayField *goal_get_playfield (Goal * goal);

gboolean goal_reached (Goal * goal, PlayField * pf,
		       guint row_anchor, guint col_anchor);

void goal_print (Goal * goal);

G_END_DECLS

#endif /* _ATOMIX_GOAL_H_ */
