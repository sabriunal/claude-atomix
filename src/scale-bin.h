/* Atomix -- a little puzzle game about atoms and molecules.
 * Copyright (C) 2026 Sabri Ünal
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

#ifndef _ATOMIX_SCALE_BIN_H_
#define _ATOMIX_SCALE_BIN_H_

#include <gtk/gtk.h>

G_BEGIN_DECLS

/* A container that shows its child at the child's natural size, scaled up
 * or down proportionally to fill the space it is given. Input is mapped
 * through the same transformation, so the child needs no changes. */
#define ATOMIX_TYPE_SCALE_BIN (atomix_scale_bin_get_type ())
G_DECLARE_FINAL_TYPE (AtomixScaleBin, atomix_scale_bin, ATOMIX, SCALE_BIN, GtkWidget)

GtkWidget *atomix_scale_bin_new (void);

GtkWidget *atomix_scale_bin_get_child (AtomixScaleBin *self);

void atomix_scale_bin_set_child (AtomixScaleBin *self, GtkWidget *child);

G_END_DECLS

#endif /* _ATOMIX_SCALE_BIN_H_ */
