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

#ifndef _TILE_H_
#define _TILE_H_

#include <glib-object.h>

#define GPOINTER_TO_QUARK(p)  ((GQuark) GPOINTER_TO_INT (p))
#define GQUARK_TO_POINTER(p)  ((gpointer) GINT_TO_POINTER (p))

G_BEGIN_DECLS

#define TILE_TYPE (ATOMIX_TYPE_TILE)
#define ATOMIX_TYPE_TILE (tile_get_type ())
G_DECLARE_FINAL_TYPE (Tile, tile, ATOMIX, TILE, GObject)
#define TILE(o) ATOMIX_TILE (o)
#define IS_TILE(o) ATOMIX_IS_TILE (o)
#define TILE_GET_CLASS(o)(G_TYPE_INSTANCE_GET_CLASS ((o), TILE_TYPE, TileClass))

typedef enum
{
  TILE_TYPE_NONE,
  TILE_TYPE_ATOM,
  TILE_TYPE_WALL,
  TILE_TYPE_FLOOR,
  TILE_TYPE_SHADOW,
  TILE_TYPE_UNKNOWN,
  TILE_TYPE_LAST
} TileType;

typedef enum
{
  TILE_SUB_OVERLAY,
  TILE_SUB_UNDERLAY
} TileSubType;



Tile *tile_new (TileType type);

Tile *tile_copy (Tile * tile);

GSList *tile_get_sub_ids (Tile * tile, TileSubType sub_type);

GQuark tile_get_base_id (Tile * tile);

TileType tile_get_tile_type (Tile * tile);

void tile_add_sub_id (Tile * tile, GQuark id, TileSubType sub_type);

void tile_remove_sub_id (Tile * tile, guint id, TileSubType sub_type);

void tile_remove_all_sub_ids (Tile * tile, TileSubType sub_type);

void tile_set_base_id (Tile * tile, GQuark id);

void tile_set_tile_type (Tile * tile, TileType type);

void tile_print (Tile * tile);

gboolean tile_is_equal (Tile * tile, Tile * comp);

TileType tile_type_from_string (const gchar *str);

void
tile_parser_start_element (GMarkupParseContext  *context,
                           const gchar          *element_name,
                           const gchar         **attribute_names,
                           const gchar         **attribute_values,
                           gpointer              user_data,
                           GError              **error);

void
tile_parser_end_element (GMarkupParseContext  *context,
                         const gchar          *element_name,
                         gpointer              user_data,
                         GError              **error);

G_END_DECLS

#endif /* _TILE_H */
