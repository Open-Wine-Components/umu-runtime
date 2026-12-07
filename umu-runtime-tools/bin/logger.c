/*
 * Copyright © 2024 Collabora Ltd.
 * SPDX-License-Identifier: MIT
 */

#include <locale.h>

#include "umu-runtime-tools/glib-backports-internal.h"

#include <umu-runtime-tools/umu-runtime-tools.h>
#include "umu-runtime-tools/cli-internal.h"
#include "umu-runtime-tools/launcher-internal.h"
#include "umu-runtime-tools/logger-internal.h"
#include "umu-runtime-tools/utils-internal.h"

#include "logger-mkfifo.h"

#define THIS_PROGRAM "srt-logger"

#define MEBIBYTE 1024 * 1024

static gboolean opt_auto_terminal = TRUE;
static gboolean opt_background = FALSE;
static gboolean opt_exec_fallback = FALSE;
static gchar *opt_filename = NULL;
static gchar *opt_identifier = NULL;
static int opt_journal_fd = -1;
static gchar *opt_log_directory = NULL;
static int opt_log_fd = -1;
static goffset opt_max_bytes = 8 * MEBIBYTE;
static gboolean opt_mkfifo = FALSE;
static gboolean opt_sh_syntax = FALSE;
static int opt_terminal_fd = -1;
static gboolean opt_timestamps = TRUE;
static gboolean opt_use_journal = FALSE;
static gboolean opt_parse_level_prefix = FALSE;
static int opt_file_level = SRT_SYSLOG_LEVEL_DEFAULT_FILE;
static int opt_journal_level = SRT_SYSLOG_LEVEL_DEFAULT_JOURNAL;
static int opt_terminal_level = SRT_SYSLOG_LEVEL_DEFAULT_TERMINAL;
static int opt_default_line_level = SRT_SYSLOG_LEVEL_DEFAULT_LINE;

const char opt_file_level_name[] = "file-level";
const char opt_journal_level_name[] = "journal-level";
const char opt_terminal_level_name[] = "terminal-level";
const char opt_default_line_level_name[] = "default-level";

static gboolean
opt_rotate_cb (const char *name,
               const char *value,
               gpointer data,
               GError **error)
{
  char *endptr;
  gint64 i64 = g_ascii_strtoll (value, &endptr, 10);
  goffset unit = _srt_byte_suffix_to_multiplier (endptr);

  if (i64 < 0 || endptr == value || unit == 0 || i64 >= (G_MAXINT64 / unit))
    {
      g_set_error (error, G_OPTION_ERROR, G_OPTION_ERROR_BAD_VALUE,
                   "Invalid file size limit: %s", value);
      return FALSE;
    }

  opt_max_bytes = i64 * unit;
  return TRUE;
}

static gboolean
opt_level_cb (const char *name,
              const char *value,
              gpointer data,
              GError **error)
{
  g_autoptr(GError) local_error = NULL;
  static const char flag_prefix[] = "--";
  int *out_level = NULL;

  if (!g_str_has_prefix (name, flag_prefix))
    g_error ("Unexpected level option: %s", name);

  name += strlen (flag_prefix);

  if (g_str_equal (name, opt_file_level_name))
    out_level = &opt_file_level;
  else if (g_str_equal (name, opt_journal_level_name))
    out_level = &opt_journal_level;
  else if (g_str_equal (name, opt_terminal_level_name))
    out_level = &opt_terminal_level;
  else if (g_str_equal (name, opt_default_line_level_name))
    out_level = &opt_default_line_level;
  else
    g_error ("Unexpected level option: --%s", name);

  if (!_srt_syslog_level_parse (value, out_level, &local_error))
    {
      g_set_error (error, G_OPTION_ERROR, G_OPTION_ERROR_BAD_VALUE,
                   "Invalid log level \"%s\": %s",
                   value, local_error->message);
      return FALSE;
    }

  return TRUE;
}

static const GOptionEntry option_entries[] =
{
  { "background", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_background,
    "Run the srt-logger process in the background, not as a child of "
    "the COMMAND or the parent process",
    NULL },
  { "exec-fallback", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_exec_fallback,
    "If unable to set up logging, run the wrapped command anyway",
    NULL },
  { "filename", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_FILENAME, &opt_filename,
    "Name for the log file in the --log-directory",
    "FILENAME" },
  { "identifier", 't',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_STRING, &opt_identifier,
    "Identifier to use in the Journal and in default filenames",
    "STRING" },
  { "journal-fd", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_INT, &opt_journal_fd,
    "An open file descriptor pointing to the systemd Journal",
    "FD" },
  { "log-directory", 'd',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_FILENAME, &opt_log_directory,
    "Directory in which to write logs "
    "[default: $STEAM_CLIENT_LOG_FOLDER or ~/.steam/steam/logs]",
    "PATH" },
  { "log-fd", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_INT, &opt_log_fd,
    "An open file descriptor pointing to the --filename",
    "FD" },
  { "mkfifo", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_mkfifo,
    "Instead of logging, create a fifo(7) and output its absolute path.",
    NULL },
  { "no-auto-terminal", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_auto_terminal,
    "Don't try to discover a terminal automatically.",
    NULL },
  { "rotate", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_CALLBACK, &opt_rotate_cb,
    "Rotate log.txt to log.previous.txt after logging this many bytes, "
    "with optional MB, MiB (= M), kB or KiB (= K) suffix [default: 8M]",
    "BYTES" },
  { "sh-syntax", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_sh_syntax,
    "Print shell expressions ending with \"SRT_LOGGER_READY=1\\n\" on "
    "standard output when ready",
    NULL },
  { "terminal-fd", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_INT, &opt_terminal_fd,
    "An open file descriptor pointing to the terminal",
    "FD" },
  { "timestamps", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_timestamps,
    "Prepend a timestamp to each line logged.", NULL },
  { "no-timestamps", '\0',
    G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_timestamps,
    "Don't prepend a timestamp to each line logged.", NULL },
  { "use-journal", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_use_journal,
    "Also log to the systemd Journal.", NULL },
  { "parse-level-prefix", '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &opt_parse_level_prefix,
    "Enable parsing of level prefixes (<N>) in log lines",
    NULL },
  { opt_default_line_level_name, '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_CALLBACK, &opt_level_cb,
    "Assume the given log level for lines lacking a level prefix",
    "LEVEL" },
  { opt_file_level_name, '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_CALLBACK, &opt_level_cb,
    "Only log lines with at least the given importance to the filesystem",
    "LEVEL" },
  { opt_journal_level_name, '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_CALLBACK, &opt_level_cb,
    "Only log lines with at least the given importance to the journal",
    "LEVEL" },
  { opt_terminal_level_name, '\0',
    G_OPTION_FLAG_NONE, G_OPTION_ARG_CALLBACK, &opt_level_cb,
    "Only log lines with at least the given importance to the terminal",
    "LEVEL" },

  SRT_CLI_OPTION_ENTRY_VERBOSE,
  SRT_CLI_OPTION_ENTRY_VERSION,
  G_OPTION_ENTRY_NULL
};

static GSpawnError
spawn_error_from_errno (int saved_errno)
{
  switch (saved_errno)
    {
      /* This is the only one we actually treat differently */
      case ENOENT:
        return G_SPAWN_ERROR_NOENT;

      default:
        return G_SPAWN_ERROR_FAILED;
    }
}

static void
execvpe_wrapper (char **argv,
                 char **original_environ,
                 GError **error)
{
  int saved_errno;

  execvpe (argv[0], argv, original_environ);
  saved_errno = errno;
  /* If we are still here then execve failed */
  g_set_error (error,
               G_SPAWN_ERROR,
               spawn_error_from_errno (saved_errno),
               "Error replacing self with %s: %s",
               argv[0], g_strerror (saved_errno));
}

static gboolean
run (int argc,
     char **argv,
     GError **error)
{
  g_autoptr(GError) local_error = NULL;
  g_autoptr(SrtLogger) logger = NULL;
  g_auto(GStrv) subproc_environ = NULL;
  g_autoptr(GOptionContext) option_context = NULL;
  glnx_autofd int original_stdout = -1;
  glnx_autofd int original_stderr = -1;
  gboolean consume_stdin;

  setlocale (LC_ALL, "");
  /* umu aliases first, so that the environment saved for child
   * processes below includes them */
  _srt_setenv_apply_umu_aliases ();
  subproc_environ = g_get_environ ();
  _srt_setenv_disable_gio_modules ();

  if (!_srt_cli_init (THIS_PROGRAM, G_LOG_DOMAIN,
                      (SRT_LOG_FLAGS_DIVERT_STDOUT
                       | SRT_LOG_FLAGS_OPTIONALLY_JOURNAL),
                      &original_stdout, &original_stderr, error))
    return FALSE;

  if (!_srt_check_not_setuid ())
    return glnx_throw (error, "Steam is not designed to be given elevated privileges such as setuid, setgid or setcap");

  option_context = g_option_context_new ("[COMMAND [ARGUMENTS...]]");
  g_option_context_add_main_entries (option_context, option_entries, NULL);

  opt_timestamps = _srt_boolean_environment ("SRT_LOGGER_TIMESTAMPS", opt_timestamps);

  if (_srt_boolean_environment ("SRT_LOGGER_USE_JOURNAL", FALSE))
    opt_use_journal = TRUE;

  if (!_srt_cli_option_context_parse (option_context, original_stdout,
                                      &argc, &argv, error))
    return FALSE;

  if (!_srt_boolean_environment ("SRT_LOG_ROTATION", TRUE))
    opt_max_bytes = 0;

  _srt_unblock_signals ();

  if (opt_mkfifo)
    return srt_logger_mkfifo (original_stdout, argc, argv, error);

  /* Ignore SIGPIPE so that on error writing to any log sink, we continue
   * to try to write to the others (if any). If we are running a subprocess,
   * this is also inherited by the subprocess so that its log output writes
   * will not fail if srt-logger has crashed. */
  _srt_ignore_sigpipe ();

  if (argc >= 2 && strcmp (argv[1], "--") == 0)
    {
      argv++;
      argc--;
    }

  consume_stdin = (argc < 2);

  logger = _srt_logger_new_take (g_strdup (argv[1]),
                                 opt_background,
                                 opt_default_line_level,
                                 g_steal_pointer (&opt_filename),
                                 g_steal_fd (&opt_log_fd),
                                 opt_file_level,
                                 g_steal_pointer (&opt_identifier),
                                 opt_use_journal,
                                 g_steal_fd (&opt_journal_fd),
                                 opt_journal_level,
                                 g_steal_pointer (&opt_log_directory),
                                 opt_max_bytes,
                                 g_steal_fd (&original_stderr),
                                 opt_parse_level_prefix,
                                 opt_sh_syntax,
                                 opt_auto_terminal,
                                 opt_terminal_fd,
                                 opt_terminal_level,
                                 opt_timestamps);

  if (opt_background || !consume_stdin)
    {
      const char *executable = NULL;

      if (_srt_find_myself (&executable, NULL, &local_error) != NULL
          && _srt_logger_run_subprocess (logger, executable, consume_stdin,
                                         _srt_const_strv (subproc_environ),
                                         &original_stdout,
                                         &local_error))
        {
          /* Add SRT_LOG_TERMINAL, SRT_LOG_TO_JOURNAL to the environment
           * to be used for the subprocess */
          g_autoptr(SrtEnvOverlay) overlay = _srt_logger_get_environ (logger);

          subproc_environ = _srt_env_overlay_apply (overlay, subproc_environ);
        }
      else
        {
          if (consume_stdin || !opt_exec_fallback)
            {
              g_propagate_error (error, g_steal_pointer (&local_error));
              return FALSE;
            }

          /* Fall through to the equivalent of: COMMAND >&2 */
          _srt_log_failure ("Unable to start logging: %s",
                            local_error->message);
          _srt_log_failure ("Falling back to just running the program");
        }

      if (!g_clear_fd (&original_stdout, NULL))
        g_warning ("Unable to close original stdout: %s",
                   g_strerror (errno));

      if (consume_stdin)
        return TRUE;

      execvpe_wrapper (argv + 1, subproc_environ, error);
      return FALSE;
    }
  else
    {
      const char * const cat[] = { "cat", NULL };

      if (_srt_logger_process (logger, &original_stdout, &local_error))
        return TRUE;

      if (!opt_exec_fallback)
        {
          g_propagate_error (error, g_steal_pointer (&local_error));
          return FALSE;
        }

      /* Fall through to the equivalent of: cat >&2 */
      _srt_log_failure ("Unable to start logging: %s",
                        local_error->message);
      _srt_log_failure ("Falling back to the equivalent of cat >&2");

      if (!g_clear_fd (&original_stdout, NULL))
        g_warning ("Unable to close original stdout: %s",
                   g_strerror (errno));

      execvpe_wrapper ((char **) cat, subproc_environ, error);
      return FALSE;
    }
}

int
main (int argc,
      char **argv)
{
  g_autoptr(GError) error = NULL;

  if (run (argc, argv, &error))
    return 0;

  if (error == NULL)
    g_set_error (&error, G_IO_ERROR, G_IO_ERROR_FAILED, "Assertion failure");

  _srt_log_failure ("%s", error->message);

  if (g_error_matches (error, G_SPAWN_ERROR, G_SPAWN_ERROR_NOENT))
    return LAUNCH_EX_NOT_FOUND;
  else if (error->domain == G_SPAWN_ERROR)
    return LAUNCH_EX_CANNOT_INVOKE;
  else
    return LAUNCH_EX_FAILED;
}
