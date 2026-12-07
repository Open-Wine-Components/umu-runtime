/*
 * umu-runtime-launcher-service — accept IPC requests to create child processes
 *
 * Copyright © 2018 Red Hat, Inc.
 * Copyright © 2020 Collabora Ltd.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.	 See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library. If not, see <http://www.gnu.org/licenses/>.
 *
 * Based on xdg-desktop-portal, flatpak-portal and flatpak-spawn.
 * Authors:
 *       Alexander Larsson <alexl@redhat.com>
 */

#include "config.h"

#include <errno.h>
#include <locale.h>
#include <stdio.h>
#include <sysexits.h>
#include <sys/ioctl.h>
#include <sys/signalfd.h>
#include <sys/socket.h>

#include <glib.h>
#include <glib/gstdio.h>
#include <glib-unix.h>
#include <gio/gio.h>
#include <gio/gunixfdlist.h>

#include "umu-runtime-tools/cli-internal.h"
#include "umu-runtime-tools/env-overlay-internal.h"
#include "umu-runtime-tools/glib-backports-internal.h"
#include "umu-runtime-tools/launcher-internal.h"
#include "umu-runtime-tools/portal-listener-internal.h"
#include "umu-runtime-tools/runtime-internal.h"
#include "umu-runtime-tools/subprocess-internal.h"
#include "umu-runtime-tools/utils-internal.h"
#include "libglnx.h"

/*
 * Purpose:
 * @PURPOSE_UNSPECIFIED: the default
 * @PURPOSE_INSIDE_APP: service is listening inside a pressure-vessel
 *  per-app container
 * @PURPOSE_ALONGSIDE_STEAM: service is listening outside the pressure-vessel
 *  container (alongside the Steam client), but not necessarily on the
 *  host system
 */
typedef enum
{
  PURPOSE_UNSPECIFIED = 0,
  PURPOSE_INSIDE_APP,
  PURPOSE_ALONGSIDE_STEAM,
} Purpose;

/*
 * ExportState:
 * @EXPORT_STATE_STARTING: service is starting up and cannot exit yet
 * @EXPORT_STATE_LISTENING: service is listening on a private socket but
 *  has not yet exported its D-Bus interface on any connections
 * @EXPORT_STATE_EXPORTED: service has exported its D-Bus interface on a
 *  connection, either the session bus or a connection to a private socket
 * @EXPORT_STATE_GONE: service is no longer exporting its D-Bus interface
 *  and will shut down
 *
 * The valid state transitions are from any earlier state to any later state.
 */
typedef enum
{
  EXPORT_STATE_STARTING = 0,
  EXPORT_STATE_LISTENING,
  EXPORT_STATE_EXPORTED,
  EXPORT_STATE_GONE
} ExportState;

typedef enum
{
  PV_LAUNCHER_SERVER_FLAGS_STOP_ON_NAME_LOSS = (1 << 0),
  PV_LAUNCHER_SERVER_FLAGS_STOP_ON_EXIT = (1 << 1),
  PV_LAUNCHER_SERVER_FLAGS_STARTED = (1 << 2),
  PV_LAUNCHER_SERVER_FLAGS_HINT = (1 << 3),
  PV_LAUNCHER_SERVER_FLAGS_NONE = 0,
} PvLauncherServerFlags;

typedef struct
{
  GObject parent;
  SrtPortalListener *listener;
  GStrv child_environ;
  gchar *original_cwd_l;
  GHashTable *client_pid_data_hash;
  PvLauncher1 *launcher;
  GPtrArray *exec_helper;
  char **wrapped_command;
  /* Non-NULL if and only if the main PID is still running */
  char *main_pid_str;
  /* Positive if and only if the main PID has ever been launched.
   * Be careful: if main_pid_str is NULL then this PID might have been
   * reused for an unrelated process. */
  GPid main_pid;
  guint exit_on_readable_id;
  guint signals_id;
  ExportState export_state;
  int exit_status;
  PvLauncherServerFlags flags;
  Purpose purpose;
} PvLauncherServer;

typedef struct
{
  GObjectClass parent;
} PvLauncherServerClass;

#define PV_TYPE_LAUNCHER_SERVER (pv_launcher_server_get_type ())
#define PV_LAUNCHER_SERVER(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), PV_TYPE_LAUNCHER_SERVER, PvLauncherServer))
#define PV_LAUNCHER_SERVER_CLASS(cls) (G_TYPE_CHECK_CLASS_CAST ((cls), PV_TYPE_LAUNCHER_SERVER, PvLauncherServerClass))
#define PV_IS_LAUNCHER_SERVER(obj) (G_TYPE_CHECK_INSTANCE_TYPE ((obj), PV_TYPE_LAUNCHER_SERVER))
#define PV_IS_LAUNCHER_SERVER_CLASS(cls) (G_TYPE_CHECK_CLASS_TYPE ((cls), PV_TYPE_LAUNCHER_SERVER))
#define PV_LAUNCHER_SERVER_GET_CLASS(obj) (G_TYPE_INSTANCE_GET_CLASS((obj), PV_TYPE_LAUNCHER_SERVER, PvLauncherServerClass)
GType pv_launcher_server_get_type (void);

G_DEFINE_TYPE (PvLauncherServer, pv_launcher_server, G_TYPE_OBJECT)
G_DEFINE_AUTOPTR_CLEANUP_FUNC (PvLauncherServer, g_object_unref)

static void pv_launcher_server_terminate_children (PvLauncherServer *self,
                                                   int signum);

static void
pv_launcher_server_init (PvLauncherServer *self)
{
  g_return_if_fail (PV_IS_LAUNCHER_SERVER (self));
  self->exit_status = -1;
  /* umu aliases first, so that the environment saved for child
   * processes below includes them */
  _srt_setenv_apply_umu_aliases ();
  self->child_environ = g_get_environ ();
  _srt_get_current_dirs (NULL, &self->original_cwd_l);
}

static void
pv_launcher_server_set_up_exec_helper (PvLauncherServer *self)
{
  g_autoptr(GError) local_error = NULL;
#ifdef _SRT_MULTIARCH
  g_autoptr(SrtSubprocessRunner) runner = NULL;
#endif

  g_return_if_fail (PV_IS_LAUNCHER_SERVER (self));
  g_return_if_fail (self->exec_helper == NULL);

#ifdef _SRT_MULTIARCH
  runner = _srt_subprocess_runner_new ();
  self->exec_helper = _srt_subprocess_runner_get_helper (runner,
                                                         _SRT_MULTIARCH,
                                                         NULL,
                                                         "exec",
                                                         SRT_HELPER_FLAGS_NONE,
                                                         &local_error);
#else
  g_set_error (&local_error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
               "Multiarch tuple not known at compile-time");
#endif

  if (self->exec_helper != NULL)
    {
      g_ptr_array_add (self->exec_helper, g_strdup ("--compatible-rlimit"));
      g_ptr_array_add (self->exec_helper, g_strdup ("--"));
    }
  else
    {
      _srt_log_warning ("%s", local_error->message);
      self->exec_helper = g_ptr_array_new ();
    }
}

static gboolean
pv_launcher_server_still_alive (PvLauncherServer *self)
{
  /* Don't exit as long as we have subprocesses */
  if (self->client_pid_data_hash != NULL
      && g_hash_table_size (self->client_pid_data_hash) > 0)
    return TRUE;

  if (self->export_state != EXPORT_STATE_GONE)
    return TRUE;

  return FALSE;
}

static void
pv_launcher_server_cancel_event_sources (PvLauncherServer *self)
{
  if (self->exit_on_readable_id > 0)
    {
      g_source_remove (self->exit_on_readable_id);
      self->exit_on_readable_id = 0;
    }

  if (self->signals_id > 0)
    {
      g_source_remove (self->signals_id);
      self->signals_id = 0;
    }
}

static void
pv_launcher_server_dispose (GObject *object)
{
  PvLauncherServer *self = PV_LAUNCHER_SERVER (object);

  pv_launcher_server_cancel_event_sources (self);
  g_clear_object (&self->listener);
  g_clear_pointer (&self->client_pid_data_hash, g_hash_table_unref);
  g_clear_pointer (&self->exec_helper, g_ptr_array_unref);
  g_clear_object (&self->launcher);

  G_OBJECT_CLASS (pv_launcher_server_parent_class)->dispose (object);
}

static void
pv_launcher_server_finalize (GObject *object)
{
  PvLauncherServer *self = PV_LAUNCHER_SERVER (object);

  g_clear_pointer (&self->child_environ, g_strfreev);
  g_clear_pointer (&self->original_cwd_l, g_free);

  G_OBJECT_CLASS (pv_launcher_server_parent_class)->finalize (object);
}

static void
pv_launcher_server_class_init (PvLauncherServerClass *cls)
{
  GObjectClass *object_class = G_OBJECT_CLASS (cls);

  object_class->dispose = pv_launcher_server_dispose;
  object_class->finalize = pv_launcher_server_finalize;
}

static void
skeleton_died_cb (gpointer data)
{
  /* this unref is paired with the ref in pv_launcher_server_export */
  g_autoptr(PvLauncherServer) self = data;

  g_return_if_fail (PV_IS_LAUNCHER_SERVER (self));
  g_debug ("skeleton finalized");
  self->export_state = EXPORT_STATE_GONE;
}

static gboolean
unref_skeleton_in_timeout_cb (gpointer user_data)
{
  PvLauncherServer *self = user_data;

  g_return_val_if_fail (PV_IS_LAUNCHER_SERVER (self), G_SOURCE_REMOVE);
  g_clear_object (&self->launcher);
  return G_SOURCE_REMOVE;
}

static void
pv_launcher_server_stop (PvLauncherServer *self,
                         int terminate_children)
{
  g_return_if_fail (PV_IS_LAUNCHER_SERVER (self));

  if (terminate_children)
    pv_launcher_server_terminate_children (self, terminate_children);

  if (self->listener != NULL)
    _srt_portal_listener_stop_listening (self->listener);

  /* After we've lost the name we drop the main ref on the helper
     so that we'll exit when it drops to zero. However, if there are
     outstanding calls these will keep the refcount up during the
     execution of them. We do the unref on a timeout to make sure
     we're completely draining the queue of (stale) requests.

     If we are exiting because a wrapped command exited, and we are
     listening on a custom GDBusServer rather than on the session bus,
     then it is possible that we never even exported the skeleton. If
     that's the case, then we can short-cut this and just stop the
     main loop - and in fact, we must do that, because skeleton_died_cb()
     will never happen. */
  if (self->export_state == EXPORT_STATE_EXPORTED)
    g_timeout_add_full (G_PRIORITY_DEFAULT, 500, unref_skeleton_in_timeout_cb,
                        g_object_ref (self), g_object_unref);
  else
    self->export_state = EXPORT_STATE_GONE;
}

typedef struct
{
  PvLauncherServer *server;   /* (unowned) to avoid circular ref */
  GDBusConnection *connection;
  GPid pid;
  gchar *client;
  guint child_watch;
  gboolean terminate_after;
} PidData;

static void
pid_data_free (PidData *data)
{
  g_clear_object (&data->connection);
  g_free (data->client);
  g_free (data);
}

static gboolean
kill_process_group_or_process (pid_t pid,
                               int signum,
                               GError **error)
{
  g_return_val_if_fail (pid > 0, FALSE);
  g_return_val_if_fail (error == NULL || *error == NULL, FALSE);

  if (killpg (pid, signum) == 0)
    return TRUE;

  if (errno == ESRCH)
    {
      /* Either @pid is a process that no longer exists, or it is a process
       * that exists but is not a process group leader. Try killing just
       * the process, instead; if that works, assume all is OK. */
      if (kill (pid, signum) == 0)
        return TRUE;

      return glnx_throw_errno_prefix (error,
                                      "killpg(%d, %d): no such process group; "
                                      "kill(%d, %d)",
                                      pid, signum, pid, signum);
    }

  return glnx_throw_errno_prefix (error, "killpg(%d, %d)", pid, signum);
}

static void
pv_launcher_server_terminate_children (PvLauncherServer *self,
                                       int signum)
{
  GHashTableIter iter;
  PidData *pid_data = NULL;
  gpointer value = NULL;

  /* pass the signal on to each process group led by one of our
   * child processes */
  g_hash_table_iter_init (&iter, self->client_pid_data_hash);

  while (g_hash_table_iter_next (&iter, NULL, &value))
    {
      g_autoptr(GError) local_error = NULL;

      pid_data = value;

      if (!kill_process_group_or_process (pid_data->pid, signum, &local_error))
        g_debug ("%s", local_error->message);
    }
}

static void
child_watch_died (GPid     pid,
                  gint     status,
                  gpointer user_data)
{
  PidData *pid_data = user_data;
  g_autoptr(PvLauncherServer) self = g_object_ref (pid_data->server);
  g_autoptr(GVariant) signal_variant = NULL;
  gboolean terminate_after = pid_data->terminate_after;

  g_debug ("Child %d died: wait status %d", pid_data->pid, status);

  if (pid_data->connection != NULL)
    {
      signal_variant = g_variant_ref_sink (g_variant_new ("(uu)", pid, status));
      /* Unlike flatpak-portal, we send this as a broadcast, to avoid it
       * being lost if we're in a sandbox that uses xdg-dbus-proxy,
       * such as Flatpak. */
      g_dbus_connection_emit_signal (pid_data->connection,
                                     NULL,
                                     LAUNCHER_PATH,
                                     LAUNCHER_IFACE,
                                     "ProcessExited",
                                     signal_variant,
                                     NULL);
    }

  /* This frees the pid_data, so be careful */
  g_hash_table_remove (self->client_pid_data_hash, GUINT_TO_POINTER (pid_data->pid));

  if (self->main_pid_str != NULL && pid == self->main_pid)
    g_clear_pointer (&self->main_pid_str, g_free);

  if (terminate_after)
    {
      if (pid == self->main_pid)
        g_debug ("Main pid %d died, terminating...", pid);
      else
        g_debug ("Process %d died and --terminate was requested, terminating...", pid);

      pv_launcher_server_stop (self, SIGTERM);
    }
}

typedef struct
{
  int from;
  int to;
  int final;
} FdMapEntry;

typedef struct
{
  const char *prgname;
  FdMapEntry *fd_map;
  int         fd_map_len;
  gboolean    keep_tty_session;
} ChildSetupData;

/*
 * This function needs to be async-signal safe: see signal-safety(7)
 */
static void
dup2_or_die (const char *prgname,
             int from,
             int to)
{
  if (dup2 (from, to) >= 0)
    return;

  /* We can't use strerror() here because that wouldn't be async-signal safe,
   * and similarly we can't use printf-style functions to substitute
   * `from` or `to` into the message because none of those are
   * async-signal safe. */

  switch (errno)
    {
      case EBADF:
        _srt_async_signal_safe_error (prgname,
                                      "Unable to set up file descriptors: Bad file descriptor",
                                      LAUNCH_EX_FAILED);
        break;    /* not reached */

      case EMFILE:
        _srt_async_signal_safe_error (prgname,
                                      "Unable to set up file descriptors: Too many open files",
                                      LAUNCH_EX_FAILED);
        break;    /* not reached */

      default:
        _srt_async_signal_safe_error (prgname,
                                      "Unable to set up file descriptors",
                                      LAUNCH_EX_FAILED);
    }
}

/*
 * This function needs to be async-signal safe: see signal-safety(7)
 */
static void
child_setup_func (gpointer user_data)
{
  ChildSetupData *data = (ChildSetupData *) user_data;
  FdMapEntry *fd_map = data->fd_map;
  int i;

  g_fdwalk_set_cloexec (3);

  /* Unblock all signals and reset signal disposition to SIG_DFL */
  _srt_child_setup_unblock_signals (NULL);

  for (i = 0; i < data->fd_map_len; i++)
    {
      if (fd_map[i].from != fd_map[i].to)
        {
          dup2_or_die (data->prgname, fd_map[i].from, fd_map[i].to);
          close (fd_map[i].from);
        }
    }

  /* Second pass in case we needed an in-between fd value to avoid conflicts */
  for (i = 0; i < data->fd_map_len; i++)
    {
      if (fd_map[i].to != fd_map[i].final)
        {
          dup2_or_die (data->prgname, fd_map[i].to, fd_map[i].final);
          close (fd_map[i].to);
        }

      /* Ensure we inherit the final fd value */
      _srt_fd_unset_close_on_exec (fd_map[i].final);
    }

  /* We become our own session and process group, because it never makes sense
     to share the flatpak-session-helper dbus activated process group */
  if (!data->keep_tty_session)
    {
      setsid ();
      setpgid (0, 0);

      /* If one of the three standard fds is a terminal, try to make it our
       * controlling terminal. */
      for (i = STDIN_FILENO; i < STDERR_FILENO; i++)
        {
          if (isatty (i) && ioctl (i, TIOCSCTTY, 0) == 0)
            break;
        }
    }
}

static GPtrArray *
pv_launcher_server_wrap_with_exec (PvLauncherServer *self,
                                   const char * const *argv)
{
  g_autoptr(GPtrArray) ret = NULL;

  ret = g_ptr_array_new_full (_srt_strv_length (argv)
                              + self->exec_helper->len,
                              g_free);

  for (size_t i = 0; i < self->exec_helper->len; i++)
    g_ptr_array_add (ret, g_strdup (g_ptr_array_index (self->exec_helper, i)));

  for (size_t i = 0; argv[i] != NULL; i++)
    g_ptr_array_add (ret, g_strdup (argv[i]));

  return g_steal_pointer (&ret);
}

static gboolean
handle_launch (PvLauncher1           *object,
               GDBusMethodInvocation *invocation,
               GUnixFDList           *fd_list,
               const gchar           *arg_cwd_path,
               const gchar *const    *arg_argv,
               GVariant              *arg_fds,
               GVariant              *arg_envs,
               guint                  arg_flags,
               GVariant              *arg_options,
               PvLauncherServer      *self)
{
  g_autoptr(GError) error = NULL;
  g_autoptr(GPtrArray) argv = NULL;
  ChildSetupData child_setup_data = { NULL };
  GPid pid;
  PidData *pid_data;
  gsize i, j, n_fds, n_envs;
  const gint *fds = NULL;
  gint fds_len = 0;
  g_autofree FdMapEntry *fd_map = NULL;
  g_auto(GStrv) env = NULL;
  g_auto(GStrv) unset_env = NULL;
  gint32 max_fd;
  gboolean terminate_after = FALSE;

  g_return_val_if_fail (PV_IS_LAUNCHER_SERVER (self),
                        G_DBUS_METHOD_INVOCATION_UNHANDLED);

  if (fd_list != NULL)
    fds = g_unix_fd_list_peek_fds (fd_list, &fds_len);

  if (*arg_cwd_path == 0)
    arg_cwd_path = NULL;

  if (arg_argv == NULL || *arg_argv == NULL)
    {
      g_dbus_method_invocation_return_error (invocation, G_DBUS_ERROR,
                                             G_DBUS_ERROR_INVALID_ARGS,
                                             "No command given");
      return G_DBUS_METHOD_INVOCATION_HANDLED;
    }

  if ((arg_flags & ~PV_LAUNCH_FLAGS_MASK) != 0)
    {
      g_dbus_method_invocation_return_error (invocation, G_DBUS_ERROR, G_DBUS_ERROR_INVALID_ARGS,
                                             "Unsupported flags enabled: 0x%x", arg_flags & ~PV_LAUNCH_FLAGS_MASK);
      return G_DBUS_METHOD_INVOCATION_HANDLED;
    }

  g_variant_lookup (arg_options, "terminate-after", "b", &terminate_after);

  g_info ("Running spawn command %s", arg_argv[0]);

  n_fds = 0;
  if (fds != NULL)
    n_fds = g_variant_n_children (arg_fds);
  fd_map = g_new0 (FdMapEntry, n_fds);

  child_setup_data.prgname = g_get_prgname ();
  child_setup_data.fd_map = fd_map;
  child_setup_data.fd_map_len = n_fds;

  max_fd = -1;
  for (i = 0; i < n_fds; i++)
    {
      gint32 handle, dest_fd;
      int handle_fd;

      g_variant_get_child (arg_fds, i, "{uh}", &dest_fd, &handle);
      if (handle >= fds_len)
        continue;
      handle_fd = fds[handle];

      fd_map[i].to = dest_fd;
      fd_map[i].from = handle_fd;
      fd_map[i].final = fd_map[i].to;

      max_fd = MAX (max_fd, fd_map[i].to);
      max_fd = MAX (max_fd, fd_map[i].from);
    }

  /* We make a second pass over the fds to find if any "to" fd index
     overlaps an already in use fd (i.e. one in the "from" category
     that are allocated randomly). If a fd overlaps "to" fd then its
     a caller issue and not our fault, so we ignore that. */
  for (i = 0; i < n_fds; i++)
    {
      int to_fd = fd_map[i].to;
      gboolean conflict = FALSE;

      /* At this point we're fine with using "from" values for this
         value (because we handle to==from in the code), or values
         that are before "i" in the fd_map (because those will be
         closed at this point when dup:ing). However, we can't
         reuse a fd that is in "from" for j > i. */
      for (j = i + 1; j < n_fds; j++)
        {
          int from_fd = fd_map[j].from;
          if (from_fd == to_fd)
            {
              conflict = TRUE;
              break;
            }
        }

      if (conflict)
        fd_map[i].to = ++max_fd;
    }

  if (arg_flags & PV_LAUNCH_FLAGS_CLEAR_ENV)
    {
      char *empty[] = { NULL };

      g_debug ("Starting with blank environment");
      env = g_strdupv (empty);
    }
  else
    {
      g_debug ("Starting with inherited environment");
      env = g_strdupv (self->child_environ);
    }

  if (self->main_pid_str != NULL)
    {
      g_debug ("Setting MAINPID=%s", self->main_pid_str);
      env = g_environ_setenv (env, "MAINPID", self->main_pid_str, TRUE);
    }
  else
    {
      g_debug ("Unsetting MAINPID");
      env = g_environ_unsetenv (env, "MAINPID");
    }

  n_envs = g_variant_n_children (arg_envs);
  for (i = 0; i < n_envs; i++)
    {
      const char *var = NULL;
      const char *val = NULL;
      g_variant_get_child (arg_envs, i, "{&s&s}", &var, &val);

      /* Ignore PWD: we special-case that later */
      if (g_strcmp0 (var, "PWD") == 0)
        continue;

      g_debug ("Setting the environment variable %s to %s...", var, val);
      env = g_environ_setenv (env, var, val, TRUE);
    }

  g_variant_lookup (arg_options, "unset-env", "^as", &unset_env);

  for (i = 0; unset_env != NULL && unset_env[i] != NULL; i++)
    {
      /* Again ignore PWD */
      if (g_strcmp0 (unset_env[i], "PWD") == 0)
        continue;

      g_debug ("Unsetting the environment variable %s...", unset_env[i]);
      env = g_environ_unsetenv (env, unset_env[i]);
    }

  {
    g_autofree const char **edit_env = NULL;

    g_variant_lookup (arg_options, "edit-env", "^a&ay", &edit_env);

    if (edit_env != NULL && edit_env[0] != NULL)
      {
        g_autoptr(SrtEnvOverlay) edit_overlay = _srt_env_overlay_new ();

        for (i = 0; edit_env[i] != NULL; i++)
          {
            g_debug ("Editing the environment with \"%s\"...", edit_env[i]);
            if (!_srt_env_overlay_parse_edit_record (edit_overlay, edit_env[i],
                                                     &error))
              {
                g_dbus_method_invocation_return_error (invocation, G_DBUS_ERROR,
                                                       G_DBUS_ERROR_INVALID_ARGS,
                                                       "Invalid edit-env option: %s",
                                                       error->message);
                return G_DBUS_METHOD_INVOCATION_HANDLED;
              }
          }

        /* _srt_env_overlay_apply() resolves each pending edit against
         * whatever value @env already has for that variable -- which by
         * this point already reflects "envs" and "unset-env" -- so no
         * separate "inherit" step is needed here. */
        env = _srt_env_overlay_apply (edit_overlay, env);
      }
  }

  if (arg_cwd_path == NULL)
    {
      g_debug ("Setting PWD to inherited working directory %s", self->original_cwd_l);
      env = g_environ_setenv (env, "PWD", self->original_cwd_l,
                              TRUE);
    }
  else
    {
      g_debug ("Setting PWD to requested working directory %s", arg_cwd_path);
      env = g_environ_setenv (env, "PWD", arg_cwd_path, TRUE);
    }

  /* Wrap it with the exec helper to set a widely compatible fd limit.
   * We don't do this in the child_setup_func because prlimit() is
   * technically not listed as an async-signal-safe function,
   * although in practice it almost certainly is. */
  argv = pv_launcher_server_wrap_with_exec (self, arg_argv);
  g_ptr_array_add (argv, NULL);

  /* We use LEAVE_DESCRIPTORS_OPEN and set CLOEXEC in the child_setup,
   * to work around a deadlock in GLib < 2.60 */
  if (!g_spawn_async_with_pipes (arg_cwd_path,
                                 (gchar **) argv->pdata,
                                 env,
                                 G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD | G_SPAWN_LEAVE_DESCRIPTORS_OPEN,
                                 child_setup_func, &child_setup_data,
                                 &pid,
                                 NULL,
                                 NULL,
                                 NULL,
                                 &error))
    {
      gint code;

      if (g_error_matches (error, G_SPAWN_ERROR, G_SPAWN_ERROR_ACCES))
        code = G_DBUS_ERROR_ACCESS_DENIED;
      else if (g_error_matches (error, G_SPAWN_ERROR, G_SPAWN_ERROR_NOENT))
        code = G_DBUS_ERROR_FILE_NOT_FOUND;
      else
        code = G_DBUS_ERROR_SPAWN_FAILED;

      g_dbus_method_invocation_return_error (invocation, G_DBUS_ERROR, code,
                                             "Failed to start command: %s",
                                             error->message);
      return G_DBUS_METHOD_INVOCATION_HANDLED;
    }

  pid_data = g_new0 (PidData, 1);
  pid_data->server = self;
  pid_data->connection = g_object_ref (g_dbus_method_invocation_get_connection (invocation));
  pid_data->pid = pid;
  pid_data->client = g_strdup (g_dbus_method_invocation_get_sender (invocation));
  pid_data->terminate_after = terminate_after;
  pid_data->child_watch = g_child_watch_add_full (G_PRIORITY_DEFAULT,
                                                  pid,
                                                  child_watch_died,
                                                  pid_data,
                                                  NULL);

  g_debug ("Client Pid is %d", pid_data->pid);

  g_hash_table_replace (self->client_pid_data_hash,
                        GUINT_TO_POINTER (pid_data->pid),
                        pid_data);

  pv_launcher1_complete_launch (object, invocation, NULL, pid);
  return G_DBUS_METHOD_INVOCATION_HANDLED;
}

static gboolean
handle_send_signal (PvLauncher1           *object,
                    GDBusMethodInvocation *invocation,
                    guint                  arg_pid,
                    guint                  arg_signal,
                    gboolean               arg_to_process_group,
                    PvLauncherServer      *self)
{
  g_autoptr(GError) local_error = NULL;
  PidData *pid_data = NULL;

  g_return_val_if_fail (PV_IS_LAUNCHER_SERVER (self),
                        G_DBUS_METHOD_INVOCATION_UNHANDLED);
  g_debug ("SendSignal(%d, %d)", arg_pid, arg_signal);

  pid_data = g_hash_table_lookup (self->client_pid_data_hash,
                                  GUINT_TO_POINTER (arg_pid));
  if (pid_data == NULL ||
      pid_data->connection != g_dbus_method_invocation_get_connection (invocation) ||
      g_strcmp0 (pid_data->client, g_dbus_method_invocation_get_sender (invocation)) != 0)
    {
      g_dbus_method_invocation_return_error (invocation, G_DBUS_ERROR,
                                             G_DBUS_ERROR_UNIX_PROCESS_ID_UNKNOWN,
                                             "No such pid");
      return G_DBUS_METHOD_INVOCATION_HANDLED;
    }

  g_debug ("Sending signal %d to client pid %d", arg_signal, arg_pid);

  if (arg_to_process_group)
    {
      if (!kill_process_group_or_process (pid_data->pid, arg_signal, &local_error))
        g_debug ("%s", local_error->message);
    }
  else
    {
      kill (pid_data->pid, arg_signal);
    }

  pv_launcher1_complete_send_signal (self->launcher, invocation);

  return G_DBUS_METHOD_INVOCATION_HANDLED;
}

static gboolean
handle_terminate (PvLauncher1           *object,
                  GDBusMethodInvocation *invocation,
                  PvLauncherServer      *self)
{
  g_return_val_if_fail (PV_IS_LAUNCHER_SERVER (self),
                        G_DBUS_METHOD_INVOCATION_UNHANDLED);
  pv_launcher1_complete_terminate (object, invocation);
  pv_launcher_server_stop (self, SIGTERM);
  return G_DBUS_METHOD_INVOCATION_HANDLED;
}

static void
name_owner_changed (GDBusConnection *connection,
                    const gchar     *sender_name,
                    const gchar     *object_path,
                    const gchar     *interface_name,
                    const gchar     *signal_name,
                    GVariant        *parameters,
                    gpointer         user_data)
{
  PvLauncherServer *self = user_data;
  const char *name, *from, *to;

  g_return_if_fail (PV_IS_LAUNCHER_SERVER (self));
  g_variant_get (parameters, "(&s&s&s)", &name, &from, &to);

  if (name[0] == ':' &&
      strcmp (name, from) == 0 &&
      strcmp (to, "") == 0)
    {
      GHashTableIter iter;
      PidData *pid_data = NULL;
      gpointer value = NULL;
      GList *list = NULL, *l;

      g_hash_table_iter_init (&iter, self->client_pid_data_hash);
      while (g_hash_table_iter_next (&iter, NULL, &value))
        {
          pid_data = value;

          if (g_strcmp0 (pid_data->client, name) == 0)
            list = g_list_prepend (list, pid_data);
        }

      for (l = list; l; l = l->next)
        {
          g_autoptr(GError) local_error = NULL;

          pid_data = l->data;
          g_debug ("%s dropped off the bus, killing %d", pid_data->client, pid_data->pid);

          if (!kill_process_group_or_process (pid_data->pid, SIGINT, &local_error))
            g_debug ("%s", local_error->message);
        }

      g_list_free (list);
    }
}

static gboolean
argument_needs_quoting (const char *arg)
{
  if (*arg == '\0')
    return TRUE;

  while (*arg != 0)
    {
      char c = *arg;
      if (!g_ascii_isalnum (c) &&
          !(c == '-' || c == '/' || c == '~' ||
            c == ':' || c == '.' || c == '_' ||
            c == '=' || c == '@'))
        return TRUE;
      arg++;
    }
  return FALSE;
}

/*
 * Path to umu-runtime-launch-client, relative to a
 * UmuLinuxRuntime_{soldier,sniper,...} depot
 */
#define LAUNCH_CLIENT_FROM_SLR \
  "pressure-vessel/bin/umu-runtime-launch-client"

/*
 * Path to the umu-runtime-launch-client in the LD_LIBRARY_PATH scout
 * runtime, relative to the home directory
 */
#define LAUNCH_CLIENT_FROM_HOME \
  ".steam/root/ubuntu12_32/steam-runtime/amd64/bin/umu-runtime-launch-client"

/*
 * Return a command that can be pasted into a shell to run the
 * umu-runtime-launch-client.
 */
static gchar *
find_launch_client_shell_quoted (void)
{
  const char *env = g_getenv ("PRESSURE_VESSEL_RUNTIME_BASE");

  /* There's a copy in the Steam container runtime.
   * If set, $PRESSURE_VESSEL_RUNTIME_BASE is a path valid on the host. */
  if (env != NULL)
    {
      g_autofree char *tmp = g_build_filename (env,
                                               LAUNCH_CLIENT_FROM_SLR,
                                               NULL);

      if (g_file_test (tmp, G_FILE_TEST_IS_EXECUTABLE))
        {
          if (argument_needs_quoting (tmp))
            return g_shell_quote (tmp);
          else
            return g_steal_pointer (&tmp);
        }
    }

  /* One of these is probably the Steam container runtime, too.
   * These are all paths valid on the host. */
  env = g_getenv ("STEAM_COMPAT_TOOL_PATHS");

  if (env != NULL)
    {
      g_auto(GStrv) compat_tools = NULL;
      gchar **iter;

      compat_tools = g_strsplit (env, ":", 0);

      for (iter = compat_tools; iter != NULL && *iter != NULL; iter++)
        {
          g_autofree char *tmp = g_build_filename (*iter,
                                                   LAUNCH_CLIENT_FROM_SLR,
                                                   NULL);


          if (g_file_test (tmp, G_FILE_TEST_IS_EXECUTABLE))
            {
              if (argument_needs_quoting (tmp))
                return g_shell_quote (tmp);
              else
                return g_steal_pointer (&tmp);
            }
        }
    }

  /* There's a copy in the LD_LIBRARY_PATH Umu Runtime (or there will be
   * when it gets updated) */
  do
    {
      g_autofree char *tmp = g_build_filename (g_get_home_dir (),
                                               LAUNCH_CLIENT_FROM_HOME,
                                               NULL);


      /* Start the path with ~/ instead of the home directory, to make it
       * a little bit shorter and easier to copy/paste */
      if (g_file_test (tmp, G_FILE_TEST_IS_EXECUTABLE))
        return g_build_filename ("~", LAUNCH_CLIENT_FROM_HOME, NULL);
    }
  while (0);

  /* We specifically don't search PATH where the service is running,
   * because paths that are valid in the container where the service is
   * running are not necessarily valid on the host system where the user
   * will run the client.
   *
   * Similarly, we don't look in the directory containing argv[0], even
   * though there is almost certainly a umu-runtime-launch-client there,
   * again because that path is not necessarily valid on the host system. */

  /* Hope it's in PATH, or if not, that the user can find it somewhere */
  return g_strdup ("umu-runtime-launch-client");
}

static gboolean
pv_launcher_server_finish_startup (PvLauncherServer *self,
                                   GError **error)
{
  if (self->wrapped_command != NULL)
    {
      ChildSetupData child_setup_data = { NULL };
      g_autoptr(GPtrArray) argv = NULL;
      g_autofree FdMapEntry *fd_map = NULL;
      GPid pid = -1;
      PidData *pid_data;

      g_warn_if_fail (self->main_pid == 0);
      g_warn_if_fail (self->main_pid_str == NULL);

      /* As with the Launch method, we don't rely on the child_setup
       * to set a widely compatible fd limit because prlimit() is
       * not documented to be async-signal-safe. */
      argv = pv_launcher_server_wrap_with_exec (self, _srt_const_strv (self->wrapped_command));
      g_ptr_array_add (argv, NULL);

      /* Map our original stdout back to the child */
      fd_map = g_new0 (FdMapEntry, 1);
      fd_map[0].from = fileno (self->listener->original_stdout);
      fd_map[0].to = STDOUT_FILENO;
      fd_map[0].final = STDOUT_FILENO;

      g_debug ("Map stdout %d -> %d -> %d",
               fd_map[0].from, fd_map[0].to, fd_map[0].final);
      child_setup_data.prgname = g_get_prgname ();
      child_setup_data.fd_map = fd_map;
      child_setup_data.fd_map_len = 1;
      child_setup_data.keep_tty_session = TRUE;

      /* We use LEAVE_DESCRIPTORS_OPEN and set CLOEXEC in the child_setup,
       * to work around a deadlock in GLib < 2.60 */
      if (!g_spawn_async_with_pipes (NULL,
                                     (char **) argv->pdata,
                                     NULL,
                                     (G_SPAWN_SEARCH_PATH
                                      | G_SPAWN_DO_NOT_REAP_CHILD
                                      | G_SPAWN_LEAVE_DESCRIPTORS_OPEN
                                      | G_SPAWN_CHILD_INHERITS_STDIN),
                                     child_setup_func, &child_setup_data,
                                     &pid,
                                     NULL,
                                     NULL,
                                     NULL,
                                     error))
        {
          g_prefix_error (error, "Unable to start wrapped command: ");
          return FALSE;
        }

      self->main_pid = pid;
      self->main_pid_str = g_strdup_printf ("%d", pid);

      pid_data = g_new0 (PidData, 1);
      pid_data->server = self;
      pid_data->connection = NULL;
      pid_data->pid = pid;
      pid_data->client = NULL;

      if (self->flags & PV_LAUNCHER_SERVER_FLAGS_STOP_ON_EXIT)
        pid_data->terminate_after = TRUE;

      pid_data->child_watch = g_child_watch_add_full (G_PRIORITY_DEFAULT,
                                                      pid,
                                                      child_watch_died,
                                                      pid_data,
                                                      NULL);
      g_debug ("Wrapped command pid is %d", pid_data->pid);
      g_hash_table_replace (self->client_pid_data_hash,
                            GUINT_TO_POINTER (pid_data->pid),
                            pid_data);
    }

  if (self->export_state < EXPORT_STATE_LISTENING)
    self->export_state = EXPORT_STATE_LISTENING;

  if (self->flags & PV_LAUNCHER_SERVER_FLAGS_HINT)
    {
      g_autofree char *launch_client = find_launch_client_shell_quoted ();
      const char *bus_name = _srt_portal_listener_get_suggested_bus_name (self->listener);
      const char *where;

      switch (self->purpose)
        {
          case PURPOSE_ALONGSIDE_STEAM:
            where = "alongside the Steam client";
            break;

          case PURPOSE_INSIDE_APP:
            where = "in the per-app container";
            break;

          case PURPOSE_UNSPECIFIED:
          default:
            where = "in its environment";
            break;
        }

      /* This is an unstructured hint for users, so write it to stderr
       * rather than anywhere machine-readable. Don't put any special
       * prefixes or decoration on it, for easier copy/paste. */
      g_printerr ("\n");
      g_printerr ("Starting program with command-launcher service.\n");
      g_printerr ("\n");
      g_printerr ("To run commands %s, use a command like:\n", where);
      g_printerr ("\n");
      g_printerr ("%s \\\n", launch_client);

      if (bus_name != NULL)
        {
          /* D-Bus names are in a restricted character set that never needs
           * escaping for shells */
          g_printerr ("\t--bus-name=%s \\\n", bus_name);
        }
      else if (self->listener->server_socket != NULL)
        {
          g_autofree char *escaped_socket = g_shell_quote (self->listener->server_socket);

          g_printerr ("\t--socket=%s \\\n", escaped_socket);
        }
      else
        {
          /* Shouldn't be possible in practice */
          g_printerr ("\t(launcher address here) \\\n");
        }

      g_printerr ("\t-- \\\n");
      g_printerr ("\tbash\n");
      g_printerr ("\n");
    }

  self->exit_status = 0;
  _srt_portal_listener_close_info_fh (self->listener, TRUE);
  return TRUE;
}

static gboolean
pv_launcher_server_export (PvLauncherServer *self,
                           GDBusConnection *connection,
                           GError **error)
{
  if (self->launcher == NULL)
    {
      if (self->export_state < EXPORT_STATE_EXPORTED)
        self->export_state = EXPORT_STATE_EXPORTED;

      self->launcher = pv_launcher1_skeleton_new ();

      g_object_set_data_full (G_OBJECT (self->launcher), "track-alive",
                              /* paired with unref in skeleton_died_cb */
                              g_object_ref (self),
                              skeleton_died_cb);

      pv_launcher1_set_version (PV_LAUNCHER1 (self->launcher), 0);
      pv_launcher1_set_supported_launch_flags (PV_LAUNCHER1 (self->launcher),
                                               PV_LAUNCH_FLAGS_MASK);

      g_signal_connect_object (self->launcher, "handle-launch",
                               G_CALLBACK (handle_launch), self,
                               G_CONNECT_DEFAULT);
      g_signal_connect_object (self->launcher, "handle-send-signal",
                               G_CALLBACK (handle_send_signal), self,
                               G_CONNECT_DEFAULT);
      g_signal_connect_object (self->launcher, "handle-terminate",
                               G_CALLBACK (handle_terminate), self,
                               G_CONNECT_DEFAULT);
    }

  if (!g_dbus_interface_skeleton_export (G_DBUS_INTERFACE_SKELETON (self->launcher),
                                         connection,
                                         LAUNCHER_PATH,
                                         error))
    return FALSE;

  return TRUE;
}

static void
on_bus_acquired (SrtPortalListener *listener,
                 GDBusConnection *connection,
                 gpointer user_data)
{
  PvLauncherServer *server = user_data;
  g_autoptr(GError) error = NULL;

  g_debug ("Bus acquired, creating skeleton");

  g_dbus_connection_set_exit_on_close (connection, FALSE);
  g_dbus_connection_signal_subscribe (connection,
                                      DBUS_NAME_DBUS,
                                      DBUS_INTERFACE_DBUS,
                                      "NameOwnerChanged",
                                      DBUS_PATH_DBUS,
                                      NULL,
                                      G_DBUS_SIGNAL_FLAGS_NONE,
                                      name_owner_changed,
                                      server, NULL);

  if (!pv_launcher_server_export (server, connection, &error))
    {
      _srt_log_failure ("Unable to export object: %s", error->message);
      server->exit_status = EX_SOFTWARE;
      /* We probably don't have any child processes yet, but if we
       * somehow do, send SIGTERM to them */
      pv_launcher_server_stop (server, SIGTERM);
    }
}

static gboolean
portal_listener_ready_cb (SrtPortalListener *listener,
                          gpointer user_data)
{
  PvLauncherServer *server = user_data;

  g_return_val_if_fail (PV_IS_LAUNCHER_SERVER (server),
                        G_DBUS_METHOD_INVOCATION_UNHANDLED);

  /* If exporting the launcher didn't fail, then we are now happy */
  if (server->exit_status == EX_UNAVAILABLE
      && server->export_state != EXPORT_STATE_GONE)
    {
      g_autoptr(GError) error = NULL;

      server->flags |= PV_LAUNCHER_SERVER_FLAGS_STARTED;

      if (!pv_launcher_server_finish_startup (server, &error))
        {
          _srt_log_failure ("%s", error->message);
          /* We probably don't have any child processes yet, but if we
           * somehow do, send SIGTERM to them */
          pv_launcher_server_stop (server, SIGTERM);
        }
    }

  return G_DBUS_METHOD_INVOCATION_HANDLED;
}

static void
on_name_lost (SrtPortalListener *listener,
              GDBusConnection *connection,
              const gchar *name,
              gpointer user_data)
{
  PvLauncherServer *server = user_data;

  g_return_if_fail (PV_IS_LAUNCHER_SERVER (server));
  g_debug ("Name \"%s\" lost, will stop: %c",
           name,
           server->flags & PV_LAUNCHER_SERVER_FLAGS_STOP_ON_NAME_LOSS ? 'y' : 'n');
  /* We don't terminate child processes in this case, which means we
   * won't *actually* stop until they have all exited. */

  if (server->flags & PV_LAUNCHER_SERVER_FLAGS_STOP_ON_NAME_LOSS)
    {
      pv_launcher_server_stop (server, 0);

      if (!(server->flags & PV_LAUNCHER_SERVER_FLAGS_STARTED))
        {
          _srt_log_failure ("Unable to acquire bus name \"%s\"", name);
          server->export_state = EXPORT_STATE_GONE;
        }
    }
}

/*
 * Callback for GDBusConnection::closed.
 */
static void
peer_connection_closed_cb (GDBusConnection *connection,
                           gboolean remote_peer_vanished,
                           GError *error,
                           gpointer user_data)
{
  PvLauncherServer *server = user_data;

  g_return_if_fail (PV_IS_LAUNCHER_SERVER (server));
  /* Paired with g_object_ref() in new_connection_cb() */
  g_object_unref (connection);
}

static gboolean
new_connection_cb (SrtPortalListener *listener,
                   GDBusConnection *connection,
                   gpointer user_data)
{
  PvLauncherServer *server = user_data;
  g_autoptr(GError) error = NULL;

  g_return_val_if_fail (PV_IS_LAUNCHER_SERVER (server), G_DBUS_METHOD_INVOCATION_HANDLED);
  /* Paired with g_object_unref() in peer_connection_closed_cb() */
  g_object_ref (connection);
  g_signal_connect_object (connection, "closed",
                           G_CALLBACK (peer_connection_closed_cb), server,
                           G_CONNECT_DEFAULT);

  if (!pv_launcher_server_export (server, connection, &error))
    {
      g_warning ("Unable to export object: %s", error->message);
      g_dbus_connection_close (connection, NULL, NULL, NULL);
      return G_DBUS_METHOD_INVOCATION_HANDLED;
    }

  return G_DBUS_METHOD_INVOCATION_HANDLED;
}

static gboolean
signal_handler (int sfd,
                G_GNUC_UNUSED GIOCondition condition,
                gpointer data)
{
  PvLauncherServer *server = data;
  struct signalfd_siginfo info;
  ssize_t size;

  g_return_val_if_fail (PV_IS_LAUNCHER_SERVER (server), G_SOURCE_CONTINUE);

  size = read (sfd, &info, sizeof (info));

  if (size < 0)
    {
      if (errno != EINTR && errno != EAGAIN)
        g_warning ("Unable to read struct signalfd_siginfo: %s",
                   g_strerror (errno));
    }
  else if (size != sizeof (info))
    {
      g_warning ("Expected struct signalfd_siginfo of size %"
                 G_GSIZE_FORMAT ", got %" G_GSSIZE_FORMAT,
                 sizeof (info), size);
    }
  else
    {
      g_debug ("Received signal %u '%s' from process %u",
                info.ssi_signo,
                strsignal (info.ssi_signo),
                info.ssi_pid);
      pv_launcher_server_stop (server, info.ssi_signo);
    }

  return G_SOURCE_CONTINUE;
}

static gboolean
pv_launcher_server_connect_to_signals (PvLauncherServer *self,
                                       GError **error)
{
  static int signals[] = { SIGHUP, SIGINT, SIGTERM };
  sigset_t mask;
  guint i;
  int sfd;

  g_return_val_if_fail (PV_IS_LAUNCHER_SERVER (self), FALSE);
  sigemptyset (&mask);

  for (i = 0; i < G_N_ELEMENTS (signals); i++)
    sigaddset (&mask, signals[i]);

  sfd = signalfd (-1, &mask, SFD_NONBLOCK | SFD_CLOEXEC);

  if (sfd < 0)
    {
      glnx_throw_errno_prefix (error, "Unable to watch signals");
      return FALSE;
    }

  /*
   * We have to block the signals, for two reasons:
   * - If we didn't, most of them would kill our process.
   *   Listening for a signal with a signalfd does not prevent the signal's
   *   default disposition from being acted on.
   * - Reading from a signalfd only returns information about the signals
   *   that are still pending for the process. If we ignored them instead
   *   of blocking them, they would no longer be pending by the time the
   *   main loop wakes up and reads from the signalfd.
   */
  pthread_sigmask (SIG_BLOCK, &mask, NULL);

  self->signals_id = g_unix_fd_add_full (G_PRIORITY_DEFAULT, sfd, G_IO_IN,
                                         signal_handler,
                                         g_object_ref (self), g_object_unref);
  return TRUE;
}

/*
 * If @fd is `stdin`, make `stdin` point to /dev/null and return a
 * new fd that is a duplicate of the original `stdin`, so that the
 * `stdin` inherited by child processes will not collide with the fd
 * we are using for some other purpose.
 */
static int
avoid_stdin (int fd,
             GError **error)
{
  g_return_val_if_fail (fd >= 0, FALSE);

  if (fd == STDIN_FILENO)
    {
      glnx_autofd int old_stdin = -1;
      glnx_autofd int new_stdin = -1;

      old_stdin = dup (STDIN_FILENO);

      if (old_stdin < 0)
        return glnx_fd_throw_errno_prefix (error,
                                           "Unable to duplicate standard input");

      if (_srt_fd_set_close_on_exec (old_stdin) < 0)
        return glnx_fd_throw_errno_prefix (error,
                                           "Unable to set flags on fd %d",
                                           old_stdin);

      new_stdin = open ("/dev/null", O_RDONLY | O_CLOEXEC);

      if (new_stdin < 0)
        return glnx_fd_throw_errno_prefix (error, "Unable to open /dev/null");

      if (dup2 (new_stdin, STDIN_FILENO) != STDIN_FILENO)
        return glnx_fd_throw_errno_prefix (error,
                                           "Unable to make stdin point to /dev/null");

      fd = g_steal_fd (&old_stdin);
    }

  return fd;
}

static gboolean
exit_on_readable_cb (int fd,
                     GIOCondition condition,
                     gpointer user_data)
{
  PvLauncherServer *server = user_data;

  g_return_val_if_fail (PV_IS_LAUNCHER_SERVER (server), G_SOURCE_REMOVE);
  pv_launcher_server_stop (server, SIGTERM);
  server->exit_on_readable_id = 0;
  return G_SOURCE_REMOVE;
}

static gboolean
pv_launcher_server_set_up_exit_on_readable (PvLauncherServer *server,
                                            int fd,
                                            GError **error)
{
  g_return_val_if_fail (PV_IS_LAUNCHER_SERVER (server), FALSE);
  g_return_val_if_fail (fd >= 0, FALSE);
  g_return_val_if_fail (server->exit_on_readable_id == 0, FALSE);

  if (fd == STDOUT_FILENO || fd == STDERR_FILENO)
    {
      g_set_error (error, G_OPTION_ERROR, G_OPTION_ERROR_BAD_VALUE,
                   "--exit-on-readable fd cannot be stdout or stderr");
      return FALSE;
    }

  fd = avoid_stdin (fd, error);

  if (fd < 0)
    return FALSE;

  server->exit_on_readable_id = g_unix_fd_add_full (G_PRIORITY_DEFAULT,
                                                    fd, G_IO_IN|G_IO_ERR|G_IO_HUP,
                                                    exit_on_readable_cb,
                                                    g_object_ref (server),
                                                    g_object_unref);
  return TRUE;
}

static GPtrArray *opt_bus_names = NULL;
static gboolean opt_exec_fallback = FALSE;
static gint opt_exit_on_readable_fd = -1;
static gboolean opt_hint = FALSE;
static gint opt_info_fd = -1;
static Purpose opt_purpose = PURPOSE_UNSPECIFIED;
static gboolean opt_replace = FALSE;
static gchar *opt_socket = NULL;
static gchar *opt_socket_directory = NULL;
static gboolean opt_stop_on_exit = TRUE;
static gboolean opt_stop_on_name_loss = TRUE;
static gboolean opt_stop_on_parent_exit = TRUE;

static gboolean
opt_session_cb (const gchar *option_name G_GNUC_UNUSED,
                const gchar *value G_GNUC_UNUSED,
                gpointer data G_GNUC_UNUSED,
                GError **error G_GNUC_UNUSED)
{
  /* We use opt_bus_names != NULL as the signal that we will be connecting
   * to the session bus, so we can allocate an empty array here.
   * Allocate it with space for a global bus name, the automatically-chosen
   * per-app bus name, a unique per-app-instance bus name and NULL, so that
   * the reallocation later will be a no-op. */
  if (opt_bus_names == NULL)
    opt_bus_names = g_ptr_array_new_full (4, g_free);

  return TRUE;
}

static gboolean
opt_bus_name_cb (G_GNUC_UNUSED const gchar *option_name,
                 const gchar *value,
                 G_GNUC_UNUSED gpointer data,
                 GError **error)
{
  opt_session_cb (NULL, NULL, NULL, NULL);

  if (!g_dbus_is_name (value))
    {
      g_set_error (error, G_OPTION_ERROR, G_OPTION_ERROR_BAD_VALUE,
                   "\"%s\" is not a valid D-Bus name", value);
      return FALSE;
    }

  g_ptr_array_add (opt_bus_names, g_strdup (value));
  return TRUE;
}

static gboolean
opt_purpose_cb (const char *option_name,
                const char *value G_GNUC_UNUSED,
                gpointer data G_GNUC_UNUSED,
                GError **error)
{
  opt_session_cb (NULL, NULL, NULL, NULL);

  if (opt_purpose != PURPOSE_UNSPECIFIED)
    {
      g_set_error (error, G_OPTION_ERROR, G_OPTION_ERROR_FAILED,
                   "Only one of --inside-app or --alongside-steam can be used");
      return FALSE;
    }

  if (g_str_equal (option_name, "--inside-app"))
    {
      opt_purpose = PURPOSE_INSIDE_APP;
    }
  else if (g_str_equal (option_name, "--alongside-steam"))
    {
      opt_purpose = PURPOSE_ALONGSIDE_STEAM;
      opt_replace = TRUE;
      opt_stop_on_parent_exit = TRUE;
    }
  else
    {
      g_assert_not_reached ();
    }

  return TRUE;
}

static GOptionEntry options[] =
{
  { "alongside-steam", '\0',
    G_OPTION_FLAG_NO_ARG, G_OPTION_ARG_CALLBACK, opt_purpose_cb,
    "The launcher service is running alongside the Steam client, outside any "
    "per-Steam-app pressure-vessel container, but possibly inside some other "
    "sandbox such as Flatpak or Snap.",
    NULL },
  { "bus-name", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_CALLBACK, opt_bus_name_cb,
    "Use this well-known name on the D-Bus session bus. [may repeat]",
    "NAME" },
  { "exec-fallback", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_exec_fallback,
    "If unable to set up the IPC service, run the wrapped command instead.",
    NULL },
  { "exit-on-readable", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_INT, &opt_exit_on_readable_fd,
    "Exit when data is available for reading or when end-of-file is "
    "reached on this fd, usually 0 for stdin.",
    "FD" },
  { "hint", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_hint,
    "Show an example umu-runtime-launch-client command on stderr.",
    NULL, },
  { "info-fd", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_INT, &opt_info_fd,
    "Indicate readiness and print details of how to connect on this "
    "file descriptor instead of stdout.",
    "FD" },
  { "inside-app", '\0',
    G_OPTION_FLAG_NO_ARG, G_OPTION_ARG_CALLBACK, opt_purpose_cb,
    "The launcher service is running inside a per-app pressure-vessel container.",
    NULL },
  { "replace", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_replace,
    "Replace a previous instance with the same bus name. "
    "Default if --alongside-steam. "
    "Ignored if --bus-name is not used.",
    NULL },
  { "no-replace", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_replace,
    "Fail if a previous instance has the same bus name. "
    "Default if not --alongside-steam.",
    NULL },
  { "session", '\0',
    G_OPTION_FLAG_NO_ARG, G_OPTION_ARG_CALLBACK, opt_session_cb,
    "Like --bus-name, but automatically select a unique or well-known "
    "name on the D-Bus session bus.",
    NULL },
  { "socket", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_FILENAME, &opt_socket,
    "Listen on this AF_UNIX socket.",
    "ABSPATH|@ABSTRACT" },
  { "stop-on-exit", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_stop_on_exit,
    "Stop when the wrapped command exits [default].",
    NULL, },
  { "no-stop-on-exit", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_stop_on_exit,
    "Continue to run after the wrapped command exits.",
    NULL, },
  { "stop-on-name-loss", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_stop_on_name_loss,
    "Stop when the --bus-name is lost [default].",
    NULL, },
  { "no-stop-on-name-loss", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_stop_on_name_loss,
    "Continue to run after the --bus-name is lost.",
    NULL, },
  { "stop-on-parent-exit", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_stop_on_parent_exit,
    "Stop when the parent process exits.",
    NULL, },
  { "no-stop-on-parent-exit", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_stop_on_parent_exit,
    "Continue to run after the parent process exits [default].",
    NULL, },
  { "socket-directory", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_FILENAME, &opt_socket_directory,
    "Listen on an arbitrary AF_UNIX socket in this directory. "
    "Print the filename (socket=/path/to/socket), the "
    "D-Bus address (dbus_address=unix:...) and possibly other "
    "fields on stdout, one per line.",
    "PATH" },

  SRT_CLI_OPTION_ENTRY_VERBOSE,
  SRT_CLI_OPTION_ENTRY_VERSION,
  G_OPTION_ENTRY_NULL
};

int
main (int argc,
      char *argv[])
{
  g_autoptr(GOptionContext) context = NULL;
  g_autoptr(GError) local_error = NULL;
  GError **error = &local_error;
  GBusNameOwnerFlags flags;
  int result;
  PvLauncherServer *server = g_object_new (PV_TYPE_LAUNCHER_SERVER, NULL);
  GPid main_pid;
  char **wrapped_command = NULL;
  FILE *info_fh = NULL;
  FILE *original_stdout = NULL;
  const char * const *bus_names = NULL;

  server->exit_status = EX_USAGE;
  server->listener = _srt_portal_listener_new ();

  setlocale (LC_ALL, "");

  /* Set up the initial base logging */
  if (!_srt_cli_init ("umu-runtime-launcher-service", G_LOG_DOMAIN,
                      SRT_LOG_FLAGS_NONE,
                      NULL, NULL, error))
    {
      server->exit_status = EX_UNAVAILABLE;
      goto out;
    }

  context = g_option_context_new ("");
  g_option_context_set_summary (context,
                                "Accept IPC requests to create child "
                                "processes.");

  g_option_context_add_main_entries (context, options, NULL);
  opt_hint = _srt_boolean_environment ("SRT_LAUNCHER_SERVICE_HINT", FALSE);
  opt_stop_on_exit = _srt_boolean_environment ("SRT_LAUNCHER_SERVICE_STOP_ON_EXIT", TRUE);
  opt_stop_on_name_loss = _srt_boolean_environment ("SRT_LAUNCHER_SERVICE_STOP_ON_NAME_LOSS", TRUE);

  if (_srt_boolean_environment ("PRESSURE_VESSEL_VERBOSE", FALSE))
    _srt_cli_increase_verbosity (SRT_LOG_FLAGS_DEBUG);

  g_return_val_if_fail (argc >= 1, EX_USAGE);
  g_return_val_if_fail (argv[argc] == NULL, EX_USAGE);

  if (!_srt_cli_option_context_parse (context, -1, &argc, &argv, error))
    {
      server->exit_status = EX_USAGE;
      goto out;
    }

  if (argc >= 2 && strcmp (argv[1], "--") == 0)
    {
      argv++;
      argc--;
    }

  if (argc > 1)
    wrapped_command = server->wrapped_command = &argv[1];

  /* Must be before pv_launcher_server_connect_to_signals() which partially
   * undoes this */
  _srt_unblock_signals ();

  server->purpose = opt_purpose;

  if (_srt_cli_is_debugging () || opt_hint)
    server->flags |= PV_LAUNCHER_SERVER_FLAGS_HINT;

  if (opt_stop_on_exit)
    server->flags |= PV_LAUNCHER_SERVER_FLAGS_STOP_ON_EXIT;

  if (opt_stop_on_name_loss)
    server->flags |= PV_LAUNCHER_SERVER_FLAGS_STOP_ON_NAME_LOSS;
  else
    server->listener->flags |= SRT_PORTAL_LISTENER_FLAGS_PREFER_UNIQUE_NAME;

  if (opt_stop_on_parent_exit
      && !_srt_raise_on_parent_death (SIGTERM, error))
    goto out;

  if (opt_exec_fallback && wrapped_command == NULL)
    {
      g_set_error (error, G_OPTION_ERROR, G_OPTION_ERROR_FAILED,
                   "Cannot use --exec-fallback without a COMMAND");
      goto out;
    }

  /* We want to leave stdin open for the child process, and anyway
   * it's meant to be read-only */
  if (opt_info_fd == STDIN_FILENO)
    {
      g_set_error (error, G_OPTION_ERROR, G_OPTION_ERROR_FAILED,
                   "Cannot use --info-fd=%d (standard input)",
                   STDIN_FILENO);
      goto out;
    }

  /* We want to leave stderr open for the child process */
  if (opt_info_fd == STDERR_FILENO)
    {
      g_set_error (error, G_OPTION_ERROR, G_OPTION_ERROR_FAILED,
                   "Cannot use --info-fd=%d (standard error)",
                   STDERR_FILENO);
      goto out;
    }

  if (server->wrapped_command != NULL && opt_info_fd == STDOUT_FILENO)
    {
      g_set_error (error, G_OPTION_ERROR, G_OPTION_ERROR_FAILED,
                   "Cannot use --info-fd=%d with a COMMAND",
                   STDOUT_FILENO);
      goto out;
    }

  /* opt_info_fd defaults to stdout if there is no command, or -1
   * (meaning do not use) if there is a command */
  if (server->wrapped_command == NULL && opt_info_fd < 0)
    opt_info_fd = STDOUT_FILENO;

  pv_launcher_server_set_up_exec_helper (server);
  g_assert (server->exec_helper != NULL);

  if (!_srt_portal_listener_set_up_info_fd (server->listener,
                                            opt_info_fd,
                                            error))
    {
      server->exit_status = EX_OSERR;
      goto out;
    }

  if (opt_exit_on_readable_fd >= 0)
    {
      if (!pv_launcher_server_set_up_exit_on_readable (server,
                                                       opt_exit_on_readable_fd,
                                                       error))
        {
          if (local_error->domain == G_OPTION_ERROR)
            server->exit_status = EX_USAGE;
          else
            server->exit_status = EX_OSERR;

          goto out;
        }
    }

  /* We have to block the signals we want to forward before we start any
   * other thread, and in particular the GDBus worker thread, because
   * the signal mask is per-thread. We need all threads to have the same
   * mask, otherwise a thread that doesn't have the mask will receive
   * process-directed signals, causing the whole process to exit. */
  if (!pv_launcher_server_connect_to_signals (server, error))
    {
      server->exit_status = EX_OSERR;
      goto out;
    }

  _srt_setenv_disable_gio_modules ();

  server->client_pid_data_hash = g_hash_table_new_full (NULL, NULL, NULL,
                                                        (GDestroyNotify) pid_data_free);

  if (server->purpose == PURPOSE_ALONGSIDE_STEAM)
    server->child_environ = _srt_environ_escape_umu_runtime (server->child_environ,
                                                               SRT_ESCAPE_RUNTIME_FLAGS_NONE);

  /* Choose a bus name automatically for --session */
  if (opt_bus_names != NULL && opt_bus_names->len == 0)
    {
      g_autofree gchar *instance_name = NULL;
      const char *steam_appid = _srt_get_steam_app_id (_srt_peek_environ_nonnull ());
      const char *prefix = NULL;

      if (steam_appid == NULL)
        steam_appid = "0";

      switch (server->purpose)
        {
          case PURPOSE_ALONGSIDE_STEAM:
            if (g_file_test ("/run/pressure-vessel", G_FILE_TEST_EXISTS))
              _srt_log_warning ("Using --alongside-steam inside pressure-vessel is misleading");

            g_ptr_array_add (opt_bus_names, g_strdup (LAUNCHER_NAME_ALONGSIDE_STEAM));
            break;

          case PURPOSE_INSIDE_APP:
          case PURPOSE_UNSPECIFIED:
          default:
            prefix = LAUNCHER_INSIDE_APP_PREFIX;
        }

      if (prefix != NULL)
        {
          g_autofree gchar *per_app_name = NULL;

          per_app_name = g_strdup_printf ("%s%s", prefix, steam_appid);

          /* Force it to be a valid bus name if necessary */
          if (G_UNLIKELY (!g_dbus_is_name (per_app_name)))
            {
              char *p;

              for (p = per_app_name + strlen (prefix); *p != '\0'; p++)
                {
                  if (!g_ascii_isalnum (*p))
                    *p = '_';

                  if (p - per_app_name > 255)
                    {
                      *p = '\0';
                      break;
                    }
                }
            }

          g_ptr_array_add (opt_bus_names, g_steal_pointer (&per_app_name));
        }

      g_assert (opt_bus_names->len > 0);
      instance_name = g_strdup_printf ("%s.Instance%u",
                                       (const char *) g_ptr_array_index (opt_bus_names,
                                                                         opt_bus_names->len - 1),
                                       (unsigned int) getpid ());

      if (G_LIKELY (g_dbus_is_name (instance_name)))
        g_ptr_array_add (opt_bus_names, g_steal_pointer (&instance_name));
    }

  if (opt_bus_names != NULL)
    {
      g_ptr_array_add (opt_bus_names, NULL);
      bus_names = (const char * const *) opt_bus_names->pdata;
    }

  if (!_srt_portal_listener_check_socket_arguments (server->listener,
                                                    bus_names,
                                                    opt_socket,
                                                    opt_socket_directory,
                                                    error))
    goto out;

  /* Exit with this status until we know otherwise */
  server->exit_status = EX_SOFTWARE;

  g_signal_connect_object (server->listener,
                           "new-peer-connection", G_CALLBACK (new_connection_cb),
                           server, G_CONNECT_DEFAULT);
  g_signal_connect_object (server->listener,
                           "session-bus-connected", G_CALLBACK (on_bus_acquired),
                           server, G_CONNECT_DEFAULT);
  g_signal_connect_object (server->listener,
                           "session-bus-name-lost", G_CALLBACK (on_name_lost),
                           server, G_CONNECT_DEFAULT);
  g_signal_connect_object (server->listener,
                           "ready", G_CALLBACK (portal_listener_ready_cb),
                           server, G_CONNECT_DEFAULT);

  flags = G_BUS_NAME_OWNER_FLAGS_ALLOW_REPLACEMENT;

  if (opt_replace)
    flags |= G_BUS_NAME_OWNER_FLAGS_REPLACE;

  /* Exit with this status until we know otherwise */
  server->exit_status = EX_UNAVAILABLE;

  if (opt_socket != NULL)
    _srt_log_warning ("The --socket option is deprecated. Prefer to use --session or --bus-name.");

  if (opt_socket_directory != NULL)
    _srt_log_warning ("The --socket-directory option is deprecated. Prefer to use --session or --bus-name.");

  /* This emits SrtPortalListener::ready if we were not asked to listen
   * on any bus names but are now successfully listening on a socket.
   * If that has happened, then pv_launcher_server_finish_startup()
   * will already have been called before this returns. */
  if (!_srt_portal_listener_listen (server->listener,
                                    bus_names,
                                    flags,
                                    opt_socket,
                                    opt_socket_directory,
                                    error))
    goto out;

  g_debug ("Entering main loop");

  while (pv_launcher_server_still_alive (server))
    g_main_context_iteration (NULL, TRUE);

out:
  if (local_error != NULL)
    _srt_log_failure ("%s", local_error->message);

  g_clear_pointer (&opt_bus_names, g_ptr_array_unref);
  g_free (opt_socket);
  g_free (opt_socket_directory);

  if (server->exit_status == -1)
    {
      if (local_error == NULL)
        server->exit_status = 0;
      else if (local_error->domain == G_OPTION_ERROR)
        server->exit_status = EX_USAGE;
      else
        server->exit_status = EX_UNAVAILABLE;
    }

  pv_launcher_server_cancel_event_sources (server);
  result = server->exit_status;
  main_pid = server->main_pid;

  if (opt_exec_fallback && main_pid == 0 && wrapped_command != NULL)
    {
      info_fh = g_steal_pointer (&server->listener->info_fh);
      original_stdout = g_steal_pointer (&server->listener->original_stdout);
    }

  g_clear_object (&server);
  g_clear_error (&local_error);

  /* If we never actually started the wrapped command, optionally do so now. */
  if (opt_exec_fallback && main_pid == 0 && wrapped_command != NULL)
    {
      FdMapEntry fd_map =
      {
        .from = -1,
        .to = STDOUT_FILENO,
        .final = STDOUT_FILENO,
      };
      ChildSetupData data =
      {
        .fd_map = NULL,
        .fd_map_len = 0,
        .keep_tty_session = TRUE,
      };
      int saved_errno;

      _srt_log_warning ("Failed to start IPC server, running wrapped command instead");

      /* Make sure we don't leak the info file descriptor down into the
       * child process, but instead just close it */
      if (info_fh != original_stdout && info_fh != NULL)
        _srt_fd_set_close_on_exec (fileno (info_fh));

      /* Restore the original stdout */
      if (original_stdout != NULL)
        fd_map.from = fileno (original_stdout);

      if (fd_map.from >= 0)
        {
          data.fd_map = &fd_map;
          data.fd_map_len = 1;
        }

      if ((result = _srt_set_compatible_resource_limits (0)) < 0)
        g_warning ("Unable to set normal resource limits: %s",
                   g_strerror (-result));

      /* Replace current process with the wrapped command */
      child_setup_func (&data);
      execvp (wrapped_command[0], wrapped_command);
      saved_errno = errno;
      _srt_log_failure ("execvp: %s", g_strerror (saved_errno));

      if (saved_errno == ENOENT)
        return LAUNCH_EX_NOT_FOUND;

      return LAUNCH_EX_CANNOT_INVOKE;
    }

  g_debug ("Exiting with status %d", result);
  return result;
}
