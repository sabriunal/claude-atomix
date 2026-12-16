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


#include "config.h"

#include "level-manager.h"
#include "level-private.h"
#include "xml-util.h"

/* where the levels that come with Atomix are */
#define LEVEL_RESOURCE_URI "resource://" RESOURCE_PATH "/level"

static void search_level_in_dir (LevelManager *lm, GFile *dir);
static gchar *lookup_level_name (const gchar *uri);
static void add_level (LevelManager *lm, gchar *levelname, const gchar *uri);
static Level *load_level (const gchar *uri);

static void level_manager_finalize (GObject *object);

struct _LevelManager
{
  GObject parent_instance;

  gboolean initialized;
  GList *level_seq;
  GHashTable *levels;
};

G_DEFINE_FINAL_TYPE (LevelManager, level_manager, G_TYPE_OBJECT)

/*=================================================================
 
  Level_Manager creation, initialisation and clean up

  ---------------------------------------------------------------*/

static void level_manager_class_init (LevelManagerClass *klass)
{
  G_OBJECT_CLASS (klass)->finalize = level_manager_finalize;
}

static void level_manager_init (LevelManager *tm)
{
  tm->levels = g_hash_table_new_full ((GHashFunc) g_str_hash,
					(GCompareFunc) g_str_equal,
					(GDestroyNotify) g_free,
					(GDestroyNotify) g_free);
}

static void level_manager_finalize (GObject *object)
{
  LevelManager *tm = LEVEL_MANAGER (object);
  g_hash_table_destroy (tm->levels);
  g_list_free_full (tm->level_seq, g_free);

  G_OBJECT_CLASS (level_manager_parent_class)->finalize (object);
}

LevelManager *level_manager_new (void)
{
  LevelManager *lm;
  lm = LEVEL_MANAGER (g_object_new (LEVEL_MANAGER_TYPE, NULL));
  return lm;
}

/*=================================================================
 
  Level_Manager level sequence parsing

  ---------------------------------------------------------------*/
static void
sequence_parser_start_element (GMarkupParseContext  *context,
                               const gchar          *element_name,
                               const gchar         **attribute_names,
                               const gchar         **attribute_values,
                               gpointer              user_data,
                               GError              **error)
{
  const gchar *prop_value;
  LevelManager *lm = LEVEL_MANAGER (user_data);

  if (!g_strcmp0 (element_name, "level")) {
    prop_value = get_attribute_value ("name", attribute_names, attribute_values);
    lm->level_seq = g_list_append (lm->level_seq, 
                                     g_strdup (prop_value));
  } else if (g_strcmp0 (element_name, "levelsequence") && 
             g_strcmp0 (element_name, "text")) {
    g_warning ("Ignoring sequence xml tag: %s", element_name);
  }
}

static GMarkupParser sequence_parser =
{
  sequence_parser_start_element,
  NULL,
  NULL,
  NULL,
  xml_parser_log_error
};

static void create_level_sequence (LevelManager *lm, GFile *file)
{
  g_autofree gchar *sequence_contents = NULL;
  gsize sequence_length;
  g_autoptr (GError) error = NULL;
  GMarkupParseContext *parse_context;

  g_return_if_fail (IS_LEVEL_MANAGER (lm));

  if (!g_file_load_contents (file, NULL, &sequence_contents, &sequence_length, NULL, &error))
    {
      g_warning ("Couldn’t read the level sequence: %s", error->message);
      return;
    }

  parse_context = g_markup_parse_context_new (&sequence_parser,
                                              G_MARKUP_TREAT_CDATA_AS_TEXT,
                                              lm,
                                              NULL);
  g_markup_parse_context_parse (parse_context, sequence_contents, sequence_length, NULL);
  g_markup_parse_context_unref (parse_context);
}

void level_manager_init_levels (LevelManager *lm)
{
  g_autoptr (GFile) resource_dir = g_file_new_for_uri (LEVEL_RESOURCE_URI);
  g_autoptr (GFile) user_dir = NULL;

  g_return_if_fail (IS_LEVEL_MANAGER (lm));
  g_return_if_fail (!lm->initialized);

  /* load the sequence of the levels */

  if (g_list_length (lm->level_seq) == 0)
    {
      g_autoptr (GFile) sequence_file = g_file_get_child (resource_dir, "sequence");

      create_level_sequence (lm, sequence_file);

      if (g_list_length (lm->level_seq) == 0)
	{
	  g_warning ("Couldn’t find level sequence description.");
	}
    }

  /* search for all levels: those of the user come first, and take the
   * place of the levels of Atomix with the same name */
  user_dir = g_file_new_build_filename (g_get_home_dir (), ".atomix", "level", NULL);
  search_level_in_dir (lm, user_dir);
  search_level_in_dir (lm, resource_dir);

  if (g_hash_table_size (lm->levels) == 0)
    g_warning ("No level found.");

  lm->initialized = TRUE;
}

gboolean level_manager_is_last_level (LevelManager *lm, Level *level)
{
  GList *last;

  g_return_val_if_fail (IS_LEVEL_MANAGER (lm), TRUE);
  g_return_val_if_fail (lm->initialized, TRUE);
  g_return_val_if_fail (IS_LEVEL (level), TRUE);

  last = g_list_last (lm->level_seq);
  if (last == NULL)
    return TRUE;

  return !g_ascii_strcasecmp ((gchar *) last->data, level_get_name (level));
}

/* adds the levels found in the directory, which need not exist */
static void search_level_in_dir (LevelManager *lm, GFile *dir)
{
  g_autoptr (GFileEnumerator) children = NULL;

  g_return_if_fail (IS_LEVEL_MANAGER (lm));

  children = g_file_enumerate_children (dir, G_FILE_ATTRIBUTE_STANDARD_NAME,
                                        G_FILE_QUERY_INFO_NONE, NULL, NULL);
  if (children == NULL)
    return;

  while (TRUE)
    {
      GFileInfo *info;
      GFile *child;
      g_autofree gchar *uri = NULL;
      g_autofree gchar *levelname = NULL;

      if (!g_file_enumerator_iterate (children, &info, &child, NULL, NULL) || info == NULL)
        break;

      /* the level sequence is kept in the same directory */
      if (g_ascii_strcasecmp ("sequence", g_file_info_get_name (info)) == 0)
        continue;

      uri = g_file_get_uri (child);
      levelname = lookup_level_name (uri);
      if (levelname != NULL)
        add_level (lm, levelname, uri);
    }
}

static void add_level (LevelManager *lm, gchar *levelname, const gchar *uri)
{
  g_return_if_fail (IS_LEVEL_MANAGER (lm));
  g_return_if_fail (levelname != NULL);
  g_return_if_fail (uri != NULL);

  /* don't add a level twice */
  if (g_hash_table_lookup (lm->levels, levelname) == NULL)
    g_hash_table_insert (lm->levels, g_strdup (levelname), g_strdup (uri));
}

Level *level_manager_get_next_level (LevelManager *lm, Level *current_level)
{
  gchar *levelname = NULL;
  gchar *uri = NULL;
  Level *level = NULL;

  g_return_val_if_fail (IS_LEVEL_MANAGER (lm), NULL);
  g_return_val_if_fail (lm->initialized, NULL);

  if (g_list_length (lm->level_seq) == 0)
    return NULL;

  if (current_level == NULL)
    {
      levelname = (gchar *) g_list_first (lm->level_seq)->data;
    }
  else
    {
      GList *result;
      result =
	g_list_find_custom (lm->level_seq, level_get_name (current_level),
			    (GCompareFunc) g_ascii_strcasecmp);
      if (result != NULL)
	{
	  result = result->next;
	  if (result != NULL)
	    levelname = (gchar *) result->data;
	}
    }

  if (levelname != NULL)
    {
      uri = g_hash_table_lookup (lm->levels, levelname);
      if (uri != NULL)
        level = load_level (uri);
    }

  return level;
}

guint level_manager_get_n_levels (LevelManager *lm)
{
  g_return_val_if_fail (IS_LEVEL_MANAGER (lm), 0);

  return g_list_length (lm->level_seq);
}

Level *level_manager_get_level (LevelManager *lm, guint index)
{
  const gchar *levelname;
  const gchar *uri;

  g_return_val_if_fail (IS_LEVEL_MANAGER (lm), NULL);
  g_return_val_if_fail (lm->initialized, NULL);

  levelname = g_list_nth_data (lm->level_seq, index);
  if (levelname == NULL)
    return NULL;

  uri = g_hash_table_lookup (lm->levels, levelname);
  if (uri == NULL)
    return NULL;

  return load_level (uri);
}

gint level_manager_get_level_index (LevelManager *lm, Level *level)
{
  GList *result;

  g_return_val_if_fail (IS_LEVEL_MANAGER (lm), -1);
  g_return_val_if_fail (IS_LEVEL (level), -1);

  result = g_list_find_custom (lm->level_seq, level_get_name (level),
                               (GCompareFunc) g_ascii_strcasecmp);
  if (result == NULL)
    return -1;

  return g_list_position (lm->level_seq, result);
}

static void add_level_to_list (gchar *key, gpointer value, GList **list)
{
  *list =
    g_list_insert_sorted (*list, key, (GCompareFunc) g_ascii_strcasecmp);
}

GList *level_manager_get_available_levels (LevelManager *lm)
{
  GList *list = NULL;

  g_return_val_if_fail (IS_LEVEL_MANAGER (lm), NULL);

  g_hash_table_foreach (lm->levels, (GHFunc) add_level_to_list, &list);

  return list;
}

/*=================================================================

  Level_Manager level parsing

  ---------------------------------------------------------------*/

static GMarkupParser level_parser =
{
  level_parser_start_element,
  level_parser_end_element,
  NULL,
  NULL,
  xml_parser_log_error
};

static gchar *lookup_level_name (const gchar *uri)
{
  gchar *name = NULL;
  Level *level = NULL;

  g_return_val_if_fail (uri != NULL, NULL);

  level = load_level (uri);
  if (level == NULL)
    return NULL;

  name = g_strdup (level_get_name (level));
  g_object_unref (level);

  return name;
}

static Level *load_level (const gchar *uri)
{
  g_autoptr (GFile) level_file = NULL;
  g_autofree gchar *level_contents = NULL;
  g_autoptr (GError) error = NULL;
  gsize level_length;
  GMarkupParseContext *parse_context;
  Level *level;

  g_return_val_if_fail (uri != NULL, NULL);

  level_file = g_file_new_for_uri (uri);
  if (!g_file_load_contents (level_file, NULL, &level_contents, &level_length, NULL, &error))
    {
      g_warning ("Couldn’t read the level %s: %s", uri, error->message);
      return NULL;
    }

  level = level_new ();
  parse_context = g_markup_parse_context_new (&level_parser,
                                              G_MARKUP_TREAT_CDATA_AS_TEXT,
                                              level,
                                              NULL);
  g_markup_parse_context_parse (parse_context, level_contents, level_length, NULL);
  g_markup_parse_context_unref (parse_context);

  return level;
}
