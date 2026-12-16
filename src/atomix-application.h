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
#include "level-manager.h"
#include "theme.h"

G_BEGIN_DECLS

/* the parts of the application its window uses */

LevelManager *atomix_app_get_level_manager (void);

Theme *atomix_app_get_theme (void);

GSettings *atomix_app_get_settings (void);

void atomix_app_add_score (guint score);

void atomix_app_show_scores (void);

G_END_DECLS

#endif /* _ATOMIX_APPLICATION_H_ */
