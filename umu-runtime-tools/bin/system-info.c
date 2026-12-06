/*
 * Copyright © 2019-2023 Collabora Ltd.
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
 * Output basic information about the system on which the tool is run.
 * See system-info.md for details.
 */

#include <libglnx.h>

#include <umu-runtime-tools/umu-runtime-tools.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <glib.h>

#include <json-glib/json-glib.h>

#include <umu-runtime-tools/architecture-internal.h>
#include <umu-runtime-tools/cli-internal.h>
#include <umu-runtime-tools/json-glib-backports-internal.h>
#include <umu-runtime-tools/json-utils-internal.h>
#include <umu-runtime-tools/os-internal.h>
#include <umu-runtime-tools/system-info-internal.h>
#include <umu-runtime-tools/utils-internal.h>

static void
jsonify_flags (JsonBuilder *builder,
               GType flags_type,
               unsigned int values)
{
  GFlagsClass *class;
  GFlagsValue *flags_value;

  g_return_if_fail (G_TYPE_IS_FLAGS (flags_type));

  class = g_type_class_ref (flags_type);

  while (values != 0)
    {
      flags_value = g_flags_get_first_value (class, values);

      if (flags_value == NULL)
        break;

      json_builder_add_string_value (builder, flags_value->value_nick);
      values &= ~flags_value->value;
    }

  if (values)
    {
      g_autofree gchar *rest = g_strdup_printf ("0x%x", values);

      json_builder_add_string_value (builder, rest);
    }

  g_type_class_unref (class);
}

static void
jsonify_flags_string_bool_map (JsonBuilder *builder,
                               GType flags_type,
                               unsigned int present,
                               unsigned int known)
{
  GFlagsClass *class;
  GFlagsValue *flags_value;

  g_return_if_fail (G_TYPE_IS_FLAGS (flags_type));

  class = g_type_class_ref (flags_type);

  for (flags_value = class->values; flags_value->value_name; flags_value++)
    {
      /* Skip the numerically zero flag (usually "none") */
      if (flags_value->value == 0)
        continue;

      /* Skip the unknown flag */
      if (g_strcmp0 (flags_value->value_nick, "unknown") == 0)
        {
          if ((flags_value->value & present) == flags_value->value)
            present &= ~flags_value->value;
          continue;
        }

      if ((flags_value->value & present) == flags_value->value)
        {
          json_builder_set_member_name (builder, flags_value->value_nick);
          json_builder_add_boolean_value (builder, TRUE);
          present &= ~flags_value->value;
          known &= ~flags_value->value;
        }
      else if ((flags_value->value & known) == flags_value->value)
        {
          json_builder_set_member_name (builder, flags_value->value_nick);
          json_builder_add_boolean_value (builder, FALSE);
          known &= ~flags_value->value;
        }
    }

  if (present)
    {
      g_autofree gchar *rest = g_strdup_printf ("0x%x", present);

      json_builder_set_member_name (builder, rest);
      json_builder_add_boolean_value (builder, TRUE);
    }

  if (known)
    {
      g_autofree gchar *rest = g_strdup_printf ("0x%x", known);

      json_builder_set_member_name (builder, rest);
      json_builder_add_boolean_value (builder, FALSE);
    }

  g_type_class_unref (class);
}

static void
jsonify_library_issues (JsonBuilder *builder,
                        SrtLibraryIssues issues)
{
  jsonify_flags (builder, SRT_TYPE_LIBRARY_ISSUES, issues);
}

static void
jsonify_graphics_issues (JsonBuilder *builder,
                         SrtGraphicsIssues issues)
{
  jsonify_flags (builder, SRT_TYPE_GRAPHICS_ISSUES, issues);
}

static void
jsonify_enum (JsonBuilder *builder,
              GType type,
              int value)
{
  const char *s = srt_enum_value_to_nick (type, value);

  if (s != NULL)
    {
      json_builder_add_string_value (builder, s);
    }
  else
    {
      g_autofree gchar *fallback = g_strdup_printf ("(unknown value %d)", value);

      json_builder_add_string_value (builder, fallback);
    }
}

static void
jsonify_issues_or_no_issues (JsonBuilder *builder,
                             GType flags_type,
                             const char *issues_member,
                             const char *no_issues_member,
                             unsigned int issues)
{
  if (issues == 0)
    {
      json_builder_set_member_name (builder, no_issues_member);
      json_builder_add_boolean_value (builder, TRUE);
    }
  else
    {
      json_builder_set_member_name (builder, issues_member);
      json_builder_begin_array (builder);
      jsonify_flags (builder, flags_type, issues);
      json_builder_end_array (builder);
    }
}

static void
jsonify_x86_features (JsonBuilder *builder,
                      SrtX86FeatureFlags present,
                      SrtX86FeatureFlags known)
{
  jsonify_flags_string_bool_map (builder, SRT_TYPE_X86_FEATURE_FLAGS, present, known);
}

static void
print_libraries_details (JsonBuilder *builder,
                         GList *libraries,
                         gboolean verbose)
{
  json_builder_set_member_name (builder, "library-details");
  json_builder_begin_object (builder);
  for (GList *l = libraries; l != NULL; l = l->next)
    {
      const char *name = srt_library_get_requested_name (l->data);
      const char *soname = srt_library_get_real_soname (l->data);

      if (verbose ||
          srt_library_get_issues (l->data) != SRT_LIBRARY_ISSUES_NONE ||
          g_strcmp0 (name, soname) != 0)
        {
          const char *messages;
          const char * const *missing_symbols;
          const char * const *misversioned_symbols;
          json_builder_set_member_name (builder, name);
          json_builder_begin_object (builder);

          messages = srt_library_get_messages (l->data);

          if (messages != NULL)
            _srt_json_builder_add_array_of_lines (builder, "messages", messages);

          _srt_json_builder_add_string_force_utf8 (builder, "soname", soname);
          _srt_json_builder_add_string_force_utf8 (builder, "path",
                                                   srt_library_get_absolute_path (l->data));

          SrtLibraryIssues library_issues = srt_library_get_issues (l->data);
          if (library_issues != SRT_LIBRARY_ISSUES_NONE)
            {
              json_builder_set_member_name (builder, "issues");
              json_builder_begin_array (builder);
              jsonify_library_issues (builder, library_issues);
              json_builder_end_array (builder);

              int exit_status = srt_library_get_exit_status (l->data);
              if (exit_status != 0)
                {
                  json_builder_set_member_name (builder, "exit-status");
                  json_builder_add_int_value (builder, exit_status);
                }

              int terminating_signal = srt_library_get_terminating_signal (l->data);
              if (terminating_signal != 0)
                {
                  json_builder_set_member_name (builder, "terminating-signal");
                  json_builder_add_int_value (builder, terminating_signal);

                  json_builder_set_member_name (builder, "terminating-signal-name");
                  json_builder_add_string_value (builder, strsignal (terminating_signal));
                }

            }

          missing_symbols = srt_library_get_missing_symbols (l->data);
          _srt_json_builder_add_strv_value (builder, "missing-symbols", missing_symbols, FALSE);

          misversioned_symbols = srt_library_get_misversioned_symbols (l->data);
          _srt_json_builder_add_strv_value (builder, "misversioned-symbols", misversioned_symbols, FALSE);

          json_builder_end_object (builder);
        }
    }
  json_builder_end_object (builder);

  return;
}

static void
print_graphics_details(JsonBuilder *builder,
                       GList *graphics_list)
{
  json_builder_set_member_name (builder, "graphics-details");
  json_builder_begin_object (builder);
  for (GList *g = graphics_list; g != NULL; g = g->next)
    {
      g_autofree gchar *parameters = srt_graphics_dup_parameters_string (g->data);
      const char *messages;
      SrtGraphicsLibraryVendor library_vendor;
      SrtRenderingInterface rendering_interface;

      json_builder_set_member_name (builder, parameters);
      json_builder_begin_object (builder);

      messages = srt_graphics_get_messages (g->data);

      if (messages != NULL)
        _srt_json_builder_add_array_of_lines (builder, "messages", messages);

      json_builder_set_member_name (builder, "renderer");
      json_builder_add_string_value (builder, srt_graphics_get_renderer_string (g->data));
      json_builder_set_member_name (builder, "version");
      json_builder_add_string_value (builder, srt_graphics_get_version_string (g->data));

      rendering_interface = srt_graphics_get_rendering_interface (g->data);
      if (rendering_interface != SRT_RENDERING_INTERFACE_VULKAN &&
          rendering_interface != SRT_RENDERING_INTERFACE_VDPAU &&
          rendering_interface != SRT_RENDERING_INTERFACE_VAAPI)
        {
          json_builder_set_member_name (builder, "library-vendor");
          srt_graphics_library_is_vendor_neutral (g->data, &library_vendor);
          jsonify_enum (builder, SRT_TYPE_GRAPHICS_LIBRARY_VENDOR, library_vendor);
        }

      SrtGraphicsIssues graphics_issues = srt_graphics_get_issues (g->data);
      if (graphics_issues != SRT_GRAPHICS_ISSUES_NONE)
        {
          json_builder_set_member_name (builder, "issues");
          json_builder_begin_array (builder);
          jsonify_graphics_issues (builder, graphics_issues);
          json_builder_end_array (builder);

          int exit_status = srt_graphics_get_exit_status (g->data);
          if (exit_status != 0)
            {
              json_builder_set_member_name (builder, "exit-status");
              json_builder_add_int_value (builder, exit_status);
            }

          int terminating_signal = srt_graphics_get_terminating_signal (g->data);
          if (terminating_signal != 0)
            {
              json_builder_set_member_name (builder, "terminating-signal");
              json_builder_add_int_value (builder, terminating_signal);

              json_builder_set_member_name (builder, "terminating-signal-name");
              json_builder_add_string_value (builder, strsignal (terminating_signal));
            }

        }

      if (rendering_interface == SRT_RENDERING_INTERFACE_VULKAN)
        {
          g_autoptr(SrtObjectList) devices = srt_graphics_get_devices (g->data);
          const GList *iter;
          json_builder_set_member_name (builder, "devices");
          json_builder_begin_array (builder);
            {
              for (iter = devices; iter != NULL; iter = iter->next)
                {
                  const char *name;
                  guint32 id;

                  json_builder_begin_object (builder);
                  json_builder_set_member_name (builder, "name");
                  json_builder_add_string_value (builder,
                                                 srt_graphics_device_get_name (iter->data));
                  json_builder_set_member_name (builder, "api-version");
                  json_builder_add_string_value (builder,
                                                 srt_graphics_device_get_api_version (iter->data));

                  id = srt_graphics_device_get_vulkan_driver_id (iter->data);

                  if (id != 0)
                    {
                      json_builder_set_member_name (builder, "vulkan-driver-id");
                      json_builder_add_int_value (builder, id);
                    }

                  name = srt_graphics_device_get_driver_name (iter->data);

                  if (name != NULL)
                    {
                      json_builder_set_member_name (builder, "driver-name");
                      json_builder_add_string_value (builder, name);
                    }

                  json_builder_set_member_name (builder, "driver-version");
                  json_builder_add_string_value (builder,
                                                 srt_graphics_device_get_driver_version (iter->data));
                  json_builder_set_member_name (builder, "vendor-id");
                  json_builder_add_string_value (builder,
                                                 srt_graphics_device_get_vendor_id (iter->data));
                  json_builder_set_member_name (builder, "device-id");
                  json_builder_add_string_value (builder,
                                                 srt_graphics_device_get_device_id (iter->data));
                  json_builder_set_member_name (builder, "type");
                  jsonify_enum (builder, SRT_TYPE_VK_PHYSICAL_DEVICE_TYPE,
                                srt_graphics_device_get_device_type (iter->data));

                  messages = srt_graphics_device_get_messages (iter->data);
                  if (messages != NULL)
                    _srt_json_builder_add_array_of_lines (builder, "messages", messages);

                  SrtGraphicsIssues graphics_device_issues = srt_graphics_device_get_issues (iter->data);
                  if (graphics_device_issues != SRT_GRAPHICS_ISSUES_NONE)
                    {
                      json_builder_set_member_name (builder, "issues");
                      json_builder_begin_array (builder);
                      jsonify_graphics_issues (builder, graphics_device_issues);
                      json_builder_end_array (builder);
                    }
                  json_builder_end_object (builder);
                }
            }
          json_builder_end_array (builder);
        }

      json_builder_end_object (builder); // End object for parameters
    }
  json_builder_end_object (builder); // End garphics-details
}

static void
print_dri_details (JsonBuilder *builder,
                   GList *dri_list)
{
  GList *iter;

  json_builder_set_member_name (builder, "dri_drivers");
  json_builder_begin_array (builder);
    {
      for (iter = dri_list; iter != NULL; iter = iter->next)
        {
          const gchar *library;
          g_autofree gchar *resolved = NULL;

          json_builder_begin_object (builder);
          library = srt_dri_driver_get_library_path (iter->data);
          json_builder_set_member_name (builder, "library_path");
          json_builder_add_string_value (builder, library);
          resolved = srt_dri_driver_resolve_library_path (iter->data);
          if (g_strcmp0 (library, resolved) != 0)
            {
              json_builder_set_member_name (builder, "library_path_resolved");
              json_builder_add_string_value (builder, resolved);
            }
          if (srt_dri_driver_is_extra (iter->data))
            {
              json_builder_set_member_name (builder, "is_extra");
              json_builder_add_boolean_value (builder, TRUE);
            }
          json_builder_end_object (builder);
        }
    }
  json_builder_end_array (builder); // End dri_drivers
}

static void
print_gbm_details (JsonBuilder *builder,
                   GList *gbm_list)
{
  GList *iter;

  json_builder_set_member_name (builder, "gbm_backends");
  json_builder_begin_array (builder);
    {
      for (iter = gbm_list; iter != NULL; iter = iter->next)
        {
          const gchar *library;
          g_autofree gchar *resolved = NULL;

          json_builder_begin_object (builder);
          library = srt_gbm_backend_get_library_path (iter->data);
          json_builder_set_member_name (builder, "library_path");
          json_builder_add_string_value (builder, library);
          resolved = srt_gbm_backend_resolve_library_path (iter->data);
          if (g_strcmp0 (library, resolved) != 0)
            {
              json_builder_set_member_name (builder, "library_path_resolved");
              json_builder_add_string_value (builder, resolved);
            }
          if (srt_gbm_backend_is_extra (iter->data))
            {
              json_builder_set_member_name (builder, "is_extra");
              json_builder_add_boolean_value (builder, TRUE);
            }
          json_builder_end_object (builder);
        }
    }
  json_builder_end_array (builder); // End gbm_backends
}

static void
print_va_api_details (JsonBuilder *builder,
                      GList *va_api_list)
{
  GList *iter;

  json_builder_set_member_name (builder, "va-api_drivers");
  json_builder_begin_array (builder);
    {
      for (iter = va_api_list; iter != NULL; iter = iter->next)
        {
          const gchar *library;
          g_autofree gchar *resolved = NULL;
          SrtVaApiVersion version;

          json_builder_begin_object (builder);
          library = srt_va_api_driver_get_library_path (iter->data);
          json_builder_set_member_name (builder, "library_path");
          json_builder_add_string_value (builder, library);
          resolved = srt_va_api_driver_resolve_library_path (iter->data);
          if (g_strcmp0 (library, resolved) != 0)
            {
              json_builder_set_member_name (builder, "library_path_resolved");
              json_builder_add_string_value (builder, resolved);
            }
          version = srt_va_api_driver_get_version (iter->data);
          if (version != SRT_VA_API_VERSION_UNKNOWN)
            {
              json_builder_set_member_name (builder, "version");
              jsonify_enum (builder, SRT_TYPE_VA_API_VERSION, version);
            }
          if (srt_va_api_driver_is_extra (iter->data))
            {
              json_builder_set_member_name (builder, "is_extra");
              json_builder_add_boolean_value (builder, TRUE);
            }
          json_builder_end_object (builder);
        }
    }
  json_builder_end_array (builder); // End va-api_drivers
}

static void
print_vdpau_details (JsonBuilder *builder,
                     GList *vdpau_list)
{
  GList *iter;

  json_builder_set_member_name (builder, "vdpau_drivers");
  json_builder_begin_array (builder);
    {
      for (iter = vdpau_list; iter != NULL; iter = iter->next)
        {
          const gchar *library;
          g_autofree gchar *resolved = NULL;

          json_builder_begin_object (builder);
          library = srt_vdpau_driver_get_library_path (iter->data);
          json_builder_set_member_name (builder, "library_path");
          json_builder_add_string_value (builder, library);
          resolved = srt_vdpau_driver_resolve_library_path (iter->data);
          if (g_strcmp0 (library, resolved) != 0)
            {
              json_builder_set_member_name (builder, "library_path_resolved");
              json_builder_add_string_value (builder, resolved);
            }
          if (srt_vdpau_driver_get_library_link (iter->data) != NULL)
            {
              json_builder_set_member_name (builder, "library_link");
              json_builder_add_string_value (builder, srt_vdpau_driver_get_library_link (iter->data));
            }
          if (srt_vdpau_driver_is_extra (iter->data))
            {
              json_builder_set_member_name (builder, "is_extra");
              json_builder_add_boolean_value (builder, TRUE);
            }
          json_builder_end_object (builder);
        }
    }
  json_builder_end_array (builder); // End vdpau_drivers
}

static void
jsonify_os_release (JsonBuilder *builder,
                    SrtOsInfo *info,
                    gboolean verbose)
{
  json_builder_set_member_name (builder, "os-release");
  json_builder_begin_object (builder);
    {
      g_autoptr(GHashTable) fields = srt_os_info_dup_fields (info);
      gsize i;
      const char *value;
      const char *resolved;

      for (i = 0; _srt_interesting_os_release_fields[i] != NULL; i++)
        {
          const char *member = _srt_interesting_os_release_fields[i];

          if (g_str_equal (member, "id_like"))
            {
              const char * const *values = srt_os_info_get_id_like (info);

              _srt_json_builder_add_strv_value (builder, member, values, FALSE);
              g_hash_table_remove (fields, "ID_LIKE");
            }
          else
            {
              g_autofree gchar *key = g_ascii_strup (member, -1);

              value = g_hash_table_lookup (fields, key);

              if (value != NULL)
                {
                  json_builder_set_member_name (builder, member);
                  json_builder_add_string_value (builder, value);
                }

              g_hash_table_remove (fields, key);
            }
        }

      if (verbose && g_hash_table_size (fields) > 0)
        {
          json_builder_set_member_name (builder, "fields");
          json_builder_begin_object (builder);
            {
              g_auto(SrtHashTableIter) iter = SRT_HASH_TABLE_ITER_CLEARED;
              gpointer k, v;

              _srt_hash_table_iter_init_sorted (&iter, fields,
                                                _srt_generic_strcmp0);

              while (_srt_hash_table_iter_next (&iter, &k, &v))
                {
                  json_builder_set_member_name (builder, k);
                  json_builder_add_string_value (builder, v);
                }
            }
          json_builder_end_object (builder);
        }

      value = srt_os_info_get_source_path (info);

      if (value != NULL)
        {
          json_builder_set_member_name (builder, "source_path");
          json_builder_add_string_value (builder, value);
        }

      resolved = srt_os_info_get_source_path_resolved (info);

      if (resolved != NULL
          && (verbose || g_strcmp0 (resolved, value) != 0))
        {
          json_builder_set_member_name (builder, "source_path_resolved");
          json_builder_add_string_value (builder, resolved);
        }

      value = srt_os_info_get_messages (info);

      if (value != NULL)
        _srt_json_builder_add_array_of_lines (builder, "messages", value);
    }
  json_builder_end_object (builder);
}

static void
jsonify_virtualization (JsonBuilder *builder,
                        SrtSystemInfo *info,
                        gboolean verbose)
{
  g_autoptr(SrtVirtualizationInfo) virt_info = srt_system_info_check_virtualization (info);
  SrtVirtualizationType type = SRT_VIRTUALIZATION_TYPE_UNKNOWN;
  SrtMachineType host_machine = SRT_MACHINE_TYPE_UNKNOWN;
  SrtOsInfo *host_os = NULL;
  const gchar *host_path = NULL;
  const gchar *interpreter_root = NULL;

  type = srt_virtualization_info_get_virtualization_type (virt_info);
  host_machine = srt_virtualization_info_get_host_machine (virt_info);
  host_os = srt_virtualization_info_get_host_os_info (virt_info);
  host_path = srt_virtualization_info_get_host_path (virt_info);
  interpreter_root = srt_virtualization_info_get_interpreter_root (virt_info);

  json_builder_set_member_name (builder, "virtualization");
  json_builder_begin_object (builder);
    {
      json_builder_set_member_name (builder, "type");
      jsonify_enum (builder, SRT_TYPE_VIRTUALIZATION_TYPE, type);

      if (type == SRT_VIRTUALIZATION_TYPE_FEX_EMU
          || host_machine != SRT_MACHINE_TYPE_UNKNOWN)
        {
          json_builder_set_member_name (builder, "host-machine");
          jsonify_enum (builder, SRT_TYPE_MACHINE_TYPE, host_machine);
        }

      if (host_os != NULL || host_path != NULL)
        {
          json_builder_set_member_name (builder, "host");
          json_builder_begin_object (builder);
            {
              if (host_os != NULL)
                jsonify_os_release (builder, host_os, verbose);

              if (host_path != NULL)
                {
                  json_builder_set_member_name (builder, "path");
                  json_builder_add_string_value (builder, host_path);
                }
            }
          json_builder_end_object (builder);
        }

      if (type == SRT_VIRTUALIZATION_TYPE_FEX_EMU
          || interpreter_root != NULL)
        {
          json_builder_set_member_name (builder, "interpreter-root");
          json_builder_add_string_value (builder, interpreter_root);
        }
    }
  json_builder_end_object (builder);
}

static void
jsonify_container (JsonBuilder *builder,
                   SrtSystemInfo *info,
                   gboolean verbose)
{
  g_autoptr(SrtContainerInfo) container_info = srt_system_info_check_container (info);
  SrtContainerType type = SRT_CONTAINER_TYPE_UNKNOWN;
  SrtBwrapIssues bwrap_issues;
  const char *bwrap_messages;
  const char *bwrap_path;
  SrtFlatpakIssues flatpak_issues;
  const gchar *flatpak_version = NULL;
  const gchar *host_directory = NULL;

  type = srt_container_info_get_container_type (container_info);
  flatpak_issues = srt_container_info_get_flatpak_issues (container_info);
  flatpak_version = srt_container_info_get_flatpak_version (container_info);
  host_directory = srt_container_info_get_container_host_directory (container_info);
  bwrap_issues = srt_container_info_get_bwrap_issues (container_info);
  bwrap_path = srt_container_info_get_bwrap_path (container_info);
  bwrap_messages = srt_container_info_get_bwrap_messages (container_info);

  json_builder_set_member_name (builder, "container");
  json_builder_begin_object (builder);
    {
      json_builder_set_member_name (builder, "type");
      jsonify_enum (builder, SRT_TYPE_CONTAINER_TYPE, type);

      switch (type)
        {
          case SRT_CONTAINER_TYPE_FLATPAK:
            jsonify_issues_or_no_issues (builder, SRT_TYPE_FLATPAK_ISSUES,
                                         "flatpak_issues", "flatpak_ok",
                                         flatpak_issues);

            if (flatpak_version != NULL)
              {
                json_builder_set_member_name (builder, "flatpak_version");
                json_builder_add_string_value (builder, flatpak_version);
              }
            break;

          case SRT_CONTAINER_TYPE_DOCKER:
          case SRT_CONTAINER_TYPE_PODMAN:
          case SRT_CONTAINER_TYPE_PRESSURE_VESSEL:
          case SRT_CONTAINER_TYPE_SNAP:
          case SRT_CONTAINER_TYPE_UNKNOWN:
          case SRT_CONTAINER_TYPE_NONE:
          default:
            jsonify_issues_or_no_issues (builder, SRT_TYPE_BWRAP_ISSUES,
                                         "bubblewrap_issues", "bubblewrap_ok",
                                         bwrap_issues);

            /* Don't log the path to bwrap in the common case that it's
             * our bundled one and it worked successfully */
            if (bwrap_path != NULL
                && (verbose || bwrap_issues != SRT_BWRAP_ISSUES_NONE))
              {
                json_builder_set_member_name (builder, "bubblewrap_path");
                json_builder_add_string_value (builder, bwrap_path);
              }

            if (bwrap_messages != NULL)
              _srt_json_builder_add_array_of_lines (builder, "bubblewrap_messages", bwrap_messages);

            break;
        }

      if (type != SRT_CONTAINER_TYPE_NONE)
        {
          json_builder_set_member_name (builder, "host");
          json_builder_begin_object (builder);
            {
              SrtOsInfo *os_info = NULL;

              json_builder_set_member_name (builder, "path");
              json_builder_add_string_value (builder, host_directory);

              os_info = srt_container_info_get_container_host_os_info (container_info);

              if (os_info != NULL)
                jsonify_os_release (builder, os_info, verbose);
            }
          json_builder_end_object (builder);
        }
    }
  json_builder_end_object (builder);
}

static void
jsonify_display (JsonBuilder *builder,
                 SrtSystemInfo *info)
{
  g_autoptr(SrtDisplayInfo) display_info = srt_system_info_check_display (info);
  gboolean wayland_session;
  SrtDisplayWaylandIssues wayland_issues = SRT_DISPLAY_WAYLAND_ISSUES_UNKNOWN;
  SrtDisplayX11Type x11_type = SRT_DISPLAY_X11_TYPE_UNKNOWN;
  const gchar *x11_messages;
  const gchar *const *environment_list = NULL;

  wayland_session = srt_display_info_is_wayland_session (display_info);
  wayland_issues = srt_display_info_get_wayland_issues (display_info);
  environment_list = srt_display_info_get_environment_list (display_info);
  x11_type = srt_display_info_get_x11_type (display_info);
  x11_messages = srt_display_info_get_x11_messages (display_info);

  json_builder_set_member_name (builder, "display");
  json_builder_begin_object (builder);
    {
      _srt_json_builder_add_strv_value (builder, "environment", environment_list, TRUE);

      json_builder_set_member_name (builder, "wayland-session");
      json_builder_add_boolean_value (builder, wayland_session);

      jsonify_issues_or_no_issues (builder, SRT_TYPE_DISPLAY_WAYLAND_ISSUES,
                                   "wayland-issues", "wayland-ok",
                                   wayland_issues);

      json_builder_set_member_name (builder, "x11-type");
      jsonify_enum (builder, SRT_TYPE_DISPLAY_X11_TYPE, x11_type);

      if (x11_messages != NULL)
        _srt_json_builder_add_array_of_lines (builder, "x11-messages", x11_messages);
    }
  json_builder_end_object (builder);
}

static void
print_glx_details (JsonBuilder *builder,
                   GList *glx_list)
{
  GList *iter;

  json_builder_set_member_name (builder, "glx_drivers");
  json_builder_begin_array (builder);
    {
      for (iter = glx_list; iter != NULL; iter = iter->next)
        {
          json_builder_begin_object (builder);
          json_builder_set_member_name (builder, "library_soname");
          json_builder_add_string_value (builder, srt_glx_icd_get_library_soname (iter->data));
          json_builder_set_member_name (builder, "library_path");
          json_builder_add_string_value (builder, srt_glx_icd_get_library_path (iter->data));
          json_builder_end_object (builder);
        }
    }
  json_builder_end_array (builder); // End glx_drivers
}

static void
print_layer_details (JsonBuilder *builder,
                     GList *layer_list,
                     gboolean explicit)
{
  GList *iter;
  const gchar *member_name;
  const gchar *library_path;
  const gchar *library_arch;
  const gchar *const *component_layers;
  SrtLoadableIssues loadable_issues = SRT_LOADABLE_ISSUES_NONE;

  if (explicit)
    member_name = "explicit_layers";
  else
    member_name = "implicit_layers";

  json_builder_set_member_name (builder, member_name);
  json_builder_begin_array (builder);
    {
      for (iter = layer_list; iter != NULL; iter = iter->next)
      {
        g_autoptr(GError) error = NULL;
        json_builder_begin_object (builder);
        json_builder_set_member_name (builder, "json_path");
        json_builder_add_string_value (builder,
                                      srt_vulkan_layer_get_json_path (iter->data));
        if (srt_vulkan_layer_check_error (iter->data, &error))
          {
            json_builder_set_member_name (builder, "name");
            json_builder_add_string_value (builder,
                                          srt_vulkan_layer_get_name (iter->data));
            json_builder_set_member_name (builder, "description");
            json_builder_add_string_value (builder,
                                          srt_vulkan_layer_get_description (iter->data));
            json_builder_set_member_name (builder, "type");
            json_builder_add_string_value (builder,
                                          srt_vulkan_layer_get_type_value (iter->data));
            json_builder_set_member_name (builder, "api_version");
            json_builder_add_string_value (builder,
                                          srt_vulkan_layer_get_api_version (iter->data));
            json_builder_set_member_name (builder, "implementation_version");
            json_builder_add_string_value (builder,
                                          srt_vulkan_layer_get_implementation_version (iter->data));
            library_path = srt_vulkan_layer_get_library_path (iter->data);
            if (library_path != NULL)
              {
                g_autofree gchar *tmp = NULL;

                json_builder_set_member_name (builder, "library_path");
                json_builder_add_string_value (builder, library_path);

                tmp = srt_vulkan_layer_resolve_library_path (iter->data);
                if (g_strcmp0 (library_path, tmp) != 0)
                  {
                    json_builder_set_member_name (builder, "dlopen");
                    json_builder_add_string_value (builder, tmp);
                  }
              }
            library_arch = srt_vulkan_layer_get_library_arch (iter->data);
            if (library_arch != NULL)
              {
                json_builder_set_member_name (builder, "library_arch");
                json_builder_add_string_value (builder, library_arch);
              }

            component_layers = srt_vulkan_layer_get_component_layers (iter->data);
            _srt_json_builder_add_strv_value (builder, "component_layers",
                                              (const gchar * const *) component_layers,
                                              FALSE);
          }
        else
          {
            json_builder_set_member_name (builder, "error-domain");
            json_builder_add_string_value (builder,
                                          g_quark_to_string (error->domain));
            json_builder_set_member_name (builder, "error-code");
            json_builder_add_int_value (builder, error->code);
            json_builder_set_member_name (builder, "error");
            json_builder_add_string_value (builder, error->message);
          }

        loadable_issues = srt_vulkan_layer_get_issues (iter->data);
        jsonify_issues_or_no_issues (builder, SRT_TYPE_LOADABLE_ISSUES,
                                     "issues", "ok",
                                     loadable_issues);

        json_builder_end_object (builder);
      }
    }
  json_builder_end_array (builder);
}

static void
fill_openxr_layer (JsonBuilder *builder,
                   SrtOpenXr1Layer *layer)
{
  g_autoptr(GError) error = NULL;
  const char *json_path;
  const char *json_origin;
  SrtLoadableIssues loadable_issues = SRT_LOADABLE_ISSUES_NONE;

  g_return_if_fail (SRT_IS_OPENXR_1_LAYER (layer));

  json_path = srt_openxr_1_layer_get_json_path (layer);
  json_builder_set_member_name (builder, "json_path");
  json_builder_add_string_value (builder, json_path);
  json_origin = srt_openxr_1_layer_get_json_origin (layer);

  if (!g_str_equal (json_path, json_origin))
    {
      json_builder_set_member_name (builder, "json_origin");
      json_builder_add_string_value (builder, json_origin);
    }

  if (srt_openxr_1_layer_check_error (layer, &error))
    {
      const char *library_path;

      json_builder_set_member_name (builder, "name");
      json_builder_add_string_value (builder,
                                     srt_openxr_1_layer_get_name (layer));
      json_builder_set_member_name (builder, "description");
      json_builder_add_string_value (builder,
                                     srt_openxr_1_layer_get_description (layer));
      json_builder_set_member_name (builder, "api_version");
      json_builder_add_string_value (builder,
                                     srt_openxr_1_layer_get_api_version (layer));
      json_builder_set_member_name (builder, "implementation_version");
      json_builder_add_string_value (builder,
                                     srt_openxr_1_layer_get_implementation_version (layer));

      library_path = srt_openxr_1_layer_get_library_path (layer);

      if (library_path != NULL)
        {
          g_autofree gchar *tmp = NULL;

          json_builder_set_member_name (builder, "library_path");
          json_builder_add_string_value (builder, library_path);

          tmp = srt_openxr_1_layer_resolve_library_path (layer);

          if (g_strcmp0 (library_path, tmp) != 0)
            {
              json_builder_set_member_name (builder, "dlopen");
              json_builder_add_string_value (builder, tmp);
            }
        }
    }
  else
    {
      _srt_json_builder_add_error_members (builder, error);
    }

  loadable_issues = srt_openxr_1_layer_get_issues (layer);
  jsonify_issues_or_no_issues (builder, SRT_TYPE_LOADABLE_ISSUES,
                               "issues", "ok",
                               loadable_issues);
}

static void
print_openxr_layer_array (JsonBuilder *builder,
                          const GList *layer_list,
                          gboolean explicit)
{
  const char *member_name;

  if (explicit)
    member_name = "explicit_layers";
  else
    member_name = "implicit_layers";

  json_builder_set_member_name (builder, member_name);
  json_builder_begin_array (builder);
    {
      const GList *iter;

      for (iter = layer_list; iter != NULL; iter = iter->next)
        {
          json_builder_begin_object (builder);
          fill_openxr_layer (builder, iter->data);
          json_builder_end_object (builder);
        }
    }
  json_builder_end_array (builder);
}

static void
print_openxr_1_runtime_details (JsonBuilder *builder,
                                SrtOpenXr1Runtime *rt)
{
  g_autoptr(GError) error = NULL;
  const char *json_path;
  const char *json_origin;
  SrtLoadableIssues loadable_issues = SRT_LOADABLE_ISSUES_NONE;

  json_path = srt_openxr_1_runtime_get_json_path (rt);
  json_origin = srt_openxr_1_runtime_get_json_origin (rt);

  json_builder_begin_object (builder);
  json_builder_set_member_name (builder, "json_path");
  json_builder_add_string_value (builder, json_path);

  if (!g_str_equal (json_path, json_origin))
    {
      json_builder_set_member_name (builder, "json_origin");
      json_builder_add_string_value (builder, json_origin);
    }

  if (srt_openxr_1_runtime_check_error (rt, &error))
    {
      const gchar *library;
      const gchar *name;
      g_autofree gchar *tmp = NULL;

      library = srt_openxr_1_runtime_get_library_path (rt);
      json_builder_set_member_name (builder, "library_path");
      json_builder_add_string_value (builder, library);

      tmp = srt_openxr_1_runtime_resolve_library_path (rt);

      if (g_strcmp0 (library, tmp) != 0)
        {
          json_builder_set_member_name (builder, "dlopen");
          json_builder_add_string_value (builder, tmp);
        }

      name = srt_openxr_1_runtime_get_name (rt);
      if (name != NULL)
        {
          json_builder_set_member_name (builder, "name");
          json_builder_add_string_value (builder, name);
        }
    }
  else
    {
      _srt_json_builder_add_error_members (builder, error);
      g_clear_error (&error);
    }

  loadable_issues = srt_openxr_1_runtime_get_issues (rt);
  jsonify_issues_or_no_issues (builder, SRT_TYPE_LOADABLE_ISSUES,
                               "issues", "ok",
                               loadable_issues);

  json_builder_end_object (builder);
}

static const char * const locales[] =
{
  "",
  "C",
  "C.UTF-8",
  "en_US.UTF-8",
};

int
main (int argc,
      char **argv)
{
  g_autoptr(FILE) original_stdout = NULL;
  int original_stdout_fd = -1;
  g_autoptr(GError) error = NULL;
  g_autoptr(SrtSystemInfo) info = NULL;
  g_autoptr(SrtOsInfo) os_info = NULL;
  SrtLibraryIssues library_issues = SRT_LIBRARY_ISSUES_NONE;
  SrtSteamIssues steam_issues = SRT_STEAM_ISSUES_NONE;
  SrtRuntimeIssues runtime_issues = SRT_RUNTIME_ISSUES_NONE;
  SrtLocaleIssues locale_issues = SRT_LOCALE_ISSUES_NONE;
  SrtLoadableIssues loadable_issues = SRT_LOADABLE_ISSUES_NONE;
  SrtXdgPortalIssues xdg_portal_issues = SRT_XDG_PORTAL_ISSUES_NONE;
  SrtX86FeatureFlags x86_features = SRT_X86_FEATURE_NONE;
  SrtX86FeatureFlags known_x86_features = SRT_X86_FEATURE_NONE;
  g_autoptr(SrtObjectList) portal_backends = NULL;
  g_autoptr(SrtObjectList) portal_interfaces = NULL;
  g_autoptr(SrtObjectList) explicit_layers = NULL;
  g_autoptr(SrtObjectList) implicit_layers = NULL;
  g_autoptr(SrtOpenXr1Runtime) openxr_1_rt_fallback = NULL;
  g_auto(GStrv) driver_environment = NULL;
  g_autofree gchar *expectations = NULL;
  gboolean verbose = FALSE;
  g_autoptr(JsonBuilder) builder = NULL;
  gboolean can_run = FALSE;
  const gchar *test_json_path = NULL;
  g_autofree gchar *steamscript_path = NULL;
  g_autofree gchar *steamscript_version = NULL;
  g_autofree gchar *xdg_portal_messages = NULL;
  g_autofree gchar *version = NULL;
  g_autofree gchar *inst_path = NULL;
  g_autofree gchar *data_path = NULL;
  g_autofree gchar *bin32_path = NULL;
  g_autofree gchar *rt_path = NULL;
  const GQuark *multiarch_tuples;
  gsize n_multiarch_tuples;
  GList *icds;
  GList *desktop_entries;
  const GList *icd_iter;
  SrtDriverFlags extra_driver_flags = SRT_DRIVER_FLAGS_INCLUDE_ALL;
  gboolean check_graphics = TRUE;
  gboolean check_libraries = TRUE;

  _srt_setenv_disable_gio_modules ();
  _srt_setenv_apply_umu_aliases ();

  if (!_srt_cli_init ("umu-runtime-system-info", G_LOG_DOMAIN,
                      (SRT_LOG_FLAGS_DIVERT_STDOUT
                       | SRT_LOG_FLAGS_OPTIONALLY_JOURNAL),
                      &original_stdout_fd, NULL, &error))
    {
      _srt_log_failure ("%s", error->message);
      return 1;
    }

    {
      g_autoptr(GOptionContext) context = NULL;
      gboolean opt_extra_drivers = TRUE;
      const GOptionEntry options[] =
      {
        { "expectations", '\0',
          G_OPTION_FLAG_NONE, G_OPTION_ARG_FILENAME, &expectations,
          "Directory containing details of expected libraries"
          " [default: $STEAM_RUNTIME/usr/lib/umurt or /usr/lib/umurt]",
          "PATH" },
        { "ignore-extra-drivers", '\0',
          G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &opt_extra_drivers,
          "Ignore drivers that are not expected to be loaded by applications",
          NULL },
        { "no-graphics-tests", '\0',
          G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &check_graphics,
          "Don't check whether graphics drivers work",
          NULL },
        { "no-libraries", '\0',
          G_OPTION_FLAG_REVERSE, G_OPTION_ARG_NONE, &check_libraries,
          "Don't check shared libraries against expectations",
          NULL },
        /* Intentionally not SRT_CLI_OPTION_ENTRY_VERBOSE:
         * this option affects the JSON output on stdout,
         * not just the diagnostic messages on stderr. */
        { "verbose", '\0',
          G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &verbose,
          "Be more verbose", NULL },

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
          return 1;
        }

      if (!opt_extra_drivers)
        extra_driver_flags = SRT_DRIVER_FLAGS_NONE;
    }

  if (!_srt_fdopen_take (&original_stdout_fd, "w", &original_stdout, &error))
    {
      _srt_log_failure ("%s", error->message);
      return 1;
    }

  _srt_unblock_signals ();

  test_json_path = g_getenv ("SRT_TEST_PARSE_JSON");

  if (test_json_path)
    {
      /* Get the system info from a JSON, used for unit testing */
      info = srt_system_info_new_from_json (test_json_path, &error);
      if (info == NULL)
        {
          _srt_log_failure ("%s", error->message);
          return 1;
        }
    }
  else
    {
      g_autoptr(GArray) default_tuples = NULL;

      info = srt_system_info_new (expectations);
      default_tuples = _srt_architecture_array_new ();
      _srt_architecture_array_populate_with_defaults (default_tuples);
      _srt_system_info_set_multiarch_quarks (info,
                                             (const GQuark *) default_tuples->data,
                                             default_tuples->len);

      /* For unit testing */
      srt_system_info_set_sysroot (info, g_getenv ("SRT_TEST_SYSROOT"));
    }

  multiarch_tuples = _srt_system_info_get_multiarch_quarks (info, &n_multiarch_tuples);

  builder = json_builder_new ();
  json_builder_begin_object (builder);

  json_builder_set_member_name (builder, "umu-runtime-system-info");
  json_builder_begin_object (builder);
    {
      json_builder_set_member_name (builder, "version");
      json_builder_add_string_value (builder,
                                     srt_system_info_get_version (info));
      json_builder_set_member_name (builder, "path");

      if (_srt_system_info_is_from_report (info))
        {
          json_builder_add_string_value (builder,
                                         srt_system_info_get_saved_tool_path (info));
        }
      else
        {
          g_autofree gchar *exe = _srt_find_executable (NULL);

          json_builder_add_string_value (builder, exe);
        }
    }
  json_builder_end_object (builder);

  json_builder_set_member_name (builder, "can-write-uinput");
  json_builder_add_boolean_value (builder, srt_system_info_can_write_to_uinput (info));

  json_builder_set_member_name (builder, "steam-installation");
  json_builder_begin_object (builder);
  json_builder_set_member_name (builder, "path");
  inst_path = srt_system_info_dup_steam_installation_path (info);
  json_builder_add_string_value (builder, inst_path);
  json_builder_set_member_name (builder, "data_path");
  data_path = srt_system_info_dup_steam_data_path (info);
  json_builder_add_string_value (builder, data_path);
  json_builder_set_member_name (builder, "bin32_path");
  bin32_path = srt_system_info_dup_steam_bin32_path (info);
  json_builder_add_string_value (builder, bin32_path);
  json_builder_set_member_name (builder, "steamscript_path");
  steamscript_path = srt_system_info_dup_steamscript_path (info);
  json_builder_add_string_value (builder, steamscript_path);
  json_builder_set_member_name (builder, "steamscript_version");
  steamscript_version = srt_system_info_dup_steamscript_version (info);
  json_builder_add_string_value (builder, steamscript_version);

  steam_issues = srt_system_info_get_steam_issues (info);
  jsonify_issues_or_no_issues (builder, SRT_TYPE_STEAM_ISSUES,
                               "issues", "ok", steam_issues);

  json_builder_end_object (builder);

  json_builder_set_member_name (builder, "runtime");
  json_builder_begin_object (builder);
    {
      g_auto(GStrv) overrides = NULL;
      g_auto(GStrv) messages = NULL;

      json_builder_set_member_name (builder, "path");
      rt_path = srt_system_info_dup_runtime_path (info);
      json_builder_add_string_value (builder, rt_path);
      json_builder_set_member_name (builder, "version");
      version = srt_system_info_dup_runtime_version (info);
      json_builder_add_string_value (builder, version);

      runtime_issues = srt_system_info_get_runtime_issues (info);
      jsonify_issues_or_no_issues (builder, SRT_TYPE_RUNTIME_ISSUES,
                                   "issues", "ok", runtime_issues);

      overrides = srt_system_info_list_pressure_vessel_overrides (info, &messages);

      if ((overrides != NULL && overrides[0] != NULL)
          || (messages != NULL && messages[0] != NULL))
        {
          json_builder_set_member_name (builder, "overrides");
          json_builder_begin_object (builder);

          _srt_json_builder_add_strv_value (builder, "list",
                                            (const gchar * const *)overrides,
                                            FALSE);

          _srt_json_builder_add_strv_value (builder, "messages",
                                            (const gchar * const *)messages,
                                            FALSE);

          json_builder_end_object (builder);
        }

      if (rt_path != NULL && g_strcmp0 (rt_path, "/") != 0)
        {
          g_auto(GStrv) values = NULL;

          g_clear_pointer (&messages, g_strfreev);
          values = srt_system_info_list_pinned_libs_32 (info, &messages);

          json_builder_set_member_name (builder, "pinned_libs_32");
          json_builder_begin_object (builder);

          _srt_json_builder_add_strv_value (builder, "list",
                                            (const gchar * const *)values,
                                            FALSE);

          _srt_json_builder_add_strv_value (builder, "messages",
                                            (const gchar * const *)messages,
                                            FALSE);

          json_builder_end_object (builder);

          g_clear_pointer (&values, g_strfreev);
          g_clear_pointer (&messages, g_strfreev);
          values = srt_system_info_list_pinned_libs_64 (info, &messages);

          json_builder_set_member_name (builder, "pinned_libs_64");
          json_builder_begin_object (builder);

          _srt_json_builder_add_strv_value (builder, "list",
                                            (const gchar * const *)values,
                                            FALSE);

          _srt_json_builder_add_strv_value (builder, "messages",
                                            (const gchar * const *)messages,
                                            FALSE);

          json_builder_end_object (builder);
        }
    }
  json_builder_end_object (builder);

  os_info = srt_system_info_check_os (info);
  jsonify_os_release (builder, os_info, verbose);
  jsonify_virtualization (builder, info, verbose);
  jsonify_container (builder, info, verbose);

  driver_environment = srt_system_info_list_driver_environment (info);
  _srt_json_builder_add_strv_value (builder, "driver_environment",
                                    (const gchar * const *)driver_environment,
                                    TRUE);

  json_builder_set_member_name (builder, "architectures");
  json_builder_begin_object (builder);

  for (gsize i = 0; i < n_multiarch_tuples; i++)
    {
      GList *libraries = NULL;
      GList *dri_list = NULL;
      GList *gbm_list = NULL;
      GList *va_api_list = NULL;
      GList *vdpau_list = NULL;
      GList *glx_list = NULL;
      g_autofree gchar *libdl_lib = NULL;
      g_autofree gchar *libdl_platform = NULL;
      g_autoptr(SrtOpenXr1Runtime) openxr_1_rt = NULL;
      g_autoptr(GError) libdl_lib_error = NULL;
      g_autoptr(GError) libdl_platform_error = NULL;
      const char *ld_so;
      const char *tuple = g_quark_to_string (multiarch_tuples[i]);

      json_builder_set_member_name (builder, tuple);
      json_builder_begin_object (builder);
      json_builder_set_member_name (builder, "can-run");
      can_run = srt_system_info_can_run (info, tuple);
      json_builder_add_boolean_value (builder, can_run);

      json_builder_set_member_name (builder, "libdl-LIB");
      libdl_lib = srt_system_info_dup_libdl_lib (info, tuple, &libdl_lib_error);
      if (libdl_lib != NULL)
        {
          json_builder_add_string_value (builder, libdl_lib);
        }
      else
        {
          json_builder_begin_object (builder);
          _srt_json_builder_add_error_members (builder, libdl_lib_error);
          json_builder_end_object (builder);
        }

      json_builder_set_member_name (builder, "libdl-PLATFORM");
      libdl_platform = srt_system_info_dup_libdl_platform (info, tuple,
                                                           &libdl_platform_error);
      if (libdl_platform != NULL)
        {
          json_builder_add_string_value (builder, libdl_platform);
        }
      else
        {
          json_builder_begin_object (builder);
          _srt_json_builder_add_error_members (builder, libdl_platform_error);
          json_builder_end_object (builder);
        }

      ld_so = srt_architecture_get_expected_runtime_linker (tuple);

      if (ld_so != NULL)
        {
          json_builder_set_member_name (builder, "runtime-linker");
          json_builder_begin_object (builder);
            {
              g_autoptr(GError) local_error = NULL;
              g_autofree gchar *real = NULL;

              json_builder_set_member_name (builder, "path");
              json_builder_add_string_value (builder, ld_so);

              if (srt_system_info_check_runtime_linker (info, tuple,
                                                        &real, &local_error))
                {
                  json_builder_set_member_name (builder, "resolved");
                  json_builder_add_string_value (builder, real);
                }
              else
                {
                  _srt_json_builder_add_error_members (builder, local_error);
                }
            }
          json_builder_end_object (builder);
        }

      if (can_run && check_libraries)
        {
          library_issues = srt_system_info_check_libraries (info, tuple,
                                                            &libraries);
          jsonify_issues_or_no_issues (builder, SRT_TYPE_LIBRARY_ISSUES,
                                       "library-issues-summary", "libraries-ok",
                                       library_issues);
        }

      if (libraries != NULL && (library_issues != SRT_LIBRARY_ISSUES_NONE || verbose))
          print_libraries_details (builder, libraries, verbose);

      if (check_graphics)
        {
          g_autoptr(SrtObjectList) graphics_list = NULL;

          graphics_list = srt_system_info_check_all_graphics (info, tuple);
          print_graphics_details (builder, graphics_list);
        }

      dri_list = srt_system_info_list_dri_drivers (info, tuple,
                                                   extra_driver_flags);
      print_dri_details (builder, dri_list);

      gbm_list = srt_system_info_list_gbm_backends (info, tuple,
                                                    extra_driver_flags);
      print_gbm_details (builder, gbm_list);

      va_api_list = srt_system_info_list_va_api_drivers (info, tuple,
                                                         extra_driver_flags);
      print_va_api_details (builder, va_api_list);

      vdpau_list = srt_system_info_list_vdpau_drivers (info, tuple,
                                                       extra_driver_flags);
      print_vdpau_details (builder, vdpau_list);

      glx_list = srt_system_info_list_glx_icds (info, tuple,
                                                SRT_DRIVER_FLAGS_INCLUDE_ALL);
      print_glx_details (builder, glx_list);

      openxr_1_rt = srt_system_info_dup_openxr_1_runtime (info, tuple);
      if (openxr_1_rt != NULL)
        {
          json_builder_set_member_name (builder, "openxr-1-runtime");
          print_openxr_1_runtime_details (builder, openxr_1_rt);
        }

      json_builder_end_object (builder); // End multiarch_tuple object
      g_list_free_full (libraries, g_object_unref);
      g_list_free_full (dri_list, g_object_unref);
      g_list_free_full (gbm_list, g_object_unref);
      g_list_free_full (va_api_list, g_object_unref);
      g_list_free_full (vdpau_list, g_object_unref);
      g_list_free_full (glx_list, g_object_unref);
    }

  json_builder_end_object (builder);

  locale_issues = srt_system_info_get_locale_issues (info);
  jsonify_issues_or_no_issues (builder,
                               SRT_TYPE_LOCALE_ISSUES,
                               "locale-issues", "locales-ok",
                               locale_issues);

  json_builder_set_member_name (builder, "locales");
  json_builder_begin_object (builder);

  for (gsize i = 0; i < G_N_ELEMENTS (locales); i++)
    {
      g_autoptr(GError) local_error = NULL;
      SrtLocale *locale = srt_system_info_check_locale (info, locales[i],
                                                        &local_error);

      if (g_error_matches (error, SRT_LOCALE_ERROR, SRT_LOCALE_ERROR_UNKNOWN))
        continue;

      if (locales[i][0] == '\0')
        json_builder_set_member_name (builder, "<default>");
      else
        json_builder_set_member_name (builder, locales[i]);

      json_builder_begin_object (builder);

      if (locale != NULL)
        {
          json_builder_set_member_name (builder, "resulting-name");
          json_builder_add_string_value (builder,
                                         srt_locale_get_resulting_name (locale));
          json_builder_set_member_name (builder, "charset");
          json_builder_add_string_value (builder,
                                         srt_locale_get_charset (locale));
          json_builder_set_member_name (builder, "is_utf8");
          json_builder_add_boolean_value (builder,
                                          srt_locale_is_utf8 (locale));
        }
      else
        {
          _srt_json_builder_add_error_members (builder, local_error);
        }

      json_builder_end_object (builder);
      g_clear_object (&locale);
    }

  json_builder_end_object (builder);

  json_builder_set_member_name (builder, "egl");
  json_builder_begin_object (builder);
  json_builder_set_member_name (builder, "icds");
  json_builder_begin_array (builder);
  icds = srt_system_info_list_egl_icds (info, NULL);

  for (icd_iter = icds; icd_iter != NULL; icd_iter = icd_iter->next)
    {
      json_builder_begin_object (builder);
      json_builder_set_member_name (builder, "json_path");
      json_builder_add_string_value (builder,
                                     srt_egl_icd_get_json_path (icd_iter->data));

      if (srt_egl_icd_check_error (icd_iter->data, &error))
        {
          const gchar *library;
          g_autofree gchar *tmp = NULL;

          library = srt_egl_icd_get_library_path (icd_iter->data);
          json_builder_set_member_name (builder, "library_path");
          json_builder_add_string_value (builder, library);

          tmp = srt_egl_icd_resolve_library_path (icd_iter->data);

          if (g_strcmp0 (library, tmp) != 0)
            {
              json_builder_set_member_name (builder, "dlopen");
              json_builder_add_string_value (builder, tmp);
            }
        }
      else
        {
          _srt_json_builder_add_error_members (builder, error);
          g_clear_error (&error);
        }

      loadable_issues = srt_egl_icd_get_issues (icd_iter->data);
      jsonify_issues_or_no_issues (builder, SRT_TYPE_LOADABLE_ISSUES,
                                   "issues", "ok",
                                   loadable_issues);

      json_builder_end_object (builder);
    }

  g_list_free_full (icds, g_object_unref);
  json_builder_end_array (builder);   // egl.icds
  json_builder_set_member_name (builder, "external_platforms");
  json_builder_begin_array (builder);
  icds = srt_system_info_list_egl_external_platforms (info, NULL);

  for (icd_iter = icds; icd_iter != NULL; icd_iter = icd_iter->next)
    {
      json_builder_begin_object (builder);
      json_builder_set_member_name (builder, "json_path");
      json_builder_add_string_value (builder,
                                     srt_egl_external_platform_get_json_path (icd_iter->data));

      if (srt_egl_external_platform_check_error (icd_iter->data, &error))
        {
          const gchar *library;
          g_autofree gchar *tmp = NULL;

          library = srt_egl_external_platform_get_library_path (icd_iter->data);
          json_builder_set_member_name (builder, "library_path");
          json_builder_add_string_value (builder, library);

          tmp = srt_egl_external_platform_resolve_library_path (icd_iter->data);

          if (g_strcmp0 (library, tmp) != 0)
            {
              json_builder_set_member_name (builder, "dlopen");
              json_builder_add_string_value (builder, tmp);
            }
        }
      else
        {
          _srt_json_builder_add_error_members (builder, error);
          g_clear_error (&error);
        }

      loadable_issues = srt_egl_external_platform_get_issues (icd_iter->data);
      jsonify_issues_or_no_issues (builder, SRT_TYPE_LOADABLE_ISSUES,
                                   "issues", "ok",
                                   loadable_issues);

      json_builder_end_object (builder);
    }

  g_list_free_full (icds, g_object_unref);
  json_builder_end_array (builder);   // egl.external_platforms
  json_builder_end_object (builder);  // egl

  json_builder_set_member_name (builder, "vulkan");
  json_builder_begin_object (builder);
  json_builder_set_member_name (builder, "icds");
  json_builder_begin_array (builder);
  icds = srt_system_info_list_vulkan_icds (info, NULL);

  for (icd_iter = icds; icd_iter != NULL; icd_iter = icd_iter->next)
    {
      json_builder_begin_object (builder);
      json_builder_set_member_name (builder, "json_path");
      json_builder_add_string_value (builder,
                                     srt_vulkan_icd_get_json_path (icd_iter->data));

      if (srt_vulkan_icd_check_error (icd_iter->data, &error))
        {
          const gchar *library;
          const gchar *library_arch;
          g_autofree gchar *tmp = NULL;

          library = srt_vulkan_icd_get_library_path (icd_iter->data);
          json_builder_set_member_name (builder, "library_path");
          json_builder_add_string_value (builder, library);

          library_arch = srt_vulkan_icd_get_library_arch (icd_iter->data);
          if (library_arch != NULL)
            {
              json_builder_set_member_name (builder, "library_arch");
              json_builder_add_string_value (builder, library_arch);
            }

          json_builder_set_member_name (builder, "api_version");
          json_builder_add_string_value (builder,
                                         srt_vulkan_icd_get_api_version (icd_iter->data));

          tmp = srt_vulkan_icd_resolve_library_path (icd_iter->data);

          if (g_strcmp0 (library, tmp) != 0)
            {
              json_builder_set_member_name (builder, "dlopen");
              json_builder_add_string_value (builder, tmp);
            }
        }
      else
        {
          _srt_json_builder_add_error_members (builder, error);
          g_clear_error (&error);
        }

      loadable_issues = srt_vulkan_icd_get_issues (icd_iter->data);
      jsonify_issues_or_no_issues (builder, SRT_TYPE_LOADABLE_ISSUES,
                                   "issues", "ok",
                                   loadable_issues);

      json_builder_end_object (builder);
    }

  g_list_free_full (icds, g_object_unref);
  json_builder_end_array (builder);   // vulkan.icds

  explicit_layers = srt_system_info_list_explicit_vulkan_layers (info);
  print_layer_details (builder, explicit_layers, TRUE);

  implicit_layers = srt_system_info_list_implicit_vulkan_layers (info);
  print_layer_details (builder, implicit_layers, FALSE);

  json_builder_end_object (builder);  // vulkan

  json_builder_set_member_name (builder, "openxr-1");
  json_builder_begin_object (builder);

  json_builder_set_member_name (builder, "runtimes");
  json_builder_begin_object (builder);

  openxr_1_rt_fallback = srt_system_info_dup_openxr_1_runtime (info, NULL);
  if (openxr_1_rt_fallback != NULL)
    {
      json_builder_set_member_name (builder, "active-fallback");
      print_openxr_1_runtime_details (builder, openxr_1_rt_fallback);
    }

  json_builder_set_member_name (builder, "inactive");
  json_builder_begin_array (builder);

  /* srt_system_info_list_inactive_openxr_1_runtimes() doesn't support
   * the shorthand of passing in NULL to mean all of the SrtSystemInfo's
   * architectures, because it can't know whether we already called
   * srt_system_info_dup_openxr_1_runtime() for all of them */
    {
      g_auto(GStrv) tuples = srt_system_info_dup_multiarch_tuples (info);

      icds = srt_system_info_list_inactive_openxr_1_runtimes (info,
                                                              _srt_const_strv (tuples));
    }

  for (icd_iter = icds; icd_iter != NULL; icd_iter = icd_iter->next)
    print_openxr_1_runtime_details (builder, icd_iter->data);

  g_list_free_full (icds, g_object_unref);
  json_builder_end_array (builder);  // openxr-1.runtimes.inactive

  json_builder_end_object (builder);  // openxr-1.runtimes

    {
      g_autoptr(SrtObjectList) explicit = srt_system_info_list_explicit_openxr_1_layers (info);

      print_openxr_layer_array (builder, explicit, TRUE);
    }

    {
      g_autoptr(SrtObjectList) implicit = srt_system_info_list_implicit_openxr_1_layers (info);

      print_openxr_layer_array (builder, implicit, FALSE);
    }

  json_builder_end_object (builder);  // openxr-1

  json_builder_set_member_name (builder, "desktop-entries");
  json_builder_begin_array (builder);
    {
      desktop_entries = srt_system_info_list_desktop_entries (info);
      for (GList *iter = desktop_entries; iter != NULL; iter = iter->next)
        {
          json_builder_begin_object (builder);
          if (srt_desktop_entry_get_id (iter->data) != NULL)
            {
              json_builder_set_member_name (builder, "id");
              json_builder_add_string_value (builder, srt_desktop_entry_get_id (iter->data));
            }

          if (srt_desktop_entry_get_commandline (iter->data) != NULL)
            {
              json_builder_set_member_name (builder, "commandline");
              json_builder_add_string_value (builder, srt_desktop_entry_get_commandline (iter->data));
            }

          if (srt_desktop_entry_get_filename (iter->data) != NULL)
            {
              json_builder_set_member_name (builder, "filename");
              json_builder_add_string_value (builder, srt_desktop_entry_get_filename (iter->data));
            }

          json_builder_set_member_name (builder, "default_steam_uri_handler");
          json_builder_add_boolean_value (builder, srt_desktop_entry_is_default_handler (iter->data));

          json_builder_set_member_name (builder, "steam_uri_handler");
          json_builder_add_boolean_value (builder, srt_desktop_entry_is_steam_handler (iter->data));

          json_builder_end_object (builder);
        }
      g_list_free_full (desktop_entries, g_object_unref);
    }
  json_builder_end_array (builder);

  jsonify_display (builder, info);

  json_builder_set_member_name (builder, "xdg-portals");
  json_builder_begin_object (builder);
    {
      portal_interfaces = srt_system_info_list_xdg_portal_interfaces (info);
      portal_backends = srt_system_info_list_xdg_portal_backends (info);
      if (portal_interfaces != NULL || portal_backends != NULL)
        {
          json_builder_set_member_name (builder, "details");
          json_builder_begin_object (builder);

          if (portal_interfaces != NULL)
            {
              json_builder_set_member_name (builder, "interfaces");
              json_builder_begin_object (builder);
              for (const GList *iter = portal_interfaces; iter != NULL; iter = iter->next)
                {
                  gboolean is_available;
                  json_builder_set_member_name (builder, srt_xdg_portal_interface_get_name (iter->data));
                  json_builder_begin_object (builder);
                  json_builder_set_member_name (builder, "available");
                  is_available = srt_xdg_portal_interface_is_available (iter->data);
                  json_builder_add_boolean_value (builder, is_available);
                  if (is_available)
                    {
                      json_builder_set_member_name (builder, "version");
                      json_builder_add_int_value (builder, srt_xdg_portal_interface_get_version (iter->data));
                    }
                  json_builder_end_object (builder);
                }
              json_builder_end_object (builder);
            }

          if (portal_backends != NULL)
            {
              json_builder_set_member_name (builder, "backends");
              json_builder_begin_object (builder);
              for (const GList *iter = portal_backends; iter != NULL; iter = iter->next)
                {
                  json_builder_set_member_name (builder, srt_xdg_portal_backend_get_name (iter->data));
                  json_builder_begin_object (builder);
                  json_builder_set_member_name (builder, "available");
                  json_builder_add_boolean_value (builder, srt_xdg_portal_backend_is_available (iter->data));
                  json_builder_end_object (builder);
                }
              json_builder_end_object (builder);
            }
          json_builder_end_object (builder);
        }

      xdg_portal_issues = srt_system_info_get_xdg_portal_issues (info, &xdg_portal_messages);
      jsonify_issues_or_no_issues (builder, SRT_TYPE_XDG_PORTAL_ISSUES,
                                   "issues", "ok", xdg_portal_issues);

      if (xdg_portal_messages != NULL)
        _srt_json_builder_add_array_of_lines (builder, "messages", xdg_portal_messages);
    }
  json_builder_end_object (builder);

  json_builder_set_member_name (builder, "cpu-features");
  json_builder_begin_object (builder);
    {
      known_x86_features = srt_system_info_get_known_x86_features (info);
      x86_features = srt_system_info_get_x86_features (info);
      jsonify_x86_features (builder, x86_features, known_x86_features);
    }
  json_builder_end_object (builder);

  json_builder_end_object (builder); // End global object

  if (!_srt_json_builder_print (builder, original_stdout,
                                SRT_JSON_OUTPUT_FLAGS_PRETTY, &error))
    g_warning ("%s", error->message);

  if (fclose (g_steal_pointer (&original_stdout)) != 0)
    g_warning ("Unable to close stdout: %s", g_strerror (errno));

  return 0;
}
