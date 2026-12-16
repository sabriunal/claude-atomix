/* Atomix -- a little puzzle game about atoms and molecules.
 * Copyright (C) 2001 Jens Finke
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
#ifndef _ATOMIX_LEVEL_MANAGER_H_
#define _ATOMIX_LEVEL_MANAGER_H_

#include <glib-object.h>
#include "level.h"

G_BEGIN_DECLS

#define LEVEL_MANAGER_TYPE (ATOMIX_TYPE_LEVEL_MANAGER)
#define ATOMIX_TYPE_LEVEL_MANAGER (level_manager_get_type ())
G_DECLARE_FINAL_TYPE (LevelManager, level_manager, ATOMIX, LEVEL_MANAGER, GObject)
#define LEVEL_MANAGER(o) ATOMIX_LEVEL_MANAGER (o)
#define IS_LEVEL_MANAGER(o) ATOMIX_IS_LEVEL_MANAGER (o)



LevelManager *level_manager_new (void);

void level_manager_init_levels (LevelManager * lm);

Level *level_manager_get_next_level (LevelManager * lm,
				     Level * current_level);

GList *level_manager_get_available_levels (LevelManager * lm);

gboolean level_manager_is_last_level (LevelManager * lm, Level * level);

guint level_manager_get_n_levels (LevelManager * lm);

Level *level_manager_get_level (LevelManager * lm, guint index);

gint level_manager_get_level_index (LevelManager * lm, Level * level);

G_END_DECLS

#endif /* _ATOMIX_LEVEL_MANAGER_H_ */
