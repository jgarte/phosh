/*
 * Copyright (C) 2025 Phosh.mobi e.V.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Author: Gotam Gorabh <gautamy672@gmail.com>
 */

#include "searchd/searchd.c"
#include "search/search-client.c"
#include <glib.h>
#include <gio/gio.h>

typedef struct {
  PhoshSearchClient *client;
  GMainLoop *mainloop;
  gboolean query_finished;
  gboolean get_last_results;
  gboolean source_results_changed;
  GVariant *last_results;
} TestFixture;


static void
got_client (GObject *source, GAsyncResult *result, gpointer user_data)
{
  g_autoptr (GError) error = NULL;
  TestFixture *fixture = user_data;

  fixture->client = phosh_search_client_new_finish (source, result, &error);

  g_assert_no_error (error);
  g_main_loop_quit (fixture->mainloop);
}


static void
fixture_setup (TestFixture *fixture, gconstpointer unused)
{
  g_assert_null (fixture->mainloop);
  fixture->mainloop = g_main_loop_new (NULL, FALSE);
  phosh_search_client_new (NULL, got_client, (gpointer)fixture);
  g_main_loop_run (fixture->mainloop);
}


static void
fixture_teardown (TestFixture *fixture, gconstpointer unused)
{
  g_clear_object (&fixture->client);
  g_clear_pointer (&fixture->mainloop, g_main_loop_unref);
  g_clear_pointer (&fixture->last_results, g_variant_unref);
}


static void
test_searchd_client_connection (TestFixture *fixture, gconstpointer unused)
{
  g_assert_nonnull (fixture->client);
}

static void
on_client_query_finished (PhoshSearchClient *client, gpointer user_data)
{
  TestFixture *fixture = user_data;
  fixture->query_finished = TRUE;
  g_main_loop_quit (fixture->mainloop);
}

static void
got_client_query (GObject *source, GAsyncResult *result, gpointer user_data)
{
  g_autoptr (GError) error = NULL;
  
  phosh_search_client_query_finish (PHOSH_SEARCH_CLIENT (source), result, &error);

  g_assert_no_error (error);
}


static void
test_searchd_client_query (TestFixture *fixture, gconstpointer unused)
{
  g_assert_nonnull (fixture->client);
  fixture->query_finished = FALSE;
  
  g_signal_connect (fixture->client, "query-finished", G_CALLBACK (on_client_query_finished), fixture);
  
  phosh_search_client_query (fixture->client, "test", got_client_query, fixture);
  g_main_loop_run (fixture->mainloop);
  
  g_assert_true (fixture->query_finished);
}


static void
on_client_get_last_results (GObject *source, GAsyncResult *result, gpointer user_data)
{
  g_autoptr (GError) error = NULL;
  TestFixture *fixture = user_data;
  fixture->last_results = phosh_search_client_get_last_results_finish (PHOSH_SEARCH_CLIENT (source), result, &error);
  fixture->get_last_results = TRUE;
  g_assert_no_error (error);
  g_main_loop_quit (fixture->mainloop);
}


static void
test_searchd_client_get_last_results (TestFixture *fixture, gconstpointer unused)
{
  g_assert_nonnull (fixture->client);
  fixture->query_finished = FALSE;
  fixture->get_last_results = FALSE;
  fixture->last_results = NULL;

  g_signal_connect (fixture->client, "query-finished", G_CALLBACK (on_client_query_finished), fixture);

  phosh_search_client_query (fixture->client, "test", got_client_query, fixture);
 
  g_main_loop_run (fixture->mainloop);

  g_assert_true (fixture->query_finished);

  phosh_search_client_get_last_results (fixture->client, on_client_get_last_results, fixture);
  g_main_loop_run (fixture->mainloop);

  g_assert_true (fixture->query_finished);
  g_assert_true (fixture->get_last_results);
  g_assert_nonnull (fixture->last_results);
}


static void
on_client_source_results_changed (PhoshSearchClient *client,
                                  const char        *source_id,
                                  GPtrArray         *results,
                                  gpointer           user_data)
{
  TestFixture *fixture = user_data;
  fixture->source_results_changed = TRUE;
  g_main_loop_quit (fixture->mainloop);
}


static void
test_searchd_client_source_results_changed (TestFixture *fixture, gconstpointer unused)
{
  g_print ("[DEBUG] Inside %s\n", __func__);
  g_assert_nonnull (fixture->client);
  fixture->source_results_changed = FALSE;

  g_signal_connect (fixture->client, "source-results-changed", G_CALLBACK (on_client_source_results_changed), fixture);

  phosh_search_client_query (fixture->client, "sys", got_client_query, fixture);
  g_main_loop_run (fixture->mainloop);

  g_assert_false (fixture->source_results_changed);

  phosh_search_client_query (fixture->client, "temp", got_client_query, fixture);

  g_assert_true (fixture->source_results_changed);
}


static void
test_searchd_extract_result_ids (TestFixture *fixture, gconstpointer unused)
{
  GVariantBuilder outer;
  GVariantBuilder dict;
  GVariant *results;
  GStrv ids;

  /* --- Case 1: two dicts with id --- */
  g_variant_builder_init (&outer, G_VARIANT_TYPE ("aa{sv}"));

  g_variant_builder_init (&dict, G_VARIANT_TYPE ("a{sv}"));
  g_variant_builder_add (&dict, "{sv}", "id", g_variant_new_string ("foo"));
  g_variant_builder_add_value (&outer, g_variant_builder_end (&dict));

  g_variant_builder_init (&dict, G_VARIANT_TYPE ("a{sv}"));
  g_variant_builder_add (&dict, "{sv}", "id", g_variant_new_string ("bar"));
  g_variant_builder_add_value (&outer, g_variant_builder_end (&dict));

  results = g_variant_builder_end (&outer);

  ids = extract_result_ids (results);
  g_assert_nonnull (ids);
  g_assert_cmpstr (ids[0], ==, "foo");
  g_assert_cmpstr (ids[1], ==, "bar");
  g_assert_null (ids[2]);
  g_strfreev (ids);
  g_variant_unref (results);

  /* --- Case 2: dict without id --- */
  g_variant_builder_init (&outer, G_VARIANT_TYPE ("aa{sv}"));
  g_variant_builder_init (&dict, G_VARIANT_TYPE ("a{sv}"));
  g_variant_builder_add (&dict, "{sv}", "name", g_variant_new_string ("baz"));
  g_variant_builder_add_value (&outer, g_variant_builder_end (&dict));
   
  results = g_variant_builder_end (&outer);

  ids = extract_result_ids (results);
  g_assert_nonnull (ids);
  g_assert_null (ids[0]);
  g_strfreev (ids);
  g_variant_unref (results);

  /* --- Case 3: empty array --- */
  g_variant_builder_init (&outer, G_VARIANT_TYPE ("aa{sv}"));
  results = g_variant_builder_end (&outer);
  ids = extract_result_ids (results);
  
  g_assert_nonnull (ids);
  g_assert_null (ids[0]);
  g_strfreev (ids);
  g_variant_unref (results);
  
  /* --- Case 4: NULL input --- */
  ids = extract_result_ids (NULL);
  g_assert_null (ids);
}


int
main (int argc, char **argv)
{
  g_autoptr(GTestDBus) dbus = NULL;
  g_autofree char *relative = NULL, *servicesdir = NULL;
  const char *display;
  int ret = -1;

  g_test_init (&argc, &argv, NULL);

  dbus = g_test_dbus_new (G_TEST_DBUS_NONE);
  display = g_getenv ("DISPLAY");
  relative = g_test_build_filename (G_TEST_BUILT, "services", NULL);
  servicesdir = g_canonicalize_filename (relative, NULL);

  g_test_dbus_add_service_dir (dbus, servicesdir);
  g_test_dbus_up (dbus);
  g_setenv ("DISPLAY", display, TRUE);

  g_test_add ("/phosh/searchd/extract_result_ids", TestFixture, NULL,
              fixture_setup,
              test_searchd_extract_result_ids,
              fixture_teardown);

  g_test_add ("/phosh/searchd/client_connection", TestFixture, NULL,
              fixture_setup,
              test_searchd_client_connection,
              fixture_teardown);

  g_test_add ("/phosh/searchd/client_query", TestFixture, NULL,
              fixture_setup,
              test_searchd_client_query,
              fixture_teardown);

  g_test_add ("/phosh/searchd/client_get_last_results", TestFixture, NULL,
              fixture_setup,
              test_searchd_client_get_last_results,
              fixture_teardown);

  g_test_add ("/phosh/searchd/client_source_results_changed", TestFixture, NULL,
               fixture_setup,
               test_searchd_client_source_results_changed,
               fixture_teardown);

  ret = g_test_run ();
  g_test_dbus_down (dbus);

  return ret;
}