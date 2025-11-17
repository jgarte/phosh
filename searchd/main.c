/*
 * Copyright (C) 2025 Phosh.mobi e.V.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Author: Gotam Gorabh <gautamy672@gmail.com>
 */

#include <glib-unix.h>

#include "searchd.h"

static gboolean
on_shutdown_signal (gpointer user_data)
{
  GApplication *app = G_APPLICATION (user_data);

  g_debug ("Exiting gracefully.");

  g_application_release (app);

  return G_SOURCE_REMOVE;
}


int
main (int argc, char *argv[])
{
  g_autoptr (PhoshSearchApplication) app = NULL;

  app = phosh_search_application_new ("mobi.phosh.Shell.Search", G_APPLICATION_IS_SERVICE);

  g_unix_signal_add (SIGTERM, on_shutdown_signal, app);
  g_unix_signal_add (SIGINT, on_shutdown_signal, app);

  return g_application_run (G_APPLICATION (app), argc, argv);
}
