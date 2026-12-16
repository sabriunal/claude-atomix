/* -*- tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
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

#include <glib.h>
#include <stdlib.h>

#include "theme-manager.h"
#include "theme-private.h"
#include "xml-util.h"

/* where the themes that come with Atomix are */
#define THEME_RESOURCE_URI "resource://" RESOURCE_PATH "/themes"

static void search_themes_in_dir (ThemeManager *tm, GFile *dir);
static void add_theme (ThemeManager *tm, gchar *themename, const gchar *dir_uri);
static void add_theme_to_list (gchar *key, gpointer value, GList **list);
static Theme *load_theme (const gchar *theme_dir);
static gchar *lookup_theme_name (const gchar *theme_dir);

static void theme_manager_finalize (GObject *object);

struct _ThemeManager
{
  GObject parent_instance;

  gboolean initialized;
  GHashTable *themes;
};

/* the URI of an image of the theme, from its path relative to the
 * theme directory, which may lead to another theme like "../default" */
static gchar *resolve_image (Theme *theme, const gchar *src)
{
  g_autoptr (GFile) dir = g_file_new_for_uri (theme->path);
  g_autoptr (GFile) file = g_file_resolve_relative_path (dir, src != NULL ? src : "");

  return g_file_get_uri (file);
}

static void
theme_parser_start_element (GMarkupParseContext  *context,
                            const gchar          *element_name,
                            const gchar         **attribute_names,
                            const gchar         **attribute_values,
                            gpointer              user_data,
                            GError              **error)
{
  const gchar *prop_value;
  Theme *theme = THEME (user_data);

  if (!g_strcmp0 (element_name, "theme")) {
    prop_value = get_attribute_value ("name", attribute_names, attribute_values);
    theme->name = g_strdup (prop_value);
  } else if (!g_strcmp0 (element_name, "icon")) {
    gchar *src;
    cairo_surface_t *image;
    gint alpha = 255;

    src = resolve_image (theme, get_attribute_value ("src", attribute_names, attribute_values));

    prop_value = get_attribute_value ("alpha", attribute_names, attribute_values);

    if (prop_value != NULL)
      alpha = CLAMP (atoi (prop_value), 0, 255);

    if (theme->tile_width == 0) {
      /* the first image gives the size of the tiles */
      image = theme_load_image_file (src, 0, 0);
      if (image != NULL) {
        theme->tile_width = cairo_image_surface_get_width (image);
        theme->tile_height = cairo_image_surface_get_height (image);
        cairo_surface_destroy (image);
      }
    }

    theme_add_image (theme, src, alpha);

    g_free (src);
  } else if (!g_strcmp0 (element_name, "bgcolor")) {
    /* handle background color */
    prop_value = get_attribute_value ("color", attribute_names, attribute_values);
    gdk_rgba_parse (&(theme->bg_color), prop_value);
  } else if (!g_strcmp0 (element_name, "bgcolor_rgb")) {
    /* handle rgb color node */
    prop_value = get_attribute_value ("red", attribute_names, attribute_values);
    theme->bg_color.red = (atof (prop_value) / 255.0) * 65536;
    prop_value = get_attribute_value ("blue", attribute_names, attribute_values);
    theme->bg_color.blue = (atof (prop_value) / 255.0) * 65536;
    prop_value = get_attribute_value ("green", attribute_names, attribute_values);
    theme->bg_color.green = (atof (prop_value) / 255.0) * 65536;
  } else if (!g_strcmp0 (element_name, "decor")) {
    gchar *src;
    const gchar *base;
    GQuark base_id;
    GQuark decor_id;
    gint alpha = 255;

    src = resolve_image (theme, get_attribute_value ("src", attribute_names, attribute_values));

    prop_value = get_attribute_value ("alpha", attribute_names, attribute_values);
    if (prop_value != NULL) {
      alpha = CLAMP (atoi (prop_value), 0, 255);
    }

    decor_id = theme_add_image (theme, src, alpha);
    g_free (src);

    base = get_attribute_value ("base", attribute_names, attribute_values);
    if (base == NULL)
      return;

    base_id = g_quark_from_string (base);
    theme_add_image_decoration (theme, base_id, decor_id);
  }
}

static GMarkupParser theme_parser =
{
  theme_parser_start_element,
  NULL,
  NULL,
  NULL,
  xml_parser_log_error
};

G_DEFINE_FINAL_TYPE (ThemeManager, theme_manager, G_TYPE_OBJECT)

/*=================================================================
 
  Theme_Manager creation, initialisation and clean up

  ---------------------------------------------------------------*/

static void theme_manager_class_init (ThemeManagerClass *klass)
{
  G_OBJECT_CLASS (klass)->finalize = theme_manager_finalize;
}

static void theme_manager_init (ThemeManager *tm)
{
  tm->themes = g_hash_table_new_full ((GHashFunc) g_str_hash,
					(GCompareFunc) g_str_equal,
					(GDestroyNotify) g_free,
					(GDestroyNotify) g_free);
}

static void theme_manager_finalize (GObject *object)
{
  ThemeManager *tm = THEME_MANAGER (object);
  g_hash_table_destroy (tm->themes);

  G_OBJECT_CLASS (theme_manager_parent_class)->finalize (object);
}

ThemeManager *theme_manager_new (void)
{
  ThemeManager *tm;

  tm = THEME_MANAGER (g_object_new (THEME_MANAGER_TYPE, NULL));
  return tm;
}

void theme_manager_init_themes (ThemeManager *tm)
{
  g_autoptr (GFile) user_dir = NULL;
  g_autoptr (GFile) resource_dir = NULL;

  g_return_if_fail (IS_THEME_MANAGER (tm));
  g_return_if_fail (!tm->initialized);

  /* the themes of the user come first, and take the place of the themes
   * of Atomix with the same name */
  user_dir = g_file_new_build_filename (g_get_home_dir (), ".atomix", "themes", NULL);
  search_themes_in_dir (tm, user_dir);

  resource_dir = g_file_new_for_uri (THEME_RESOURCE_URI);
  search_themes_in_dir (tm, resource_dir);

  if (g_hash_table_size (tm->themes) == 0)
    g_warning ("No themes found.");

  tm->initialized = TRUE;
}

/* adds the themes found in the directory: each one is a directory of
 * its own, with a file named "theme" in it */
static void search_themes_in_dir (ThemeManager *tm, GFile *dir)
{
  g_autoptr (GFileEnumerator) children = NULL;

  children = g_file_enumerate_children (dir, G_FILE_ATTRIBUTE_STANDARD_TYPE,
                                        G_FILE_QUERY_INFO_NONE, NULL, NULL);
  if (children == NULL)
    return;

  while (TRUE)
    {
      GFileInfo *info;
      GFile *child;
      g_autofree gchar *uri = NULL;
      g_autofree gchar *themename = NULL;

      if (!g_file_enumerator_iterate (children, &info, &child, NULL, NULL) || info == NULL)
        break;

      if (g_file_info_get_file_type (info) != G_FILE_TYPE_DIRECTORY)
        continue;

      uri = g_file_get_uri (child);
      themename = lookup_theme_name (uri);
      if (themename != NULL)
        add_theme (tm, themename, uri);
    }
}

static void add_theme (ThemeManager *tm, gchar *themename, const gchar *dir_uri)
{
  g_return_if_fail (IS_THEME_MANAGER (tm));
  g_return_if_fail (themename != NULL);
  g_return_if_fail (dir_uri != NULL);

  /* don't add a theme twice */
  if (g_hash_table_lookup (tm->themes, themename) == NULL)
    g_hash_table_insert (tm->themes, g_strdup (themename), g_strdup (dir_uri));
}

GList *theme_manager_get_available_themes (ThemeManager *tm)
{
  GList *list = NULL;

  g_return_val_if_fail (IS_THEME_MANAGER (tm), NULL);

  g_hash_table_foreach (tm->themes, (GHFunc) add_theme_to_list, &list);

  return list;
}

static void add_theme_to_list (gchar *key, gpointer value, GList **list)
{
  *list =
    g_list_insert_sorted (*list, key, (GCompareFunc) g_ascii_strcasecmp);
}

/* =======================================================================
  
                      Theme loading stuff

  ======================================================================== */

Theme *theme_manager_get_theme (ThemeManager *tm, const gchar *theme_name)
{
  Theme *theme;
  gchar *theme_dir;

  g_return_val_if_fail (IS_THEME_MANAGER (tm), NULL);
  g_return_val_if_fail (tm->initialized, NULL);

  theme_dir = g_hash_table_lookup (tm->themes, theme_name);
  if (theme_dir == NULL)
    return NULL;

  theme = load_theme (theme_dir);

  return theme;
}

/* loads the theme in the directory with the given URI */
static Theme *load_theme (const gchar *theme_dir)
{
  g_autoptr (GFile) dir = NULL;
  g_autoptr (GFile) theme_file = NULL;
  g_autofree gchar *theme_contents = NULL;
  g_autoptr (GError) error = NULL;
  gsize theme_length;
  GMarkupParseContext *parse_context;
  Theme *theme;

  g_return_val_if_fail (theme_dir != NULL, NULL);

  dir = g_file_new_for_uri (theme_dir);
  theme_file = g_file_get_child (dir, "theme");

  if (!g_file_load_contents (theme_file, NULL, &theme_contents, &theme_length, NULL, &error))
    {
      if (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND))
        g_warning ("Couldn’t read the theme in %s: %s", theme_dir, error->message);
      return NULL;
    }

  theme = theme_new ();
  theme->path = g_strdup (theme_dir);
  parse_context = g_markup_parse_context_new (&theme_parser,
                                              G_MARKUP_TREAT_CDATA_AS_TEXT,
                                              theme,
                                              NULL);
  g_markup_parse_context_parse (parse_context, theme_contents, theme_length, NULL);
  g_markup_parse_context_unref (parse_context);

  return theme;
}

/* the name of the theme in the directory with the given URI, or NULL */
static gchar *lookup_theme_name (const gchar *theme_dir)
{
  Theme *theme = load_theme (theme_dir);
  gchar *name;

  if (theme == NULL)
    return NULL;

  name = g_strdup (theme_get_name (theme));
  g_object_unref (theme);

  return name;
}
