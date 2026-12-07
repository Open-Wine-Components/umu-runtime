/*
 * Run and supervise subprocesses.
 *
 * Copyright © 2019-2024 Collabora Ltd.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "config.h"

#include <locale.h>

#include <glib.h>
#include <glib/gstdio.h>
#include <gio/gio.h>
#include "libglnx.h"

#include "umu-runtime-tools/cli-internal.h"
#include "umu-runtime-tools/env-overlay-internal.h"
#include "umu-runtime-tools/glib-backports-internal.h"
#include "umu-runtime-tools/file-lock-internal.h"
#include "umu-runtime-tools/launcher-internal.h"
#include "umu-runtime-tools/process-manager-internal.h"
#include "umu-runtime-tools/utils-internal.h"

#define DEFAULT_TERMINATE_TIMEOUT 2.0

typedef enum
{
  TRISTATE_NO = 0,
  TRISTATE_YES,
  TRISTATE_MAYBE
} Tristate;

static SrtProcessManagerOptions *global_options = NULL;
static gboolean opt_clear_env = FALSE;
static gboolean opt_close_fds = FALSE;
static gboolean opt_exit_with_parent = FALSE;
static gboolean opt_lock_create = FALSE;
static gboolean opt_lock_exclusive = FALSE;
static gboolean opt_lock_verbose = FALSE;
static gboolean opt_lock_wait = FALSE;
static gboolean opt_subreaper = FALSE;
static gboolean opt_terminate_when_signaled = FALSE;
static Tristate opt_terminate_with_main = TRISTATE_MAYBE;
static double opt_terminate_idle_timeout = 0.0;
/* Note that this is not DEFAULT_TERMINATE_TIMEOUT,
 * to give us a way to distinguish between specified and unspecified */
static double opt_terminate_timeout = -1.0;

static gboolean
opt_assign_fd_cb (const char *name,
                  const char *value,
                  gpointer data,
                  GError **error)
{
  return _srt_process_manager_options_assign_fd_cli (global_options,
                                                     name, value, error);
}

static gboolean
opt_lock_fd_cb (const char *name,
                const char *value,
                gpointer data,
                GError **error)
{
  return _srt_process_manager_options_lock_fd_cli (global_options,
                                                   name, value, error);
}

static gboolean
opt_terminate_with_main_cb (const char *name,
                            G_GNUC_UNUSED const char *value,
                            G_GNUC_UNUSED void *data,
                            GError **error)
{
  if (g_str_equal (name, "--terminate-with-main"))
    opt_terminate_with_main = TRISTATE_YES;
  else
    opt_terminate_with_main = TRISTATE_NO;

  return TRUE;
}

static gboolean
opt_lock_file_cb (const char *name,
                  const char *value,
                  gpointer data,
                  GError **error)
{
  SrtFileLock *lock;
  SrtFileLockFlags flags = SRT_FILE_LOCK_FLAGS_NONE;

  g_return_val_if_fail (error == NULL || *error == NULL, FALSE);
  g_return_val_if_fail (value != NULL, FALSE);

  if (opt_lock_create)
    flags |= SRT_FILE_LOCK_FLAGS_CREATE;

  if (opt_lock_exclusive)
    flags |= SRT_FILE_LOCK_FLAGS_EXCLUSIVE;

  if (opt_lock_verbose)
    flags |= SRT_FILE_LOCK_FLAGS_VERBOSE;

  if (opt_lock_wait)
    flags |= SRT_FILE_LOCK_FLAGS_WAIT;

  lock = srt_file_lock_new (AT_FDCWD, value, flags, error);

  if (lock == NULL)
    return FALSE;

  _srt_process_manager_options_take_lock (global_options,
                                          g_steal_pointer (&lock));
  return TRUE;
}

static gboolean
opt_pass_fd_cb (const char *name,
                const char *value,
                gpointer data,
                GError **error)
{
  return _srt_process_manager_options_pass_fd_cli (global_options,
                                                   name, value, error);
}

static GOptionEntry options[] =
{
  { "assign-fd", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_CALLBACK, opt_assign_fd_cb,
    "Make fd TARGET a copy of SOURCE, like TARGET>&SOURCE in shell, "
    "and close SOURCE in the supervisor process.",
    "TARGET=SOURCE" },

  { "clear-env", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_clear_env,
    "Run with clean environment.", NULL },

  { "close-fds", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_close_fds,
    "Close all file descriptors other than standard input/output/error "
    "and those specified with --assign-fd or --pass-fd in the supervised "
    "process.",
    NULL },
  { "no-close-fds", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_close_fds,
    "Don't close inherited file descriptors [default].",
    NULL },

  { "exit-with-parent", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_exit_with_parent,
    "Terminate child process and self with SIGTERM when parent process "
    "exits.",
    NULL },
  { "no-exit-with-parent", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_exit_with_parent,
    "Don't do anything special when parent process exits [default].",
    NULL },

  { "lock-create", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_lock_create,
    "Create each subsequent lock file if it doesn't exist.",
    NULL },
  { "no-lock-create", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_lock_create,
    "Don't create subsequent nonexistent lock files [default].",
    NULL },

  { "lock-exclusive", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_lock_exclusive,
    "Lock each subsequent lock file for exclusive access.",
    NULL },
  { "lock-shared", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_lock_exclusive,
    "Lock each subsequent lock file for shared access [default].",
    NULL },
  { "no-lock-exclusive", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_lock_exclusive,
    "Alias for --lock-shared.",
    NULL },

  { "lock-fd", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_CALLBACK, opt_lock_fd_cb,
    "Take a file descriptor, already locked if desired, and keep it "
    "open. May be repeated.",
    "FD" },

  { "lock-file", '\0',
    G_OPTION_FLAG_FILENAME, G_OPTION_ARG_CALLBACK, opt_lock_file_cb,
    "Open the given file and lock it, affected by options appearing "
    "earlier on the command-line. May be repeated.",
    "PATH" },

  { "lock-verbose", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_lock_verbose,
    "Log messages if a lock cannot be acquired immediately.",
    NULL },
  { "no-lock-verbose", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_lock_verbose,
    "Don't log messages if a lock-file is busy [default].",
    NULL },

  { "lock-wait", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_lock_wait,
    "Wait for each subsequent lock file.",
    NULL },
  { "no-lock-wait", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_lock_wait,
    "Exit unsuccessfully if a lock-file is busy [default].",
    NULL },

  { "pass-fd", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_CALLBACK, opt_pass_fd_cb,
    "Let the launched process inherit the given fd, despite --close-fds, "
    "while closing it in the supervisor.",
    "FD" },

  { "subreaper", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_subreaper,
    "Do not exit until all descendant processes have exited.",
    NULL },
  { "no-subreaper", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_subreaper,
    "Only wait for a direct child process [default].",
    NULL },

  { "terminate-when-signaled", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_terminate_when_signaled,
    "When the supervisor receives a terminating signal, "
    "terminate all descendants. "
    "Implies --subreaper.",
    NULL },
  { "no-terminate-when-signaled", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_terminate_when_signaled,
    "When the supervisor receives a terminating signal, "
    "pass it to the main COMMAND but don't terminate other processes "
    "[default].",
    NULL },

  { "terminate-with-main", '\0',
    G_OPTION_FLAG_NO_ARG, G_OPTION_ARG_CALLBACK, opt_terminate_with_main_cb,
    "When the main COMMAND exits, terminate other descendant processes. "
    "Implies --subreaper.",
    NULL },
  { "no-terminate-with-main", '\0',
    G_OPTION_FLAG_NO_ARG, G_OPTION_ARG_CALLBACK, opt_terminate_with_main_cb,
    "When the main COMMAND exits, other descendants may continue to run "
    "[default].",
    NULL },

  { "terminate-idle-timeout", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_DOUBLE, &opt_terminate_idle_timeout,
    "When terminating descendant processes, "
    "wait this many seconds before sending the first signal. "
    "[Default: 0.0]",
    "SECONDS" },
  { "terminate-timeout", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_DOUBLE, &opt_terminate_timeout,
    "When terminating descendant processes, "
    "send SIGTERM and SIGCONT, "
    "then wait this many seconds before sending SIGKILL and SIGCONT. "
    "If 0.0, skip SIGTERM and use SIGKILL immediately. "
    "If set without any process termination options, implies --terminate-with-main. "
    "[Default: " G_STRINGIFY (DEFAULT_TERMINATE_TIMEOUT) " if any "
    "--terminate-with- options were used]",
    "SECONDS" },

  SRT_CLI_OPTION_ENTRY_VERBOSE,
  SRT_CLI_OPTION_ENTRY_VERSION,
  G_OPTION_ENTRY_NULL
};

int
main (int argc,
      char *argv[])
{
  g_auto(SrtProcessManagerOptions) process_manager_options = SRT_PROCESS_MANAGER_OPTIONS_INIT;
  g_auto(GStrv) envp = NULL;
  g_autoptr(GOptionContext) context = NULL;
  g_autoptr(GError) local_error = NULL;
  g_autoptr(SrtEnvOverlay) env_overlay = NULL;
  g_autoptr(SrtProcessManager) process_manager = NULL;
  GError **error = &local_error;
  glnx_autofd int original_stdout = -1;
  glnx_autofd int original_stderr = -1;
  int ret = LAUNCH_EX_FAILED;

  setlocale (LC_ALL, "");

  global_options = &process_manager_options;
  /* umu aliases first, so that the environment saved for child
   * processes below includes them */
  _srt_setenv_apply_umu_aliases ();
  envp = g_get_environ ();

  if (!_srt_cli_init ("umu-runtime-supervisor", G_LOG_DOMAIN,
                      (SRT_LOG_FLAGS_DIVERT_STDOUT
                       | SRT_LOG_FLAGS_OPTIONALLY_JOURNAL),
                      &original_stdout, &original_stderr,
                      error))
    goto out;

  context = g_option_context_new (
      "COMMAND [ARG...]\n"
      "Run COMMAND [ARG...] with a lock held, a subreaper, or similar.\n");

  g_option_context_add_main_entries (context, options, NULL);

  env_overlay = _srt_env_overlay_new ();
  g_option_context_add_group (context,
                              _srt_env_overlay_create_option_group (env_overlay));

  if (!_srt_cli_option_context_parse (context, original_stdout,
                                      &argc, &argv, error))
    goto out;

  g_clear_pointer (&context, g_option_context_free);

  /* Must be called before we start any threads, but after we set up
   * logging */
  if (!_srt_process_manager_init_single_threaded (error))
    goto out;

  _srt_setenv_disable_gio_modules ();

  if (argc >= 2 && strcmp (argv[1], "--") == 0)
    {
      argv++;
      argc--;
    }

  if (argc < 2)
    {
      _srt_log_failure ("Usage: %s [OPTIONS] COMMAND [ARG...]",
                        g_get_prgname ());
      goto out;
    }

  /* Before we had a --terminate-with-main option, it was implied by the
   * presence or absence of a non-negative --terminate-timeout.
   * Fall back on that if necessary. */
  if (opt_terminate_with_main == TRISTATE_MAYBE)
    {
      if (opt_terminate_timeout >= 0
          && !opt_terminate_when_signaled)
        {
          _srt_log_warning ("--terminate-timeout implying "
                            "--terminate-with-main is deprecated, "
                            "please specify --terminate-with-main explicitly");
          opt_terminate_with_main = TRISTATE_YES;
        }
      else
        {
          opt_terminate_with_main = TRISTATE_NO;
        }
    }

  if (opt_terminate_timeout < 0
      && (opt_terminate_with_main != TRISTATE_NO
          || opt_terminate_when_signaled))
    {
      /* If we want to terminate child processes, we'll usually want a
       * grace period to let them shut down gracefully before we resort
       * to sending SIGKILL. We only SIGKILL them immediately if explicitly
       * requested with --terminate-timeout=0. */
      g_info ("Defaulting to %.1fs termination timeout",
              DEFAULT_TERMINATE_TIMEOUT);
      opt_terminate_timeout = DEFAULT_TERMINATE_TIMEOUT;
    }

  process_manager_options.close_fds = !!opt_close_fds;
  process_manager_options.dump_parameters = TRUE;
  process_manager_options.exit_with_parent = !!opt_exit_with_parent;
  process_manager_options.forward_signals = TRUE;
  process_manager_options.terminate_when_signaled = !!opt_terminate_when_signaled;
  process_manager_options.terminate_with_main = (opt_terminate_with_main != TRISTATE_NO);
  process_manager_options.subreaper = (opt_subreaper
                                       || process_manager_options.terminate_when_signaled
                                       || process_manager_options.terminate_with_main);

  if (opt_terminate_idle_timeout > 0.0)
    process_manager_options.terminate_wait_usec = opt_terminate_idle_timeout * G_TIME_SPAN_SECOND;

  if (opt_terminate_timeout > 0.0)
    process_manager_options.terminate_grace_usec = opt_terminate_timeout * G_TIME_SPAN_SECOND;

  /* In the absence of --assign-fd arguments, the default is like shell
   * redirection 1>&original_stdout 2>&original_stderr */
  _srt_process_manager_options_take_original_stdout_stderr (&process_manager_options,
                                                            glnx_steal_fd (&original_stdout),
                                                            glnx_steal_fd (&original_stderr));

  global_options = NULL;
  process_manager = _srt_process_manager_new (&process_manager_options, error);

  if (process_manager == NULL)
    goto out;

  if (opt_clear_env)
    {
      g_debug ("Clearing environment variables");
      g_clear_pointer (&envp, g_strfreev);
    }


  if (_srt_cli_is_debugging ())
    _srt_env_overlay_debug_log (env_overlay);

  envp = _srt_env_overlay_apply (env_overlay, envp);
  g_clear_pointer (&env_overlay, _srt_env_overlay_unref);

  /* We take the same action whether this succeeds or fails */
  _srt_process_manager_run (process_manager,
                            (const char * const *) &argv[1],
                            (const char * const *) envp,
                            error);
  ret = _srt_process_manager_get_exit_status (process_manager);

out:
  global_options = NULL;

  if (local_error != NULL)
    _srt_log_failure ("%s", local_error->message);

  g_debug ("Exiting with status %d", ret);
  return ret;
}
