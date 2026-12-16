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

#ifndef _ATOMIX_THEME_MANAGER_H_
#define _ATOMIX_THEME_MANAGER_H_

#include <glib-object.h>
#include "theme.h"

G_BEGIN_DECLS

#define THEME_MANAGER_TYPE (ATOMIX_TYPE_THEME_MANAGER)
#define ATOMIX_TYPE_THEME_MANAGER (theme_manager_get_type ())
G_DECLARE_FINAL_TYPE (ThemeManager, theme_manager, ATOMIX, THEME_MANAGER, GObject)
#define THEME_MANAGER(o) ATOMIX_THEME_MANAGER (o)
#define IS_THEME_MANAGER(o) ATOMIX_IS_THEME_MANAGER (o)



ThemeManager *theme_manager_new (void);

void theme_manager_init_themes (ThemeManager * tm);

Theme *theme_manager_get_theme (ThemeManager * tm, const gchar * theme_name);

GList *theme_manager_get_available_themes (ThemeManager * tm);

G_END_DECLS

#endif /* _ATOMIX_THEME_MANAGER_H_ */
