/*
 * Copyright © 2020 Collabora Ltd.
 *
 * SPDX-License-Identifier: MIT
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation the rights to use, copy, modify, merge, publish,
 * distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to
 * the following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 * IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
 * CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
 * TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
 * SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

/*
 * Perform some checks to ensure that the Steam client requirements are met.
 * Output a human-readable message on stdout if the current system does not
 * meet every requirement.
 */

#include <umu-runtime-tools/glib-backports-internal.h>

#include <umu-runtime-tools/umu-runtime-tools.h>

#include <errno.h>
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sysexits.h>
#include <unistd.h>

#include <glib.h>
#include <glib-object.h>

#include <umu-runtime-tools/bwrap-internal.h>
#include <umu-runtime-tools/cli-internal.h>
#include <umu-runtime-tools/container-internal.h>
#include <umu-runtime-tools/cpu-feature-internal.h>
#include <umu-runtime-tools/resolve-in-sysroot-internal.h>
#include <umu-runtime-tools/runtime-internal.h>
#include <umu-runtime-tools/steam-internal.h>
#include <umu-runtime-tools/utils-internal.h>

#define X86_FEATURES_REQUIRED (SRT_X86_FEATURE_X86_64 \
                               | SRT_X86_FEATURE_CMPXCHG16B \
                               | SRT_X86_FEATURE_SSE3)

static gboolean
check_x86_features (SrtX86FeatureFlags features)
{
  return ((features & X86_FEATURES_REQUIRED) == X86_FEATURES_REQUIRED);
}

static const char has_elevated_privileges[] =
"Steam is not designed to be given elevated privileges\n"
"such as setuid, setgid or setcap.\n"
;

static const char simulated_failure[] =
"umu-runtime-check-requirements has been asked to fail for\n"
"testing purposes.\n"
"\n"
"If you didn't do this intentionally, set the environment variable\n"
"SRT_CHECK_REQUIREMENTS_FAIL to 0, or unset it.\n"
;

static const char need_unprivileged_userns_clone[] =
"Steam now requires user namespaces to be enabled.\n"
"\n"
"The sysctl /proc/sys/kernel/unprivileged_userns_clone should be set to 1.\n"
"\n"
"This requirement is the same as for Flatpak, which has more detailed\n"
"information available:\n"
"https://github.com/flatpak/flatpak/wiki/User-namespace-requirements\n"
;

static const char need_max_user_namespaces[] =
"Steam now requires user namespaces to be enabled.\n"
"\n"
"The sysctl /proc/sys/user/max_user_namespaces should be set to at least 100.\n"
"\n"
"This requirement is the same as for Flatpak, which has more detailed\n"
"information available:\n"
"https://github.com/flatpak/flatpak/wiki/User-namespace-requirements\n"
;

static const char cannot_run_bwrap[] =
"Steam now requires user namespaces to be enabled.\n"
"\n"
"This requirement is the same as for Flatpak, which has more detailed\n"
"information available:\n"
"https://github.com/flatpak/flatpak/wiki/User-namespace-requirements\n"
;

static const char installed_in_usr[] =
"Steam is intended to install into your home directory, typically\n"
"~/.local/share/Steam. It cannot be installed below /usr.\n"
;

static const char flatpak_needs_unprivileged_bwrap[] =
"The unofficial Steam Flatpak app now requires user namespaces to be\n"
"enabled.\n"
"\n"
"Check that the bubblewrap executable used by Flatpak, usually\n"
"/usr/bin/bwrap or /usr/libexec/flatpak-bwrap, is not setuid root.\n"
"\n"
"If the file /proc/sys/kernel/unprivileged_userns_clone exists, check that\n"
"it contains value 1.\n"
"\n"
"If the file /proc/sys/user/max_user_namespaces exists, check that its\n"
"value is at least 100.\n"
"\n"
"For more details, please see:\n"
"https://github.com/flatpak/flatpak/wiki/User-namespace-requirements\n"
;

static const char flatpak_too_old[] =
"The unofficial Steam Flatpak app requires Flatpak 1.12.0 or later.\n"
"Using the latest stable release of Flatpak is recommended.\n"
;

static const char flatpak_needs_display[] =
"The unofficial Steam Flatpak app requires a correctly-configured desktop\n"
"session, which must provide the DISPLAY environment variable to the\n"
"D-Bus session bus activation environment.\n"
"\n"
"On systems that use systemd --user, the DISPLAY environment variable must\n"
"also be present in the systemd --user activation environment.\n"
"\n"
"This is usually achieved by running:\n"
"\n"
"    dbus-update-activation-environment DISPLAY\n"
"\n"
"during desktop environment startup.\n"
"\n"
"For more details, please see:\n"
"https://github.com/ValveSoftware/steam-for-linux/issues/10554\n"
;

/* This one is the generic "something went wrong" message for Flatpak,
 * so we can't be particularly specific here. */
static const char flatpak_needs_subsandbox[] =
"The unofficial Steam Flatpak app requires a working D-Bus session bus\n"
"and flatpak-portal service.\n"
"\n"
"Running this command might provide more diagnostic information:\n"
"\n"
"    flatpak run --command=bash com.valvesoftware.Steam -c 'flatpak-spawn -vv true'\n"
;

int
main (int argc,
      char **argv)
{
  g_auto(GStrv) subproc_environ = NULL;
  g_autoptr(FILE) original_stdout = NULL;
  g_autoptr(GError) error = NULL;
  g_autoptr(SrtContainerInfo) container_info = NULL;
  g_autoptr(SrtSubprocessRunner) runner = NULL;
  g_autoptr(SrtSysroot) sysroot = NULL;
  SrtContainerType container_type;
  glnx_autofd int original_stdout_fd = -1;
  SrtX86FeatureFlags x86_features = SRT_X86_FEATURE_NONE;
  SrtX86FeatureFlags known = SRT_X86_FEATURE_NONE;
  SrtSteamIssues steam_issues;
  const gchar *output = NULL;
  const char *prefix = NULL;
  const char *pkglibexecdir = NULL;
  int exit_code = EXIT_SUCCESS;
  SrtBwrapIssues bwrap_issues;
  SrtFlatpakIssues flatpak_issues;

  /* umu aliases first, so that the environment saved for child
   * processes below includes them */
  _srt_setenv_apply_umu_aliases ();
  subproc_environ = g_get_environ ();
  _srt_setenv_disable_gio_modules ();

  if (!_srt_cli_init ("umu-runtime-check-requirements", G_LOG_DOMAIN,
                      (SRT_LOG_FLAGS_DIVERT_STDOUT
                       | SRT_LOG_FLAGS_OPTIONALLY_JOURNAL),
                      &original_stdout_fd, NULL, &error))
    {
      _srt_log_failure ("%s", error->message);
      return EXIT_FAILURE;
    }

    {
      g_autoptr(GOptionContext) context = NULL;
      static const GOptionEntry options[] =
      {
        SRT_CLI_OPTION_ENTRY_VERBOSE,
        SRT_CLI_OPTION_ENTRY_VERSION,
        G_OPTION_ENTRY_NULL
      };

      context = g_option_context_new ("");
      g_option_context_add_main_entries (context, options, NULL);

      if (!_srt_cli_option_context_parse (context, original_stdout_fd,
                                          &argc, &argv, &error)
          || !_srt_cli_check_no_positional_parameters (argc, argv, &error))
        {
          _srt_log_failure ("%s", error->message);
          return EX_USAGE;
        }
    }

  if (!_srt_fdopen_take (&original_stdout_fd, "w", &original_stdout, &error))
    {
      _srt_log_failure ("%s", error->message);
      return EXIT_FAILURE;
    }

  _srt_unblock_signals ();

  if (!_srt_check_not_setuid ())
    {
      output = has_elevated_privileges;
      exit_code = EX_OSERR;
      goto out;
    }

  if (_srt_boolean_environment ("SRT_CHECK_REQUIREMENTS_FAIL", FALSE))
    {
      output = simulated_failure;
      exit_code = EX_OSERR;
      goto out;
    }

  x86_features = _srt_feature_get_x86_flags (NULL, &known);

  if (!check_x86_features (x86_features))
    {
      output = "Sorry, this computer's CPU is too old to run Steam.\n"
               "\nSteam requires at least an Intel Pentium 4 or AMD Opteron, with the following features:\n"
               "\t- x86-64 (AMD64) instruction set (lm in /proc/cpuinfo flags)\n"
               "\t- CMPXCHG16B instruction support (cx16 in /proc/cpuinfo flags)\n"
               "\t- SSE3 instruction support (pni in /proc/cpuinfo flags)\n";
      exit_code = EX_OSERR;
      goto out;
    }

  prefix = _srt_find_myself (NULL, &pkglibexecdir, &error);

  if (prefix == NULL)
    {
      g_warning ("Internal error: %s", error->message);
      g_clear_error (&error);
    }

  /* Emulate the environment that will be used for the container runtime
   * framework, by not loading any LD_PRELOAD modules.
   * This corresponds to what pressure-vessel-unruntime does. */
  subproc_environ = _srt_environ_escape_umu_runtime (subproc_environ,
                                                       SRT_ESCAPE_RUNTIME_FLAGS_NONE);
  subproc_environ = g_environ_unsetenv (subproc_environ, "LD_AUDIT");
  subproc_environ = g_environ_unsetenv (subproc_environ, "LD_PRELOAD");

  sysroot = _srt_sysroot_new_direct (&error);
  runner = _srt_subprocess_runner_new_full (NULL,   /* no emulator */
                                            NULL,   /* no emulator */
                                            _srt_const_strv (subproc_environ),
                                            NULL,
                                            NULL,
                                            sysroot,
                                            SRT_TEST_FLAGS_NONE,
                                            NULL);    /* cwd */

  if (sysroot == NULL)
    {
      g_warning ("Internal error: %s", error->message);
      g_clear_error (&error);
      container_type = SRT_CONTAINER_TYPE_UNKNOWN;
    }
  else
    {
      container_info = _srt_check_container (sysroot);
      container_type = srt_container_info_get_container_type (container_info);
    }

  switch (container_type)
    {
      case SRT_CONTAINER_TYPE_PRESSURE_VESSEL:
        g_info ("Already under pressure-vessel, not checking bwrap functionality.");
        break;

      case SRT_CONTAINER_TYPE_FLATPAK:
        _srt_container_info_check_issues (container_info, sysroot, runner);
        flatpak_issues = srt_container_info_get_flatpak_issues (container_info);

        if (flatpak_issues & SRT_FLATPAK_ISSUES_SUBSANDBOX_LIMITED_BY_SETUID_BWRAP)
          {
            output = flatpak_needs_unprivileged_bwrap;
            exit_code = EX_OSERR;
            goto out;
          }

        if (flatpak_issues & SRT_FLATPAK_ISSUES_TOO_OLD)
          {
            output = flatpak_too_old;
            exit_code = EX_OSERR;
            goto out;
          }

        if (flatpak_issues & SRT_FLATPAK_ISSUES_SUBSANDBOX_DID_NOT_INHERIT_DISPLAY)
          {
            output = flatpak_needs_display;
            exit_code = EX_OSERR;
            goto out;
          }

        if (flatpak_issues & (SRT_FLATPAK_ISSUES_SUBSANDBOX_UNAVAILABLE
                              | SRT_FLATPAK_ISSUES_SUBSANDBOX_TIMED_OUT))
          {
            output = flatpak_needs_subsandbox;
            exit_code = EX_OSERR;
            goto out;
          }

        break;

      case SRT_CONTAINER_TYPE_DOCKER:
      case SRT_CONTAINER_TYPE_PODMAN:
      case SRT_CONTAINER_TYPE_SNAP:
      case SRT_CONTAINER_TYPE_UNKNOWN:
      case SRT_CONTAINER_TYPE_NONE:
      default:
        if (sysroot != NULL && pkglibexecdir != NULL)
          {
            g_autofree gchar *bwrap = NULL;
            g_autofree gchar *message = NULL;

            bwrap_issues = _srt_check_bwrap_issues (sysroot, runner, &bwrap, &message);

            if (bwrap != NULL)
              {
                g_info ("Found bwrap at \"%s\"", bwrap);
                g_warn_if_fail (!(bwrap_issues & SRT_BWRAP_ISSUES_CANNOT_RUN));

                if (bwrap_issues & SRT_BWRAP_ISSUES_SETUID)
                  g_info ("\"%s\" is setuid root", bwrap);

                if (bwrap_issues & SRT_BWRAP_ISSUES_SYSTEM)
                  g_info ("\"%s\" is a system copy", bwrap);
              }
            else
              {
                if (bwrap_issues & SRT_BWRAP_ISSUES_NO_UNPRIVILEGED_USERNS_CLONE)
                  {
                    output = need_unprivileged_userns_clone;
                    exit_code = EX_OSERR;
                    goto out;
                  }

                if (bwrap_issues & SRT_BWRAP_ISSUES_MAX_USER_NAMESPACES_ZERO)
                  {
                    output = need_max_user_namespaces;
                    exit_code = EX_OSERR;
                    goto out;
                  }

                g_warn_if_fail (bwrap_issues & SRT_BWRAP_ISSUES_CANNOT_RUN);
                g_warning ("%s", message);
                output = cannot_run_bwrap;
                exit_code = EX_OSERR;
                goto out;
              }
          }
       else
          {
            _srt_log_warning ("Unable to locate srt-bwrap or open root "
                              "directory, not checking functionality.");
          }
     }

  steam_issues = _srt_steam_check (_srt_const_strv (environ),
                                   ~SRT_STEAM_ISSUES_DESKTOP_FILE_RELATED,
                                   NULL);

  if (steam_issues & SRT_STEAM_ISSUES_INSTALLED_IN_USR)
    {
      output = installed_in_usr;
      exit_code = EX_OSERR;
      goto out;
    }

  g_info ("No problems detected");

out:
  if (output != NULL)
    {
      if (fputs (output, original_stdout) < 0)
        g_warning ("Unable to write output: %s", g_strerror (errno));

      if (fputs ("\n", original_stdout) < 0)
        g_warning ("Unable to write final newline: %s", g_strerror (errno));
    }

  if (fclose (g_steal_pointer (&original_stdout)) != 0)
    g_warning ("Unable to close stdout: %s", g_strerror (errno));

  return exit_code;
}
