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

#ifndef _ATOMIX_PLAY_FIELD_H
#define _ATOMIX_PLAY_FIELD_H

#include <glib-object.h>
#include <stdlib.h>
#include "tile.h"
#include "theme.h"

G_BEGIN_DECLS

#define PLAYFIELD_TYPE (ATOMIX_TYPE_PLAYFIELD)
#define ATOMIX_TYPE_PLAYFIELD (playfield_get_type ())
G_DECLARE_FINAL_TYPE (PlayField, playfield, ATOMIX, PLAYFIELD, GObject)
#define PLAYFIELD(o) ATOMIX_PLAYFIELD (o)
#define IS_PLAYFIELD(o) ATOMIX_IS_PLAYFIELD (o)
#define PLAYFIELD_GET_CLASS(o)(G_TYPE_INSTANCE_GET_CLASS ((o), PLAYFIELD_TYPE, PlayFieldClass))




PlayField *playfield_new (void);

guint playfield_get_n_rows (PlayField * pf);

guint playfield_get_n_cols (PlayField * pf);

void playfield_add_row (PlayField * pf);

void playfield_add_column (PlayField * pf);

Tile *playfield_get_tile (PlayField * pf, guint row, guint col);

void playfield_set_tile (PlayField * pf, guint row, guint col, Tile * tile);

void playfield_set_matrix_size (PlayField * pf, guint n_rows, guint n_cols);

PlayField *playfield_strip (PlayField * pf);

PlayField *playfield_copy (PlayField * pf);

Tile *playfield_clear_tile (PlayField * pf, guint row, guint col);

void playfield_swap_tiles (PlayField * pf, guint src_row, guint src_col,
			   guint dest_row, guint dest_col);

void playfield_print (PlayField * pf);

void playfield_clear (PlayField * pf);

PlayField *playfield_generate_environment (PlayField * pf, Theme * theme);

PlayField *playfield_generate_shadow (PlayField * pf);

void
playfield_parser_start_element (GMarkupParseContext  *context,
                                const gchar          *element_name,
                                const gchar         **attribute_names,
                                const gchar         **attribute_values,
                                gpointer              user_data,
                                GError              **error);

void
playfield_parser_text (GMarkupParseContext  *context,
                       const gchar          *text,
                       gsize                text_len,
                       gpointer              user_data,
                       GError              **error);

void
playfield_parser_end_element (GMarkupParseContext  *context,
                              const gchar          *element_name,
                              gpointer              user_data,
                              GError              **error);

G_END_DECLS

#endif /* _ATOMIX_PLAY_FIELD_H */
